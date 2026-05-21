#pragma once

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

class GpuInfoCollector : public ICollector {
public:
    const char* name() const override        { return "gpuinfo"; }
    uint32_t    interval_ms() const override { return 5000; }
    SampleType  type() const override        { return kGpu; }
    bool        collect(Sample& out) override;

private:
    bool readGpuBusy(uint64_t& busy, uint64_t& total);

    GpuSample cur_{};
};

}  // namespace system_monitor
