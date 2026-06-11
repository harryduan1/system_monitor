#pragma once

#include <string>
#include <unordered_map>

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

class ProcessInfoCollector : public ICollector {
public:
    ProcessInfoCollector();
    ~ProcessInfoCollector();

    const char* name() const override        { return "processInfo"; }
    uint32_t    interval_ms() const override { return 1000; }
    SampleType  type() const override        { return kProcess; }
    bool        collect(Sample& out) override;

private:
    struct CpuStat {
        uint64_t user, nice, system, idle, iowait, irq, softirq, steal;
    };
    bool readTotalCpuStat(CpuStat& stat);
    bool readProcessStatFast(int pid, ProcessInfo& info);
    bool readProcessIoFast(int pid, uint64_t& writeBytes, uint64_t& wChar);
    uint32_t getTotalMemoryKB();

    uint32_t pageSize_;
    uint32_t cachedMemTotalKB_ = 0;
    int      cachedCpuCores_   = 0;

    CpuStat                                  lastCpuStat_ = {};
    std::unordered_map<int, uint64_t>        lastProcessCpuTime_;
    std::unordered_map<int, std::string>     procNameCache_;
    std::unordered_map<int, int>             statFdCache_;
    std::unordered_map<int, int>             ioFdCache_;

    ProcessSample cur_;
};

}  // namespace system_monitor
