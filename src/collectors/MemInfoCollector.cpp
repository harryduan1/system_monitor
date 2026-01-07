#include "MemInfoCollector.hpp"
#include "CollectorRegistrar.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace system_monitor {

#if ENABLE_COLLECT_MEM_INFO
REGISTER_COLLECTOR(MemInfoCollector);
#endif

void MemInfoCollector::collect() {
    std::ifstream meminfo("/proc/meminfo");
    if (!meminfo.is_open()) {
        std::cerr << "[meminfo] Failed to open /proc/meminfo\n";
        return;
    }

    std::string line;
    uint64_t MemTotal = 0;
    uint64_t MemFree = 0;
    uint64_t Buffers = 0;
    uint64_t Cached = 0;
    uint64_t SwapTotal = 0;
    uint64_t SwapFree = 0;
    uint64_t MemAvailable = 0;

    while (std::getline(meminfo, line)) {
        std::istringstream ss(line);
        std::string key;
        uint64_t value;
        std::string unit;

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

    meminfo.close();

    MemInfo info;

    info.mem_total = MemTotal / 1024;
    info.mem_free = MemFree / 1024;
    info.buffers = Buffers / 1024;
    info.cached = Cached / 1024;
    info.mem_available = MemAvailable / 1024;

    info.mem_used = (MemTotal - MemFree - Buffers - Cached) / 1024;

    info.swap_total = SwapTotal / 1024;
    info.swap_free = SwapFree / 1024;
    info.swap_used = (SwapTotal > SwapFree ? (SwapTotal - SwapFree) : 0) / 1024;

#if ENABLE_DEBUG_PRINTF
    std::cout << info << std::endl;
#endif
    HLOGI(name(),
          "MemInfo mem_total: {MemInfo.mem_total: %u}, mem_free: {MemInfo.mem_free: %u}, mem_used: {MemInfo.mem_used: "
          "%u}, buffers: {MemInfo.buffers: %u}, cached: {MemInfo.cached: %u}, mem_available: {MemInfo.mem_available: "
          "%u}, swap_total: {MemInfo.swap_total: %u}, swap_free: {MemInfo.swap_free: %u}, swap_used: "
          "{MemInfo.swap_used: %u",
          info.mem_total, info.mem_free, info.mem_used, info.buffers, info.cached, info.mem_available, info.swap_total,
          info.swap_free, info.swap_used);

    CollectDmaInfo();
}

void MemInfoCollector::CollectDmaInfo() {
    DmaInfo dmaInfo{};
    dmaInfo.dma_bufs.clear();

    std::ifstream ifs("/sys/kernel/debug/dma_buf/bufinfo");
    if (!ifs.is_open()) {
        return;
    }

    std::string line;

    while (std::getline(ifs, line)) {
        if (line.empty())
            continue;

        // 遇到数据行（第一列是数字，且没有 `:`）
        if (isdigit(line[0]) && line.find(':') == std::string::npos) {
            parseObjectLine(line, dmaInfo);
            continue;
        }

        // 解析最后一行: Total X objects, Y bytes
        if (line.rfind("Total", 0) == 0) {
            uint64_t objects = 0;
            uint64_t bytes = 0;

            // 格式: Total 98 objects, 115703808 bytes
            std::stringstream ss(line);
            std::string tmp;

            ss >> tmp;         // "Total"
            ss >> objects;     // 98
            ss >> tmp;         // "objects,"
            ss >> bytes;       // 115703808
            ss >> tmp;         // "bytes"

            dmaInfo.dma_total = objects;
            dmaInfo.dma_buf_size = bytes;

            continue;
        }
    }

    HLOGI(name(), "Total dma_bufs: {DmaInfo.dma_total: %lu}, total size: {DmaInfo.dma_buf_size: %lu}", dmaInfo.dma_total, dmaInfo.dma_buf_size);
    for (auto& [size, count] : dmaInfo.dma_bufs) {
        HLOGI(name(), "dma_buf size: {DmaInfo.size: %lu}, count: {DmaInfo.count: %lu}", size, count);
    }
#if ENABLE_DEBUG_PRINTF
    std::cout << dmaInfo << std::endl;
#endif
}

void MemInfoCollector::parseObjectLine(const std::string &line, DmaInfo &info)
{
    std::stringstream ss(line);
    std::string size_str;

    // size flags mode count exp_name ino
    uint64_t size = 0;
    uint64_t flags = 0;
    uint64_t mode = 0;
    uint64_t count = 0;
    std::string exp_name;
    uint64_t ino = 0;

    ss >> size_str >> flags >> mode >> count >> exp_name >> ino;

    // 十进制解析，因为前导零只是 padding
    size = std::stoull(size_str, nullptr, 10);

    // 统计 size 个数
    info.dma_bufs[size]++;
}
}  // namespace system_monitor