#pragma once

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

constexpr uint32_t kMinSpaceLimitKB = 51200;  // 50MB

class DiskSpaceCollector : public ICollector {
public:
    const char* name() const override        { return "diskSpaceInfo"; }
    uint32_t    interval_ms() const override { return interval_ms_; }
    SampleType  type() const override        { return kDisk; }
    bool        collect(Sample& out) override;

private:
    int        interval_ms_ = 5 * 1000;
    DiskSample cur_{};
};

}  // namespace system_monitor
