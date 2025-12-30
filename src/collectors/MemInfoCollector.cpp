#include "MemInfoCollector.hpp"
#include "CollectorRegistrar.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace system_monitor {

static CollectorRegistrar<MemInfoCollector> reg;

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

    std::cout << info << std::endl;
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
        // 每个对象开头是一个 size，例如： 00004096 00000002 00080007 00000003 ion_dma_buf 00067017
        // 这些行以数字开头
        if (is_size_line(line)) {
            uint64_t size = parse_size(line);
            if (size > 0) {
                dmaInfo.dma_bufs[size]++;  // accumulate count of same size
            }
        }

        // 最后一行:
        // Total 98 objects, 115703808 bytes
        if (line.rfind("Total ", 0) == 0 && line.find("objects") != std::string::npos) {
            parse_total_line(line, dmaInfo);
        }
    }

    HLOGI(name(), "Total dma_bufs: {DmaInfo.dma_total: %lu}, total size: {DmaInfo.dma_buf_size: %lu}", dmaInfo.dma_total, dmaInfo.dma_buf_size);
    for (auto& [size, count] : dmaInfo.dma_bufs) {
        HLOGI(name(), "dma_buf size: {DmaInfo.size: %lu}, count: {DmaInfo.count: %lu}", size, count);
    }

    printf("Total dma_bufs: {DmaInfo.dma_total: %lu}, total size: {DmaInfo.dma_buf_size: %lu}\n", dmaInfo.dma_total, dmaInfo.dma_buf_size);
    printf("[\n");
    for (auto& [size, count] : dmaInfo.dma_bufs) {
        printf("{DmaInfo.size: %lu, DmaInfo.count: %lu} \n", size, count);
    }
    printf("]\n");
}

bool MemInfoCollector::is_size_line(const std::string& s) {
    if (s.empty()) return false;
    // 判断第一列是不是全是 hex 数字
    // 前面有可能有空格，需要 trim
    size_t pos = 0;
    while (pos < s.size() && s[pos] == ' ') pos++;

    // 第一段必须是 8 位十六进制
    for (int i = 0; i < 8 && pos + i < s.size(); i++) {
        if (!isxdigit(s[pos + i])) return false;
    }
    return true;
}

uint64_t MemInfoCollector::parse_size(const std::string& line) {
    // 第一列8字符 hex 代表字节数
    std::stringstream ss;
    std::string size_hex;

    std::istringstream iss(line);
    iss >> size_hex;
    if (size_hex.size() != 8) return 0;

    uint64_t size = 0;
    std::stringstream(size_hex) >> std::hex >> size;
    return size;
}

void MemInfoCollector::parse_total_line(const std::string& line, DmaInfo& info) {
    // 格式: Total 98 objects, 115703808 bytes
    // 提取两个数字：98 和 115703808
    std::string word;
    std::istringstream iss(line);

    iss >> word;               // Total
    iss >> info.dma_total;     // 98
    iss >> word;               // objects,
    iss >> info.dma_buf_size;  // 115703808
    // iss >> "bytes" 忽略
}
}  // namespace system_monitor