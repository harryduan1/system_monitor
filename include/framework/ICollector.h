#pragma once

#include <cstdint>
#include "framework/Types.h"

namespace system_monitor {

class ICollector {
public:
    virtual ~ICollector() = default;

    virtual const char* name() const = 0;

    virtual uint32_t interval_ms() const = 0;

    virtual SampleType type() const = 0;

    virtual bool collect(Sample& out) = 0;
};

}  // namespace system_monitor
