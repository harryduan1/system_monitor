#pragma once

#include <array>

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

class TemperatureCollector : public ICollector {
public:
    TemperatureCollector();
    ~TemperatureCollector() override;

    const char* name() const override        { return "temperatureInfo"; }
    uint32_t    interval_ms() const override { return 3000; }
    SampleType  type() const override        { return kTemp; }
    bool        collect(Sample& out) override;

private:
    float readTemp(int index);

    std::array<int, kMaxTempSensors> zone_nums_{0, 16, 19, 20, 22, 17, 21, 18, 23};
    std::array<int, kMaxTempSensors> temp_fds_{};
    TempSample                       cur_{};
};

}  // namespace system_monitor
