#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include "framework/IMonitor.h"

namespace system_monitor {

enum class ProcessState { IDLE, BUSY };

// 搬自现状 ProcessMonitorData
struct ProcessLeakState {
    std::string  proc_name;
    uint64_t     current_pid          = 0;
    uint64_t     rss_baseline         = 0;
    uint64_t     rss_max              = 0;
    uint64_t     rss_min              = 0;
    uint64_t     rss_sum              = 0;
    uint64_t     sample_count         = 0;
    double       rss_avg              = 0.0;
    ProcessState state                = ProcessState::IDLE;
    uint64_t     rss_peak             = 0;
    uint64_t     burst_rss            = 0;
    uint64_t     last_rss             = 0;
    uint64_t     current_rss          = 0;
    bool         memory_leak_reported = false;
    int          leak_detect_count    = 0;
};

// 订阅 {kIoWait, kProcess}：
//   收到 kIoWait → 缓存 idle + ts
//   收到 kProcess → 用缓存 idle 做"系统空闲"门控，再做泄漏判断
class ProcessLeakMonitor : public IMonitor {
public:
    ProcessLeakMonitor();

    const char*             name() const override      { return "ProcessLeakMonitor"; }
    std::vector<SampleType> subscribe() const override { return {kProcess}; }
    void                    on_collect(const Sample& s) override;

private:
    void update_process_data(const std::string& proc_name, uint64_t pid, uint64_t rss_kb);
    void detect_memory_leak(ProcessLeakState& data);
    void report_mem_leak(const ProcessLeakState& data);
    void print_mem_info(const ProcessLeakState& data);
    void print_leak_info(const ProcessLeakState& data);
    bool should_report(const std::string& proc_name) const;

    double   camera_service_cpu_ = 0.0;
    uint64_t last_check_ts_  = 0;   // 上一次执行 leak 判定的时间戳，节流到 5 秒一拍

    static constexpr uint64_t kCheckIntervalMs = 5000;

    const double   camera_service_cpu_low_threshold_;
    const double   busy_rss_ratio_threshold_;
    const uint64_t busy_rss_delta_threshold_;
    const uint64_t idle_leak_rss_delta_threshold_;
    const double   leak_back_to_idle_ratio_;
    const int      leak_detect_count_threshold_;

    std::unordered_map<std::string, ProcessLeakState> process_data_;
};

}  // namespace system_monitor
