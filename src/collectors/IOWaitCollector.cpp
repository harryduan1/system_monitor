#include "collectors/IOWaitCollector.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "HLog.hpp"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_IOWAIT_INFO
REGISTER_COLLECTOR(IOWaitCollector);
#endif

IOWaitCollector::IOWaitCollector() {
    HLOGI(name(), "IOWaitCollector initialized");
}

bool IOWaitCollector::read_vmstat(VmstatInfo& info) {
    std::ifstream file("/proc/vmstat");
    if (!file.is_open()) {
        HLOGE(name(), "Failed to open /proc/vmstat");
        return false;
    }
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string        key;
        uint64_t           value;
        if (iss >> key >> value) {
            if (key == "pgpgin")  info.pgpgin = value;
            else if (key == "pgpgout") info.pgpgout = value;
            else if (key == "pswpin")  info.pswpin = value;
            else if (key == "pswpout") info.pswpout = value;
        }
    }
    return true;
}

bool IOWaitCollector::read_proc_stat(ProcStatInfo& info) {
    std::ifstream file("/proc/stat");
    if (!file.is_open()) {
        HLOGE(name(), "Failed to open /proc/stat");
        return false;
    }
    std::string line;
    if (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string        cpu;
        iss >> cpu;
        iss >> info.user >> info.nice >> info.system >> info.idle >> info.iowait
            >> info.irq  >> info.softirq >> info.steal;
    }
    while (std::getline(file, line)) {
        if (line.find("procs_running") == 0) {
            std::istringstream iss(line);
            std::string        key;
            iss >> key >> info.procs_r;
        } else if (line.find("procs_blocked") == 0) {
            std::istringstream iss(line);
            std::string        key;
            iss >> key >> info.procs_b;
        } else if (line.find("intr") == 0) {
            std::istringstream iss(line);
            std::string        key;
            iss >> key >> info.intr;
        } else if (line.find("ctxt") == 0) {
            std::istringstream iss(line);
            std::string        key;
            iss >> key >> info.ctxt;
        }
    }
    return true;
}

bool IOWaitCollector::read_meminfo(uint64_t& swpd, uint64_t& free_mem, uint64_t& buff, uint64_t& cache) {
    std::ifstream file("/proc/meminfo");
    if (!file.is_open()) {
        HLOGE(name(), "Failed to open /proc/meminfo");
        return false;
    }
    std::string line;
    uint64_t    swap_total = 0;
    uint64_t    swap_free  = 0;

    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string        key;
        uint64_t           value;
        std::string        unit;
        if (iss >> key >> value >> unit) {
            if (key == "SwapTotal:") swap_total = value;
            else if (key == "SwapFree:") swap_free = value;
            else if (key == "MemFree:")  free_mem = value;
            else if (key == "Buffers:")  buff = value;
            else if (key == "Cached:")   cache = value;
        }
    }
    swpd = swap_total - swap_free;
    return true;
}

bool IOWaitCollector::read_dma_buf(uint64_t& dma_buf) {
    std::ifstream file("/sys/kernel/debug/dma_buf/bufinfo");
    if (!file.is_open()) {
        HLOGE(name(), "Failed to open /sys/kernel/debug/dma_buf/bufinfo");
        dma_buf = 0;
        return false;
    }
    std::string line;
    std::string last_line;
    while (std::getline(file, line)) {
        last_line = line;
    }
    if (last_line.empty()) {
        dma_buf = 0;
        return false;
    }
    uint64_t     bytes   = 0;
    unsigned int objects = 0;
    // Parse "Total 102 objects, 119697408 bytes"
    sscanf(last_line.c_str(), "Total %u objects, %lu bytes", &objects, &bytes);
    dma_buf = bytes / 1024;
    return true;
}

void IOWaitCollector::calculate_metrics(const VmstatInfo& prev_vm, const VmstatInfo& curr_vm,
                                       const ProcStatInfo& prev_st, const ProcStatInfo& curr_st,
                                       IoWaitSample& m) {
    m.bi = curr_vm.pgpgin  - prev_vm.pgpgin;
    m.bo = curr_vm.pgpgout - prev_vm.pgpgout;
    m.si = curr_vm.pswpin  - prev_vm.pswpin;
    m.so = curr_vm.pswpout - prev_vm.pswpout;

    uint64_t prev_total = prev_st.user + prev_st.nice + prev_st.system + prev_st.idle +
                          prev_st.iowait + prev_st.irq + prev_st.softirq + prev_st.steal;
    uint64_t curr_total = curr_st.user + curr_st.nice + curr_st.system + curr_st.idle +
                          curr_st.iowait + curr_st.irq + curr_st.softirq + curr_st.steal;
    uint64_t total_diff = curr_total - prev_total;

    if (total_diff > 0) {
        m.us = 100.0 * (curr_st.user   - prev_st.user)   / total_diff;
        m.sy = 100.0 * (curr_st.system - prev_st.system) / total_diff;
        m.id = 100.0 * (curr_st.idle   - prev_st.idle)   / total_diff;
        m.wa = 100.0 * (curr_st.iowait - prev_st.iowait) / total_diff;
        m.st = 100.0 * (curr_st.steal  - prev_st.steal)  / total_diff;
    }

    m.r = curr_st.procs_r;
    m.b = curr_st.procs_b;

    uint64_t swap_total = 0, free_mem = 0, buff = 0, cache = 0;
    read_meminfo(swap_total, free_mem, buff, cache);
    m.swpd  = swap_total;
    m.free  = free_mem;
    m.buff  = buff;
    m.cache = cache;

    read_dma_buf(m.dma_buf);

    m.in = curr_st.intr - prev_st.intr;
    m.cs  = curr_st.ctxt - prev_st.ctxt;

    m.timestamp = get_timestamp();
}

std::string IOWaitCollector::get_timestamp() {
    auto        now   = std::chrono::system_clock::now();
    std::time_t now_t = std::chrono::system_clock::to_time_t(now);
    std::tm     tm_now;
    localtime_r(&now_t, &tm_now);
    std::ostringstream oss;
    oss << std::put_time(&tm_now, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

bool IOWaitCollector::collect(Sample& out) {
    VmstatInfo   curr_vm{};
    ProcStatInfo curr_st{};
    if (!read_vmstat(curr_vm) || !read_proc_stat(curr_st)) return false;

    if (first_sample_) {
        prev_vmstat_  = curr_vm;
        prev_stat_    = curr_st;
        first_sample_ = false;
        return false;  // 第一拍只建立基线
    }

    calculate_metrics(prev_vmstat_, curr_vm, prev_stat_, curr_st, cur_);
    prev_vmstat_ = curr_vm;
    prev_stat_   = curr_st;

    print_vmstat_format(cur_);

    out = {kIoWait, 0, &cur_};
    return true;
}

void IOWaitCollector::print_vmstat_format(const IoWaitSample& m) {
    if (!header_printed_ || line_count_ % 21 == 0) {
        static const char h1[] = "procs -----------memory---------- ---swap-- -----io---- -system-- ------cpu----- -----timestamp-----\n";
        static const char h2[] = " r  b    swpd     free     buff    cache    dma_buf  si   so    bi     bo    in   cs    us sy id wa st           CST\n";
        HLOGI(name(), "%s", h1);
        HLOGI(name(), "%s", h2);
        header_printed_ = true;
    }

    char line[256];
    int  len = snprintf(line, sizeof(line),
             "%2lu %2lu %8lu %8lu %8lu %8lu %8lu %4lu %4lu %6lu %6lu %4lu %4lu %2.0f %2.0f %2.0f %2.0f %2.0f %s\n",
             m.r, m.b,
             m.swpd, m.free, m.buff, m.cache,
             m.dma_buf,
             m.si, m.so, m.bi, m.bo,
             m.in, m.cs,
             m.us, m.sy, m.id, m.wa, m.st,
             m.timestamp.c_str());
    (void)len;
    HLOGI(name(), "%s", line);

    line_count_++;
}

}  // namespace system_monitor
