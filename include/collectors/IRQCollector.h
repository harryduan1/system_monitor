#pragma once

#include <chrono>
#include <unordered_map>

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

class IRQCollector : public ICollector {
public:
    IRQCollector();

    const char* name() const override        { return "irqInfo"; }
    uint32_t    interval_ms() const override { return 3000; }
    SampleType  type() const override        { return kIrq; }
    bool        collect(Sample& out) override;

private:
    void collectSoftirqDelta(std::vector<SoftirqDelta>& out);
    void collectHardirqDelta(std::vector<HardirqDelta>& out);

    uint64_t                                  interval_ = 1;
    std::unordered_map<std::string, uint64_t> prev_softirq_;
    std::unordered_map<uint64_t, uint64_t>    prev_hardirq_;
    std::chrono::steady_clock::time_point     last_time_;

    IrqSample                                 cur_{};
};

}  // namespace system_monitor
