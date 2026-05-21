#include "monitors/ProcessLeakMonitor.h"

#include "ConfigManager.hpp"
#include "HLog.hpp"
#include "framework/Register.h"
#include "libets.hpp"
#include "samples/Samples.h"

namespace system_monitor {

#if ENABLE_COLLECT_PROCESS_MONITOR_INFO
REGISTER_MONITOR(ProcessLeakMonitor);
#endif

static const SystemMonitorConfig& pl_cfg() { return ConfigManager::GetInstance()->get_config(); }

ProcessLeakMonitor::ProcessLeakMonitor()
    : camera_service_cpu_low_threshold_(pl_cfg().process_monitor.camera_service_cpu_low_threshold)
    , busy_rss_ratio_threshold_(pl_cfg().process_monitor.busy_rss_ratio_threshold)
    , busy_rss_delta_threshold_(pl_cfg().process_monitor.busy_rss_delta_threshold)
    , idle_leak_rss_delta_threshold_(pl_cfg().process_monitor.idle_leak_rss_delta_threshold)
    , leak_back_to_idle_ratio_(pl_cfg().process_monitor.leak_back_to_idle_ratio)
    , leak_detect_count_threshold_(pl_cfg().process_monitor.leak_detect_count_threshold) {}

void ProcessLeakMonitor::on_collect(const Sample& s) {
    // s.type == kProcess：1 秒一拍到达；本 Monitor 节流到 5 秒一拍判定
    if (last_check_ts_ != 0 && (s.ts_ms - last_check_ts_) < kCheckIntervalMs) {
        return;
    }
    last_check_ts_ = s.ts_ms;

    const auto& ps = *static_cast<const ProcessSample*>(s.payload);

    // 收集本拍出现的进程名集合
    std::unordered_map<std::string, const ProcessInfo*> appeared;
    appeared.reserve(ps.items.size());
    for (const auto& it : ps.items) appeared[it.name] = &it;

    // 缓存 camera_service 的 CPU 使用率，供泄漏判定门控使用
    auto cam_it = appeared.find("camera_service");
    if (cam_it != appeared.end()) {
        camera_service_cpu_ = cam_it->second->cpuUsage;
    }

    const auto& cfg = pl_cfg();
    for (const auto& proc_name : cfg.process_monitor.monitor_processes) {
        auto     it     = appeared.find(proc_name);
        uint64_t pid    = 0;
        uint64_t rss_kb = 0;
        if (it != appeared.end()) {
            pid    = it->second->pid;
            rss_kb = it->second->rss;
        }

        if (pid == 0) {
            if (process_data_.find(proc_name) != process_data_.end()) {
                HLOGW(name(), "Process %s not found, pid was %lu",
                      proc_name.c_str(), process_data_[proc_name].current_pid);
                process_data_[proc_name].current_pid = 0;
            }
            continue;
        }

        // 状态更新永远要做（reset / BUSY/IDLE 切换不依赖 idle）
        update_process_data(proc_name, pid, rss_kb);

        // 内存泄漏判断需要"系统空闲"，且 cached_idle 必须新鲜
        auto& data = process_data_[proc_name];
        print_mem_info(data);
        detect_memory_leak(data);
    }
}

void ProcessLeakMonitor::update_process_data(const std::string& proc_name, uint64_t pid, uint64_t rss_kb) {
    auto& data     = process_data_[proc_name];
    data.proc_name = proc_name;

    data.last_rss    = data.current_rss;
    data.current_rss = rss_kb;

    bool need_reset = (data.rss_baseline == 0) ||
                      (data.current_pid != 0 && data.current_pid != pid);

    if (need_reset) {
        HLOGI(name(), "Resetting data for process %s, pid: %lu", proc_name.c_str(), pid);
        if (data.current_pid != 0 && data.current_pid != pid) {
            HLOGW(name(), "Process %s restarted, old pid: %lu, new pid: %lu, resetting data",
                  proc_name.c_str(), data.current_pid, pid);
        }
        data.current_pid          = pid;
        data.rss_baseline         = rss_kb;
        data.rss_max              = rss_kb;
        data.rss_min              = rss_kb;
        data.rss_sum              = rss_kb;
        data.sample_count         = 1;
        data.rss_avg              = rss_kb;
        data.state                = ProcessState::IDLE;
        data.rss_peak             = 0;
        data.burst_rss            = 0;
        data.memory_leak_reported = false;
        data.leak_detect_count    = 0;
        data.last_rss             = rss_kb;
        return;
    }
    data.current_pid = pid;

    data.rss_sum += rss_kb;
    data.sample_count++;
    data.rss_avg = static_cast<double>(data.rss_sum) / data.sample_count;

    if (rss_kb > data.rss_max) data.rss_max = rss_kb;
    if (rss_kb < data.rss_min || data.rss_min == 0) data.rss_min = rss_kb;

    if (data.state == ProcessState::IDLE) {
        bool ratio_exceed = (data.last_rss > 0) &&
                            (static_cast<double>(rss_kb) / data.last_rss > busy_rss_ratio_threshold_);
        bool delta_exceed = (rss_kb > data.last_rss) &&
                            ((rss_kb - data.last_rss) > busy_rss_delta_threshold_);

        if (ratio_exceed || delta_exceed) {
            HLOGI(name(), "Process %s entering BUSY state, rss: %lu KB (last: %lu KB)",
                  proc_name.c_str(), rss_kb, data.last_rss);
            data.state     = ProcessState::BUSY;
            data.rss_peak  = rss_kb;
            data.burst_rss = rss_kb;
        }
    } else {
        if (rss_kb > data.rss_peak) data.rss_peak = rss_kb;
        uint64_t peak_increase = data.rss_peak - data.rss_baseline;
        uint64_t threshold = data.rss_baseline + static_cast<uint64_t>(peak_increase * leak_back_to_idle_ratio_);
        if (rss_kb < threshold) {
            HLOGI(name(), "Process %s returning to IDLE state, rss: %lu KB (peak: %lu KB, baseline: %lu KB)",
                  proc_name.c_str(), rss_kb, data.rss_peak, data.rss_baseline);
            data.state = ProcessState::IDLE;
        }
    }
}

void ProcessLeakMonitor::detect_memory_leak(ProcessLeakState& data) {
    

    // 仅在 camera_service CPU 使用率低于阈值时，认为系统处于"空闲"，才做泄漏判定
    if (camera_service_cpu_ >= camera_service_cpu_low_threshold_) return;

    uint64_t new_baseline = (data.burst_rss > 0) ? data.burst_rss : data.rss_baseline;
    bool delta_exceed = (data.current_rss > new_baseline) &&
                        ((data.current_rss - new_baseline) > idle_leak_rss_delta_threshold_);

    if (delta_exceed) {
        data.leak_detect_count++;
        HLOGD(name(), "Process %s possible leak, count: %d, rss: %lu KB, baseline: %lu KB",
              data.proc_name.c_str(), data.leak_detect_count, data.current_rss, data.rss_baseline);

        if (data.leak_detect_count >= leak_detect_count_threshold_) {
            if (!data.memory_leak_reported) {
                data.memory_leak_reported = true;
                if (should_report(data.proc_name)) {
                    HLOGI(name(), "Ready to report memory leak for process %s", data.proc_name.c_str());
                    report_mem_leak(data);
                }
                print_leak_info(data);
            }
        }
    } else {
        data.leak_detect_count = 0;
    }
}

void ProcessLeakMonitor::report_mem_leak(const ProcessLeakState& data) {
    auto event_builder = zz::ets::ETS::Instance().NewEvent();
    event_builder.SetEventType("memory_leak")
        .SetCategory(zz::ets::EventCategory::CATEGORY_SYSTEM)
        .SetModuleId("system_monitor")
        .SetPriority(zz::ets::Priority::PRIORITY_HIGH)
        .AddString("process_name", data.proc_name.c_str())
        .AddInt("pid", static_cast<int>(data.current_pid))
        .AddInt("rss_current", static_cast<int>(data.current_rss))
        .AddInt("rss_baseline", static_cast<int>(data.rss_baseline))
        .AddInt("rss_max", static_cast<int>(data.rss_max))
        .AddInt("rss_min", static_cast<int>(data.rss_min))
        .AddDouble("rss_avg", static_cast<double>(data.rss_avg))
        .AddInt("rss_burst", static_cast<int>(data.burst_rss))
        .AddString("state", data.state == ProcessState::IDLE ? "IDLE" : "BUSY")
        .Track();
    HLOGI(name(), "Reported memory leak event for process %s", data.proc_name.c_str());
}

void ProcessLeakMonitor::print_mem_info(const ProcessLeakState& data) {
    HLOGI(name(), "Memory Info: %s (pid: %lu) State: %s RSS Current=%lu",
          data.proc_name.c_str(), data.current_pid,
          data.state == ProcessState::IDLE ? "IDLE" : "BUSY", data.current_rss);
    HLOGI(name(), " Baseline=%lu Peak=%lu Burst=%lu Max=%lu Min=%lu Avg=%.2f Count=%lu",
          data.rss_baseline, data.rss_peak, data.burst_rss, data.rss_max, data.rss_min,
          data.rss_avg, data.sample_count);
}

void ProcessLeakMonitor::print_leak_info(const ProcessLeakState& data) {
    HLOGW(name(), "Memory leak Detected: %s (pid: %lu) State: %s RSS Current=%lu",
          data.proc_name.c_str(), data.current_pid,
          data.state == ProcessState::IDLE ? "IDLE" : "BUSY", data.current_rss);
    HLOGW(name(), " Baseline=%lu Peak=%lu Burst=%lu Max=%lu Min=%lu Avg=%.2f Count=%lu",
          data.rss_baseline, data.rss_peak, data.burst_rss, data.rss_max, data.rss_min,
          data.rss_avg, data.sample_count);
}

bool ProcessLeakMonitor::should_report(const std::string& proc_name) const {
    const auto& cfg = pl_cfg();
    for (const auto& n : cfg.process_monitor.no_report_processes) {
        if (n == proc_name) return false;
    }
    return true;
}

}  // namespace system_monitor
