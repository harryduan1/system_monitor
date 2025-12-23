#pragma once

#include "Collector.h"
#include "ProcReader.h"
// #include "hlog.h"

namespace system_monitor{

class DmesgCollector : public Collector {
public:
    int interval_ms() const override;

    const char* name() const override;

    void collect() override;
};
}
