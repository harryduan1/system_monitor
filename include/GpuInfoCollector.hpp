#include "Collector.h"
#include "ProcReader.h"

namespace system_monitor {

struct GpuInfo {
    uint64_t freq = 0;     // Hz
    double temp1 = 0.0;    // 摄氏度
    double temp2 = 0.0;    // 摄氏度
    double usage = 0.0;    // %
#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const GpuInfo& gpuInfo) {
        os << "freq: " << gpuInfo.freq << " Hz, temp1: " << gpuInfo.temp1 << " C, temp2: " << gpuInfo.temp2 << " C, usage: " << gpuInfo.usage << " %";
        return os;
    }
#endif
};

class GpuInfoCollector : public Collector {
public:
    int interval_ms() const override {
        return 5000;
    }

    const char* name() const override {
        return "gpuinfo";
    }

    void collect() override;

private:
    bool readUint64(const std::string& path, uint64_t& out);
    bool readGpuBusy(uint64_t& busy, uint64_t& total);
};

} // namespace system_monitor
