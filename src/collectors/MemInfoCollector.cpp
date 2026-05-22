#include "collectors/MemInfoCollector.h"

#include <fstream>
#include <sstream>
#include <string>

#include "HLog.hpp"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_MEM_INFO
REGISTER_COLLECTOR(MemInfoCollector);
#endif

bool MemInfoCollector::collect(Sample& out) {
    std::ifstream meminfo("/proc/meminfo");
    if (!meminfo.is_open()) return false;

    std::string line;
    uint64_t    MemTotal = 0;
    uint64_t    MemFree = 0;
    uint64_t    Buffers = 0;
    uint64_t    Cached = 0;
    uint64_t    SwapTotal = 0;
    uint64_t    SwapFree = 0;
    uint64_t    MemAvailable = 0;

    while (std::getline(meminfo, line)) {
        std::istringstream ss(line);
        std::string        key;
        uint64_t           value;
        std::string        unit;
        ss >> key >> value >> unit;  // 单位一般是 kB

        if (key == "MemTotal:")
            MemTotal = value;
        else if (key == "MemFree:")
            MemFree = value;
        else if (key == "Buffers:")
            Buffers = value;
        else if (key == "Cached:")
            Cached = value;
        else if (key == "SwapTotal:")
            SwapTotal = value;
        else if (key == "SwapFree:")
            SwapFree = value;
        else if (key == "MemAvailable:")
            MemAvailable = value;
    }

    MemInfo& info     = cur_.mem;
    info.mem_total    = MemTotal / 1024;
    info.mem_free     = MemFree / 1024;
    info.buffers      = Buffers / 1024;
    info.cached       = Cached / 1024;
    info.mem_available= MemAvailable / 1024;
    info.mem_used     = (MemTotal - MemFree - Buffers - Cached) / 1024;
    info.swap_total   = SwapTotal / 1024;
    info.swap_free    = SwapFree / 1024;
    info.swap_used    = (SwapTotal > SwapFree ? (SwapTotal - SwapFree) : 0) / 1024;

    HLOGI(name(),
          "MemInfo mem_total: {MemInfo.mem_total: %u}, mem_free: {MemInfo.mem_free: %u}, mem_used: {MemInfo.mem_used: "
          "%u}, buffers: {MemInfo.buffers: %u}, cached: {MemInfo.cached: %u}, mem_available: {MemInfo.mem_available: "
          "%u}, swap_total: {MemInfo.swap_total: %u}, swap_free: {MemInfo.swap_free: %u}, swap_used: "
          "{MemInfo.swap_used: %u",
          info.mem_total, info.mem_free, info.mem_used, info.buffers, info.cached, info.mem_available,
          info.swap_total, info.swap_free, info.swap_used);

    out = {kMem, 0, &cur_};
    return true;
}

}  // namespace system_monitor
