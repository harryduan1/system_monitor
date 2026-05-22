#include "collectors/GpuInfoCollector.h"

#include <fstream>

#include "HLog.hpp"
#include "ProcReader.h"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_GPU_INFO
REGISTER_COLLECTOR(GpuInfoCollector);
#endif

bool GpuInfoCollector::readGpuBusy(uint64_t& busy, uint64_t& total) {
    std::ifstream fin("/sys/class/kgsl/kgsl-3d0/gpubusy");
    if (!fin.is_open()) return false;
    fin >> busy >> total;
    return true;
}

bool GpuInfoCollector::collect(Sample& out) {
    long gpuclk = 0;
    if (!read_file_value("/sys/class/kgsl/kgsl-3d0/gpuclk", gpuclk)) return false;
    cur_.freq = gpuclk;

    long temp1_raw = 0, temp2_raw = 0;
    read_file_value("/sys/devices/virtual/thermal/thermal_zone15/temp", temp1_raw);
    read_file_value("/sys/devices/virtual/thermal/thermal_zone24/temp", temp2_raw);
    cur_.temp1 = temp1_raw / 1000.0;
    cur_.temp2 = temp2_raw / 1000.0;

    uint64_t busy = 0, total = 0;
    if (readGpuBusy(busy, total) && total > 0) {
        cur_.usage = (double)busy * 100.0 / (double)total;
    } else {
        cur_.usage = 0.0;
    }

    HLOGI(name(), "GpuInfo { freq: %lu, temp1: %.2f, temp2: %.2f, usage: %.2f }",
          cur_.freq, cur_.temp1, cur_.temp2, cur_.usage);

    out = {kGpu, 0, &cur_};
    return true;
}

}  // namespace system_monitor
