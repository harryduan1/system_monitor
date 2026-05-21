#pragma once

#include <cstdint>

namespace system_monitor {

enum SampleType : uint32_t {
    kCpu = 0,
    kMem,
    kProcess,
    kGpu,
    kTemp,
    kIrq,
    kDisk,
    kIoWait,
    kDmesg,
    kLogcat,
    kSignalMonitor,
    kSampleTypeCount
};

struct Sample {
    SampleType  type;
    uint64_t    ts_ms;
    const void* payload;
};

}  // namespace system_monitor
