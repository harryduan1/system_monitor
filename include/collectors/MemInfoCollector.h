#pragma once

#include <string>

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

class MemInfoCollector : public ICollector {
public:
    const char* name() const override        { return "meminfo"; }
    uint32_t    interval_ms() const override { return 2000; }
    SampleType  type() const override        { return kMem; }
    bool        collect(Sample& out) override;

private:
    MemSample cur_{};
};

}  // namespace system_monitor
