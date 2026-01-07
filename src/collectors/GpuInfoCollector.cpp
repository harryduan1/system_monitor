#include "GpuInfoCollector.hpp"

#include <fstream>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_GPU_INFO
REGISTER_COLLECTOR(GpuInfoCollector);
#endif

bool GpuInfoCollector::readUint64(const std::string& path, uint64_t& out) {
    std::ifstream fin(path);
    if (!fin.is_open()) return false;
    fin >> out;
    return true;
}

bool GpuInfoCollector::readGpuBusy(uint64_t& busy, uint64_t& total) {
    std::ifstream fin("/sys/class/kgsl/kgsl-3d0/gpubusy");
    if (!fin.is_open()) return false;

    fin >> busy >> total;
    return true;
}

void GpuInfoCollector::collect() {
    GpuInfo info{};
    uint64_t gpuclk = 0;
    if (!readUint64("/sys/class/kgsl/kgsl-3d0/gpuclk", gpuclk)) {
        std::cerr << "Failed to read gpuclk" << std::endl;
        return;
    }

    info.freq = gpuclk;

    uint64_t temp1_raw = 0, temp2_raw = 0;

    readUint64("/sys/devices/virtual/thermal/thermal_zone15/temp", temp1_raw);
    readUint64("/sys/devices/virtual/thermal/thermal_zone24/temp", temp2_raw);

    info.temp1 = temp1_raw / 1000.0;
    info.temp2 = temp2_raw / 1000.0;

    uint64_t busy = 0, total = 0;
    if (readGpuBusy(busy, total) && total > 0) {
        info.usage = (double)busy * 100.0 / (double)total;
    } else {
        info.usage = 0.0;
    }
    HLOGI(name(), "GpuInfo { freq: %lu, temp1: %.2f, temp2: %.2f, usage: %.2f }", gpuclk, info.temp1, info.temp2, info.usage);
#if ENABLE_DEBUG_PRINTF
    std::cout << info << std::endl;
#endif
}
}  // namespace system_monitor
