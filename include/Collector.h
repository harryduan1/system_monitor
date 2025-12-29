#pragma once
#include <string>
#include "HLog.hpp"

namespace system_monitor{

class Collector {
public:
    virtual ~Collector() = default;

    // 采集周期（ms）
    virtual int interval_ms() const = 0;

    // 采集一次
    virtual void collect() = 0;

    // 名字（用于日志 tag）
    virtual const char* name() const = 0;
};

}
