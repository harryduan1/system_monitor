#pragma once

#include <vector>
#include "framework/Types.h"

namespace system_monitor {

class IMonitor {
public:
    virtual ~IMonitor() = default;

    virtual const char* name() const = 0;

    virtual std::vector<SampleType> subscribe() const = 0;

    virtual void on_collect(const Sample& s) = 0;
};

}  // namespace system_monitor
