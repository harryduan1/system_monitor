#pragma once

#include <vector>

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

struct CpuTimes {
    uint64_t user    = 0;
    uint64_t nice    = 0;
    uint64_t system  = 0;
    uint64_t idle    = 0;
    uint64_t iowait  = 0;
    uint64_t irq     = 0;
    uint64_t softirq = 0;
    uint64_t steal   = 0;

    uint64_t total() const {
        return user + nice + system + idle + iowait + irq + softirq + steal;
    }
};

class CpuInfoCollector : public ICollector {
public:
    CpuInfoCollector();

    const char* name() const override        { return "cpuinfo"; }
    uint32_t    interval_ms() const override { return 1000; }
    SampleType  type() const override        { return kCpu; }
    bool        collect(Sample& out) override;

private:
    bool        read_all_cpu_times(std::vector<CpuTimes>& out);
    int         read_cpu_freq(int cpu_id);
    std::string read_policy_file(uint8_t policy_id);
    bool        read_cpu_online(int cpu_id);
    float       read_cpu_temp(uint8_t cpu_id);

    uint8_t               cpuCount_ = 0;
    std::vector<CpuTimes> prevCpuTimes_;
    std::vector<CpuTimes> curCpuTimes_;
    CpuSample             cur_{};
};

}  // namespace system_monitor
