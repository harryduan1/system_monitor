#pragma once

#include <vector>
#include "Collector.h"
#include "ProcReader.h"
// #include "hlog.h"

namespace system_monitor {

struct CpuInfo {
    uint8_t cpu_id = -1;

    // CPU 使用时间占比（百分比）
    double user = 0;     // user
    double sys = 0;      // system
    double nice = 0;     // nice
    double idle = 0;     // idle
    double iowait = 0;   // wa
    double irq = 0;      // hi (hardware interrupt)
    double softirq = 0;  // si
    double steal = 0;    // st

    // CPU 频率（kHz）
    uint32_t cur_freq = 0;

    // CPU 温度（摄氏度）
    uint32_t temp = 0;

    // 是否 online
    bool online = true;
#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const CpuInfo& cpuInfo) {
        os << "cpu_id: " << (int)cpuInfo.cpu_id << ", " << "online: " << cpuInfo.online << ", "
           << "cur_freq: " << cpuInfo.cur_freq << ", " << "temp: " << cpuInfo.temp << ", " << "user: " << cpuInfo.user
           << ", "
              "sys:"
           << cpuInfo.sys << ", " << "nice: " << cpuInfo.nice << ", " << "idle: " << cpuInfo.idle << ", "
           << "iowait: " << cpuInfo.iowait << ", " << "irq: " << cpuInfo.irq << ", " << "softirq: " << cpuInfo.softirq
           << ", " << "steal: " << cpuInfo.steal;
        return os;
    }
#endif
};

struct CpuTimes {
    uint64_t user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;

    uint64_t total() const { return user + nice + system + idle + iowait + irq + softirq + steal; }
#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const CpuTimes& cpuTimes) {
        os << "user: " << cpuTimes.user << ", " << "nice: " << cpuTimes.nice << ", " << "system: " << cpuTimes.system << ", " << "idle: " << cpuTimes.idle << ", " << "iowait: " << cpuTimes.iowait << ", " << "irq: " << cpuTimes.irq << ", " << "softirq: " << cpuTimes.softirq << ", " << "steal: " << cpuTimes.steal;
        return os;
    }
#endif
};

struct CpuTasksInfo {
    int total_tasks = 0;  // 总任务数
    int running = 0;      // 运行中任务数
    int sleeping = 0;     // 睡眠中任务数
    int stopped = 0;      // 停止任务数
    int zombie = 0;       // 僵尸任务数
};

class CpuInfoCollector : public Collector {
   public:
    CpuInfoCollector();
    int interval_ms() const override;

    const char* name() const override;

    void collect() override;

   private:
    bool read_cpu_times(int cpu_id, CpuTimes& out);

    int read_cpu_freq(int cpu_id);

    bool read_cpu_online(int cpu_id);
    
    int read_cpu_temp(uint8_t cpu_id);

    CpuTasksInfo get_cpu_tasks_info();

    uint8_t cpuCount_;  // CPU 数量
    std::vector<CpuTimes> prevCpuTimes_;
};
}  // namespace system_monitor
