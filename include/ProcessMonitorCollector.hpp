#pragma once

#include <unordered_map>
#include <vector>
#include <string>
#include <cstdint>

#include "Collector.h"
#include "ConfigManager.hpp"

namespace system_monitor {

enum class ProcessState {
    IDLE,
    BUSY
};

struct ProcessMonitorData {
    std::string proc_name_;
    uint64_t current_pid_ = 0;
    
    uint64_t rss_baseline_ = 0;
    uint64_t rss_max_ = 0;
    uint64_t rss_min_ = 0;
    uint64_t rss_sum_ = 0;
    uint64_t sample_count_ = 0;
    double rss_avg_ = 0.0;
    
    ProcessState state_ = ProcessState::IDLE;
    uint64_t rss_peak_ = 0;
    uint64_t burst_rss_ = 0;
    uint64_t last_rss_ = 0;
    uint64_t current_rss_ = 0;
    
    bool memory_leak_reported_ = false;
    int leak_detect_count_ = 0;
};

class ProcessMonitorCollector : public Collector {
public:
    ProcessMonitorCollector();
    
    int interval_ms() const override;
    const char* name() const override;
    void collect() override;

private:
    struct ProcessInfo {
        uint64_t pid;
        uint64_t rss_kb;
    };
    
    std::unordered_map<std::string, ProcessInfo> find_all_process_info(const std::vector<std::string>& proc_names);
    bool is_system_idle();
    void update_process_data(const std::string& proc_name, uint64_t pid, uint64_t rss_kb);
    void detect_memory_leak(ProcessMonitorData& data);
    void print_leak_info(const ProcessMonitorData& data);
    void print_mem_info(const ProcessMonitorData& data);
    bool should_report(const std::string& proc_name);

    std::unordered_map<std::string, ProcessMonitorData> process_data_;
    uint32_t page_size_;
};

}  // namespace system_monitor
