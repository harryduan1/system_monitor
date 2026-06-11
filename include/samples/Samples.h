#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// 所有 Collector → Monitor 传递的 POD 数据载体集中在这里。
// 每个 struct 对应一个 SampleType（见 framework/Types.h）。
//
// 规则：这些结构体只做"数据装载"，不含判断逻辑、不含方法。
// Collector 持有结构体实例作为成员，collect() 时把指针塞进 Sample.payload。
// Monitor 按 SampleType 强转回对应 struct 消费。

namespace system_monitor {

// ============================================================================
// CPU
// ============================================================================

constexpr int kMaxCpuCores = 8;

struct CpuInfo {
    uint8_t  cpu_id   = 0;
    bool     online   = true;
    uint32_t cur_freq = 0;
    float    temp     = 0.0f;
    std::string policy;
    double   user     = 0;
    double   sys      = 0;
    double   nice     = 0;
    double   idle     = 0;
    double   iowait   = 0;
    double   irq      = 0;
    double   softirq  = 0;
    double   steal    = 0;
};

struct CpuSample {
    std::array<CpuInfo, kMaxCpuCores> cores;
    uint8_t                           count = 0;
};

// ============================================================================
// Memory
// ============================================================================

struct MemInfo {
    uint64_t mem_total     = 0;  // MB
    uint64_t mem_free      = 0;
    uint64_t mem_used      = 0;
    uint64_t buffers       = 0;
    uint64_t cached        = 0;
    uint64_t mem_available = 0;
    uint64_t swap_total    = 0;
    uint64_t swap_free     = 0;
    uint64_t swap_used     = 0;
};

struct MemSample {
    MemInfo mem;
};

// ============================================================================
// Process（仅监控配置表中的进程，含 CPU 使用率 + 内存 + RSS）
// 同时供 ProcessLeakMonitor 做"系统空闲门控下的泄漏判断"使用
// ============================================================================

struct ProcessInfo {
    uint64_t    pid       = 0;
    std::string name;
    char        state     = '?';
    double      cpuUsage  = 0.0;   // 全核合计百分比，已乘核数
    int64_t     priority  = 0;
    int64_t     ni        = 0;
    uint64_t    vsize     = 0;     // bytes
    uint64_t    rss       = 0;     // KB
    double      memUsage  = 0.0;   // %
    uint64_t    rawCpu    = 0;
    uint64_t    lastCpu   = 0;
    uint64_t    writeBytes = 0;     // 从/proc/<pid>/io读取的write_bytes值
    uint64_t    wChar     = 0;      // 从/proc/<pid>/io读取的wchar值
};

struct ProcessSample {
    std::vector<ProcessInfo> items;
};

// ============================================================================
// GPU
// ============================================================================

struct GpuSample {
    uint64_t freq  = 0;
    double   temp1 = 0.0;
    double   temp2 = 0.0;
    double   usage = 0.0;
};

// ============================================================================
// Temperature
// ============================================================================

constexpr int kMaxTempSensors = 9;

struct TempSample {
    float aoss_temp1  = 0.0f;
    float aoss_temp2  = 0.0f;
    float ddr_temp    = 0.0f;
    float q6hvx_temp  = 0.0f;
    float mpss_temp   = 0.0f;
    float wlan_temp   = 0.0f;
    float camera_temp = 0.0f;
    float video_temp  = 0.0f;
    float npu_temp    = 0.0f;
};

// ============================================================================
// IRQ (softirq + hardirq)
// ============================================================================

struct SoftirqDelta {
    std::string name;
    uint64_t    total_prev = 0;
    uint64_t    total_curr = 0;
    int64_t     delta      = 0;
    double      rate       = 0.0;
    std::string anomaly;
};

struct HardirqDelta {
    uint64_t    irq_num    = 0;
    std::string irq_name;
    uint64_t    total_prev = 0;
    uint64_t    total_curr = 0;
    int64_t     delta      = 0;
    double      rate       = 0.0;
    std::string anomaly;
};

struct IrqSample {
    std::vector<SoftirqDelta> softirqs;
    std::vector<HardirqDelta> hardirqs;
};

// ============================================================================
// Disk
// ============================================================================

struct DiskSample {
    uint64_t available_kb = 0;
    bool     low_space    = false;
};

// ============================================================================
// IOWait（vmstat 风格系统级快照，全部字段供 IoWaitMonitor 判断使用）
// ============================================================================

struct IoWaitSample {
    uint64_t r       = 0;
    uint64_t b       = 0;
    uint64_t swpd    = 0;
    uint64_t free    = 0;
    uint64_t buff    = 0;
    uint64_t cache   = 0;
    uint64_t dma_buf = 0;
    uint64_t si      = 0;
    uint64_t so      = 0;
    uint64_t bi      = 0;
    uint64_t bo      = 0;
    uint64_t in      = 0;
    uint64_t cs      = 0;
    double   us      = 0.0;
    double   sy      = 0.0;
    double   id      = 0.0;
    double   wa      = 0.0;
    double   st      = 0.0;
    std::string timestamp;
};

// ============================================================================
// Signal（BPF 事件驱动，一次一条）
// ============================================================================

struct SignalEventInfo {
    int  sig = 0;
    int  pid = 0;
    int  tid = 0;
    char comm[16] = {0};
};

}  // namespace system_monitor
