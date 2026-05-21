#pragma once

#include <unordered_map>
#include <vector>

#include "Collector.h"
#include "ProcReader.h"

namespace system_monitor {

struct ProcessInfo {
    uint64_t pid = 0;
    std::string name;
    char state;
    double cpuUsage = 0.0;  // %
    int64_t priority;
    // int64_t nice;
    uint64_t vsize;  // bytes
    uint64_t rss;    // pages
    // uint64_t shared;   // bytes
    double memUsage;   // %
    uint64_t rawCpu;   // utime + stime + cutime + cstime
    uint64_t lastCpu;  // P (processor)

#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const ProcessInfo& processInfo) {
        os << "pid: " << (int)processInfo.pid << ", name: " << processInfo.name.c_str()
           << ", cpuUsage: " << processInfo.cpuUsage << ", priority: " << processInfo.priority
           << ", vsize: " << processInfo.vsize << ", rss: " << processInfo.rss << ", memUsage: " << processInfo.memUsage
           << ", lastCpu: " << processInfo.lastCpu;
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

class ProcessInfoCollector : public Collector {
   public:
    ProcessInfoCollector();

    int interval_ms() const override { return 1000; };

    const char* name() const override { return "processInfo"; };

    void collect() override;

   private:
    uint32_t pageSize_;
    uint32_t clkTck_;

    uint64_t lastTotalCpuTime_ = 0;
    std::unordered_map<uint64_t, uint64_t> lastProcessCpuTime_;
    
    // 缓存不变的值以减少系统调用
    uint32_t cachedMemTotalKB_ = 0;
    int cachedCpuCores_ = 0;

    uint64_t readTotalCpuTime();
    // uint64_t readProcessCpuTime(int pid);
    bool readProcessStatFast(int pid, ProcessInfo& info, CpuTasksInfo& cpuTaskInfo);
    // bool readProcessStatus(int pid, ProcessInfo& info);
    uint32_t getTotalMemoryKB();
    // void get_cpu_tasks_info(int pid, CpuTasksInfo& cpuTasksInfo);
};
}  // namespace system_monitor
