# system_monitor

嵌入式 Linux / Android 平台（Qualcomm 骁龙）系统监控程序。定时采集 CPU、内存、进程、GPU、温度、中断、磁盘、DMA 等指标，通过 `hlog` 结构化日志输出，供上位机（PC 端分析工具）解析展示。

## 功能概览

| 模块 | 采集内容 | 周期 | 数据源 |
|------|---------|------|-------|
| CpuInfoCollector | 每核使用率（user/sys/nice/idle/iowait/irq/softirq/steal）、频率、温度、online 状态 | 1000 ms | `/proc/stat`, `scaling_cur_freq`, thermal_zone |
| MemInfoCollector | MemTotal/Free/Used/Buffers/Cached/Available、Swap、DMA buffer 统计 | 2000 ms | `/proc/meminfo`, `/sys/kernel/debug/dma_buf/bufinfo` |
| ProcessInfoCollector | 每进程 PID/名称/状态/CPU%/优先级/VSS/RSS/mem%/运行 CPU，状态分类统计 | 1000 ms | `/proc/[pid]/stat`, `/proc/[pid]/exe` |
| GpuInfoCollector | GPU 频率、两路温度、利用率 | 5000 ms | `/sys/class/kgsl/kgsl-3d0/*`, thermal_zone15/24 |
| TemperatureCollector | 9 路温度（AOSS×2, DDR, Q6HVX, MPSS, WLAN, Camera, Video, NPU），预打开 fd 复用 | 3000 ms | `/sys/devices/virtual/thermal/thermal_zone%d/temp` |
| IRQCollector | softirq / hardirq 的 delta 与 rate，带 WARNING/HIGH/CRITICAL 异常标注 | 3000 ms | `/proc/softirqs`, `/proc/interrupts` |
| DiskSpaceCollector | `/zzlogfs` 分区剩余空间，低于 50 MB 时降频到 10 min 并写 `/dev/kmsg` 告警 | 5000 ms（动态） | `statvfs("/zzlogfs")` |
| DmesgCollector | 内核日志增量读取（默认关闭） | 持续 | `/dev/kmsg` |
| LogcatCollector | Android logcat 增量读取（默认关闭） | 持续 | Android NDK logd API |

## 架构

采用 **插件式 Collector 架构**，通过模板 + 静态初始化实现自动注册。

```
main.cpp
  └─ hlog::init()
     SystemMonitor::GetInstance()->init()   // 实例化所有注册的 Collector
     SystemMonitor::GetInstance()->run()    // 调度主循环
```

### 核心组件

- **`Collector`**（`include/Collector.h`）：纯虚基类，定义 `interval_ms()` / `collect()` / `name()` 三个接口。
- **`SystemMonitor`**（`include/SystemMonitor.h`, `src/SystemMonitor.cpp`）：DCLP 单例。维护 creator 列表与 collector 实例列表。`run()` 中死循环遍历所有 collector，到期则调用 `collect()`，并精确 sleep 到最近一个下次唤醒时刻，避免无效轮询。
- **`CollectorRegistrar<T>`**（`include/CollectorRegistrar.hpp`）：模板类，利用 C++ 静态初始化在 `main()` 之前将工厂函数注册到 `SystemMonitor`。使用 `REGISTER_COLLECTOR(XxxCollector)` 宏。
- **`ProcReader`**（`utils/ProcReader.{h,cpp}`）：`read_file_value(path, out)` — open/read/close/strtol，高效读取 sysfs/procfs 中的整型值。

### 目录结构

```
system_monitor/
├── CMakeLists.txt
├── main.cpp
├── include/
│   ├── Collector.h                 # 基类 + ENABLE_COLLECT_* 开关
│   ├── CollectorRegistrar.hpp      # 自动注册模板
│   ├── SystemMonitor.h             # 调度器单例
│   └── *Collector.hpp              # 各采集器声明与数据结构
├── src/
│   ├── SystemMonitor.cpp
│   └── collectors/                 # 各采集器实现
└── utils/
    └── ProcReader.{h,cpp}
```

## 构建

依赖 ZZ 构建框架（`ZZ_PROJECT` / `ZZ_MODULE`），目标平台为 aarch64，C++17。在 AOSP 源码树内编译：

```bash
source build/envsetup.sh
lunch <product>-userdebug
make system_monitor
```

产物部署到设备 `/system/bin/system_monitor`。

### 依赖

| 依赖 | 说明 |
|------|------|
| `libhlog` | 项目内部结构化日志库，提供 `hlog::init()` 与 `HLOGI` / `HLOGD` 宏，支持 `{name: printf_fmt}` 命名参数语法。**format 字符串必须编译期确定**。 |
| `liblog` | Android NDK，`LogcatCollector` 使用 `<log/log_read.h>`。 |
| aarch64 toolchain | `toolchain/aarch64`。 |

## 运行与配置

```bash
system_monitor &
```

无命令行参数，启动后持续运行。所有配置在 **编译时** 通过 `include/Collector.h` 的宏确定：

```cpp
#define ENABLE_COLLECT_CPU_INFO                 1
#define ENABLE_COLLECT_MEM_INFO                 1
#define ENABLE_COLLECT_PROCESS_INFO             1
#define ENABLE_COLLECT_GPU_INFO                 1
#define ENABLE_COLLECT_TEMP_INFO                1
#define ENABLE_COLLECT_IRQ_INFO                 1
#define ENABLE_COLLECT_ZZLOGFS_DISK_SPACE_INFO  1
#define ENABLE_COLLECT_DMESG_INFO               0   // 默认关闭
#define ENABLE_COLLECT_LOGCAT_INFO              0   // 默认关闭
```

各 Collector 的采集周期硬编码在对应头文件的 `interval_ms()` 中。

## 日志输出格式

所有采集器通过 `HLOGI(name(), "...", args...)` 输出。示例：

```
CpuInfo_1 cpu_id: 1, online: 1, cur_freq: 1804800, temp: 42.30, user: 3.21, sys: 1.45, ...
CpuInfo_2 ...
...
CpuInfo_8 ...
MemInfo mem_total: 7823, mem_free: 1024, mem_used: 5421, ...
ProcessInfo pid: 1234, name: surfaceflinger, cpuUsage: 5.31, ...
GpuInfo { freq: 585000000, temp1: 45.10, temp2: 44.80, usage: 23.50 }
TemperatureInfo aoss_temp1: 41.20, aoss_temp2: 40.90, ddr: 48.00, ...
SoftirqDelta name: NET_RX, delta: 1523, rate: 507.67, total: 123456, anomaly: WARNING
```

### CPU 日志格式说明

CPU 数据输出为 `CpuInfo_1` ~ `CpuInfo_8` 共 8 条独立日志（每核一条），而非单条循环。原因：
1. 上位机可按日志名称精确匹配每核数据；
2. `hlog` 的 format 字符串必须编译期确定，无法动态拼接 `cpuInfo_%d`——因此改为静态展开 8 个 `HLOGI` 调用。

### 磁盘告警

`/zzlogfs` 可用空间 < 50 MB 时直接写入 `/dev/kmsg`：
```
[system_monitor] Warning: Low disk space on zzlogfs.
```

## 运行环境依赖

程序假定以下路径存在（Linux/Android 标准 + Qualcomm 平台）：

- `/proc/stat`, `/proc/meminfo`, `/proc/softirqs`, `/proc/interrupts`
- `/proc/[pid]/stat`, `/proc/[pid]/exe`
- `/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq`, `.../online`
- `/sys/class/kgsl/kgsl-3d0/{gpuclk,gpubusy}`
- `/sys/devices/virtual/thermal/thermal_zone%d/temp`（CPU 温度映射 thermal_zone 1-4, 7-10 → cpu0-7）
- `/sys/kernel/debug/dma_buf/bufinfo`（需挂载 debugfs）
- `/zzlogfs`（专有日志分区）
- `/dev/kmsg`
