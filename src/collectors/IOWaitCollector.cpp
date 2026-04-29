#include "IOWaitCollector.hpp"
#include <fstream>
#include <sstream>
#include <chrono>
#include <iomanip>
#include <sys/stat.h>
#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_IOWAIT_INFO
REGISTER_COLLECTOR(IOWaitCollector);
#endif

const char* IOWaitCollector::name() const {
    return "IOWaitCollector";
}

int IOWaitCollector::interval_ms() const {
    return 1000;
}

IOWaitCollector::IOWaitCollector() {
    HLOGI(name(), "IOWaitCollector initialized");
}

IOWaitCollector::~IOWaitCollector() {}

bool IOWaitCollector::read_vmstat(VmstatInfo& info) {
    std::ifstream file("/proc/vmstat");
    if (!file.is_open()) {
        HLOGE(name(), "Failed to open /proc/vmstat");
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string key;
        uint64_t value;
        if (iss >> key >> value) {
            if (key == "pgpgin") info.pgpgin = value;
            else if (key == "pgpgout") info.pgpgout = value;
            else if (key == "pswpin") info.pswpin = value;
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
        std::string cpu;
        iss >> cpu;
        iss >> info.user >> info.nice >> info.system >> info.idle >> info.iowait
            >> info.irq >> info.softirq >> info.steal;
    }

    while (std::getline(file, line)) {
        if (line.find("procs_running") == 0) {
            std::istringstream iss(line);
            std::string key;
            iss >> key >> info.procs_r;
        } else if (line.find("procs_blocked") == 0) {
            std::istringstream iss(line);
            std::string key;
            iss >> key >> info.procs_b;
        } else if (line.find("intr") == 0) {
            std::istringstream iss(line);
            std::string key;
            iss >> key >> info.intr;
        } else if (line.find("ctxt") == 0) {
            std::istringstream iss(line);
            std::string key;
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
    uint64_t swap_total = 0;
    uint64_t swap_free = 0;
    
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string key;
        uint64_t value;
        std::string unit;
        if (iss >> key >> value >> unit) {
            if (key == "SwapTotal:") {
                swap_total = value;
            } else if (key == "SwapFree:") {
                swap_free = value;
            } else if (key == "MemFree:") {
                free_mem = value;
            } else if (key == "Buffers:") {
                buff = value;
            } else if (key == "Cached:") {
                cache = value;
            }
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

    // Parse "Total 102 objects, 119697408 bytes"
    uint64_t bytes = 0;
    unsigned int objects = 0;
    sscanf(last_line.c_str(), "Total %u objects, %lu bytes", &objects, &bytes);
    
    dma_buf = bytes / 1024;
    return true;
}

void IOWaitCollector::calculate_metrics(const VmstatInfo& prev_vm, const VmstatInfo& curr_vm,
                                       const ProcStatInfo& prev_stat, const ProcStatInfo& curr_stat,
                                       IOWaitMetrics& metrics) {
    const auto& config = ConfigManager::GetInstance()->get_config();
    
    metrics.bi = curr_vm.pgpgin - prev_vm.pgpgin;
    metrics.bo = curr_vm.pgpgout - prev_vm.pgpgout;
    metrics.si = curr_vm.pswpin - prev_vm.pswpin;
    metrics.so = curr_vm.pswpout - prev_vm.pswpout;

    uint64_t prev_total = prev_stat.user + prev_stat.nice + prev_stat.system + prev_stat.idle +
                          prev_stat.iowait + prev_stat.irq + prev_stat.softirq + prev_stat.steal;
    uint64_t curr_total = curr_stat.user + curr_stat.nice + curr_stat.system + curr_stat.idle +
                          curr_stat.iowait + curr_stat.irq + curr_stat.softirq + curr_stat.steal;
    uint64_t total_diff = curr_total - prev_total;

    if (total_diff > 0) {
        metrics.us = 100.0 * (curr_stat.user - prev_stat.user) / total_diff;
        metrics.sy = 100.0 * (curr_stat.system - prev_stat.system) / total_diff;
        metrics.id = 100.0 * (curr_stat.idle - prev_stat.idle) / total_diff;
        metrics.wa = 100.0 * (curr_stat.iowait - prev_stat.iowait) / total_diff;
        metrics.st = 100.0 * (curr_stat.steal - prev_stat.steal) / total_diff;
    }

    // 保存 idle percent
    ConfigManager::GetInstance()->set_idle_percent(metrics.id);

    metrics.r = curr_stat.procs_r;
    metrics.b = curr_stat.procs_b;

    uint64_t swap_total = 0, free_mem = 0, buff = 0, cache = 0;
    read_meminfo(swap_total, free_mem, buff, cache);
    metrics.swpd = swap_total;
    metrics.free = free_mem;
    metrics.buff = buff;
    metrics.cache = cache;
    
    read_dma_buf(metrics.dma_buf);

    metrics.in_ = curr_stat.intr - prev_stat.intr;
    metrics.cs = curr_stat.ctxt - prev_stat.ctxt;

    metrics.timestamp = get_timestamp();
}

void IOWaitCollector::detect_anomaly(IOWaitMetrics& metrics) {
    const auto& config = ConfigManager::GetInstance()->get_config();
    
    metrics.is_iowait_high = metrics.wa >= config.iowait.iowait_high_threshold;
    uint64_t total_io = metrics.bi + metrics.bo;
    metrics.is_io_rw_high = total_io >= config.iowait.io_rw_high_threshold;
    metrics.is_block_processes_high = metrics.b >= config.iowait.block_processes_high_threshold;

    if (metrics.is_iowait_high) {
        if (metrics.is_io_rw_high) {
            if (metrics.is_block_processes_high && metrics.cache <= config.iowait.memory_leak_cache_threshold) {
                metrics.anomaly_type = "memory_leak";
                metrics.anomaly_description = "iowait high + IO rw high + block processes high - possible memory leak";
            } else {
                metrics.anomaly_type = "normal_high_io";
                metrics.anomaly_description = "iowait high + IO rw high + block processes low - normal high IO load";
            }
        } else {
            metrics.anomaly_type = "io_latency_high";
            metrics.anomaly_description = "iowait high + IO rw low - IO latency high";
        }
        HLOGW(name(), "%s", metrics.anomaly_description.c_str());
    }
}

void IOWaitCollector::print_vmstat_format(const IOWaitMetrics& metrics) {
    static int line_count = 0;
    static bool header_printed = false;
    
    const char* log_path = "/data/log/latest/system_log/vmstat.txt";
    
    std::ofstream log_file(log_path, std::ios::app);
    if (!log_file.is_open()) {
        HLOGW(name(), "Failed to open log file: %s", log_path);
        return;
    }
    
    if (!header_printed || line_count % 21 == 0) {
        std::string print_info = "procs -----------memory---------- ---swap-- -----io---- -system-- ------cpu----- -----timestamp-----\n";
        std::string print_info1 = " r  b   swpd   free   buff   cache  dma_buf  si   so    bi    bo   in   cs    us sy id wa st                 CST\n";
        log_file << print_info;
        log_file << print_info1;
        HLOGI(name(), "%s",print_info.c_str()); 
        HLOGI(name(), "%s",print_info1.c_str());
        header_printed = true;
    }
    
    char line[256];
    snprintf(line, sizeof(line),
             "%2lu %2lu %6lu %6lu %6lu %6lu %6lu %4lu %4lu %5lu %5lu %4lu %4lu %2.0f %2.0f %2.0f %2.0f %2.0f %s\n",
             metrics.r, metrics.b,
             metrics.swpd, metrics.free, metrics.buff, metrics.cache,
             metrics.dma_buf,
             metrics.si, metrics.so, metrics.bi, metrics.bo,
             metrics.in_, metrics.cs,
             metrics.us, metrics.sy, metrics.id, metrics.wa, metrics.st,
             metrics.timestamp.c_str());
    HLOGI(name(), "%s", line);
    log_file << line;
    log_file.close();
    
    line_count++;
}

std::string IOWaitCollector::get_timestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t now_t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_now;
    localtime_r(&now_t, &tm_now);
    
    std::ostringstream oss;
    oss << std::put_time(&tm_now, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void IOWaitCollector::collect() {
    VmstatInfo curr_vm;
    ProcStatInfo curr_stat;

    if (!read_vmstat(curr_vm) || !read_proc_stat(curr_stat)) {
        return;
    }

    if (first_sample_) {
        prev_vmstat_ = curr_vm;
        prev_stat_ = curr_stat;
        first_sample_ = false;
        return;
    }

    IOWaitMetrics metrics;
    calculate_metrics(prev_vmstat_, curr_vm, prev_stat_, curr_stat, metrics);
    detect_anomaly(metrics);
    print_vmstat_format(metrics);

    prev_vmstat_ = curr_vm;
    prev_stat_ = curr_stat;
}

}  // namespace system_monitor
