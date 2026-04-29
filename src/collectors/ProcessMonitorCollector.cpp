#include "ProcessMonitorCollector.hpp"
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_PROCESS_MONITOR_INFO
REGISTER_COLLECTOR(ProcessMonitorCollector);
#endif

const char* ProcessMonitorCollector::name() const {
    return "ProcessMonitorCollector";
}

int ProcessMonitorCollector::interval_ms() const {
    return 5000;
}

ProcessMonitorCollector::ProcessMonitorCollector() {
    page_size_ = sysconf(_SC_PAGESIZE) / 1024;
    HLOGI(name(), "ProcessMonitorCollector initialized");
}

std::unordered_map<std::string, ProcessMonitorCollector::ProcessInfo> ProcessMonitorCollector::find_all_process_info(const std::vector<std::string>& proc_names) {
    std::unordered_map<std::string, ProcessInfo> result;
    std::unordered_set<std::string> names_set(proc_names.begin(), proc_names.end());
    
    DIR* dir = opendir("/proc");
    if (dir == nullptr) {
        return result;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        char* endptr;
        uint64_t pid = strtoull(entry->d_name, &endptr, 10);
        if (*endptr != '\0') {
            continue;
        }

        // 读取cmdline获取可执行文件名
        std::string cmdline_path = "/proc/" + std::string(entry->d_name) + "/cmdline";
        std::ifstream cmdline_file(cmdline_path);
        if (!cmdline_file.is_open()) {
            continue;
        }
        
        std::string cmdline;
        std::getline(cmdline_file, cmdline, '\0');
        if (cmdline.empty()) {
            continue;  // 内核线程的cmdline为空
        }
        
        // 提取文件名（最后一个/后面的部分）
        size_t last_slash = cmdline.rfind('/');
        std::string name_str;
        if (last_slash != std::string::npos) {
            name_str = cmdline.substr(last_slash + 1);
        } else {
            name_str = cmdline;
        }
        
        // 检查是否是我们要监控的进程
        if (names_set.count(name_str) == 0) {
            continue;
        }
        
        // 读取stat文件获取RSS
        std::string stat_path = "/proc/" + std::string(entry->d_name) + "/stat";
        std::ifstream file(stat_path);
        if (!file.is_open()) {
            continue;
        }

        std::string line;
        std::getline(file, line);
        
        // 解析RSS
        std::istringstream iss(line);
        std::string token;
        
        // 跳过前面的字段到RSS字段（第24个字段）
        for (int i = 0; i < 23; ++i) {
            iss >> token;
        }
        
        uint64_t rss_pages;
        if (iss >> rss_pages) {
            ProcessInfo info;
            info.pid = pid;
            info.rss_kb = rss_pages * page_size_;
            result[name_str] = info;
        }
    }

    closedir(dir);
    return result;
}

bool ProcessMonitorCollector::is_system_idle() {
    const auto& config = ConfigManager::GetInstance()->get_config();
    double idle_percent = ConfigManager::GetInstance()->get_idle_percent();
    
    // Check if idle is high - from IOWaitCollector
    return idle_percent > config.process_monitor.idle_high_threshold;
}

void ProcessMonitorCollector::update_process_data(const std::string& proc_name, uint64_t pid, uint64_t rss_kb) {
    const auto& config = ConfigManager::GetInstance()->get_config();
    auto& data = process_data_[proc_name];
    data.proc_name_ = proc_name;
    
    data.last_rss_ = data.current_rss_;  // Save previous RSS
    data.current_rss_ = rss_kb;          // Update current RSS
    
    bool need_reset = (data.rss_baseline_ == 0) || 
                      (data.current_pid_ != 0 && data.current_pid_ != pid);
    
    if (need_reset) {
        HLOGI(name(), "Resetting data for process %s, pid: %lu", proc_name.c_str(), pid);
        if (data.current_pid_ != 0 && data.current_pid_ != pid) {
            HLOGW(name(), "Process %s restarted, old pid: %lu, new pid: %lu, resetting data", 
                  proc_name.c_str(), data.current_pid_, pid);
        }
        data.current_pid_ = pid;
        data.rss_baseline_ = rss_kb;
        data.rss_max_ = rss_kb;
        data.rss_min_ = rss_kb;
        data.rss_sum_ = rss_kb;
        data.sample_count_ = 1;
        data.rss_avg_ = rss_kb;
        data.state_ = ProcessState::IDLE;
        data.rss_peak_ = rss_kb;
        data.burst_rss_ = 0;
        data.memory_leak_reported_ = false;
        data.leak_detect_count_ = 0;
        data.last_rss_ = rss_kb;
        return;
    }
    data.current_pid_ = pid;
    
    data.rss_sum_ += rss_kb;
    data.sample_count_++;
    data.rss_avg_ = static_cast<double>(data.rss_sum_) / data.sample_count_;
    
    if (rss_kb > data.rss_max_) {
        data.rss_max_ = rss_kb;
    }
    if (rss_kb < data.rss_min_ || data.rss_min_ == 0) {
        data.rss_min_ = rss_kb;
    }
    
    if (data.state_ == ProcessState::IDLE) {
        bool ratio_exceed = (data.last_rss_ > 0) && 
                           (static_cast<double>(rss_kb) / data.last_rss_ > config.process_monitor.busy_rss_ratio_threshold);
        bool delta_exceed = (rss_kb > data.last_rss_) && 
                           ((rss_kb - data.last_rss_) > config.process_monitor.busy_rss_delta_threshold);
        
        if (ratio_exceed || delta_exceed) {
            HLOGI(name(), "Process %s entering BUSY state, rss: %lu KB (last: %lu KB)", 
                  proc_name.c_str(), rss_kb, data.last_rss_);
            data.state_ = ProcessState::BUSY;
            data.rss_peak_ = rss_kb;
            data.burst_rss_ = rss_kb;  // Entering burst mode, record current RSS
        }
    } else {
        if (rss_kb > data.rss_peak_) {
            data.rss_peak_ = rss_kb;
        }
        
        uint64_t peak_increase = data.rss_peak_ - data.rss_baseline_;
        uint64_t threshold = data.rss_baseline_ + static_cast<uint64_t>(peak_increase * config.process_monitor.leak_back_to_idle_ratio);
        
        if (rss_kb < threshold) {
            HLOGI(name(), "Process %s returning to IDLE state, rss: %lu KB (peak: %lu KB, baseline: %lu KB)", 
                  proc_name.c_str(), rss_kb, data.rss_peak_, data.rss_baseline_);
            data.state_ = ProcessState::IDLE;
        }
    }
}

void ProcessMonitorCollector::detect_memory_leak(ProcessMonitorData& data) {
    const auto& config = ConfigManager::GetInstance()->get_config();
    uint64_t new_baseline = 0;

    print_mem_info(data);
    if (!is_system_idle()) {
        return;
    }
    
    if (data.burst_rss_ > 0) {
        new_baseline = data.burst_rss_;
    } else {
        new_baseline = data.rss_baseline_;
    }
    
    bool delta_exceed = (data.current_rss_ > new_baseline) && 
                       ((data.current_rss_ - new_baseline) > config.process_monitor.idle_leak_rss_delta_threshold);
    
    if (delta_exceed) {
        data.leak_detect_count_++;
        HLOGD(name(), "Process %s possible leak, count: %d, rss: %lu KB, baseline: %lu KB", 
              data.proc_name_.c_str(), data.leak_detect_count_, data.current_rss_, data.rss_baseline_);
        
        if (data.leak_detect_count_ >= config.process_monitor.leak_detect_count_threshold) {
            if (!data.memory_leak_reported_) {
                data.memory_leak_reported_ = true;
                if (should_report(data.proc_name_)) {
                    HLOGI(name(), "Ready to report memory leak for process %s", data.proc_name_.c_str());
                }
                print_leak_info(data);
                
            }
        }
    } else {
        data.leak_detect_count_ = 0;
    }
}
void ProcessMonitorCollector::print_mem_info(const ProcessMonitorData& data) {
    HLOGI(name(), "Memory Info: %s (pid: %lu) State: %s RSS Current=%lu", 
          data.proc_name_.c_str(), data.current_pid_, 
          data.state_ == ProcessState::IDLE ? "IDLE" : "BUSY", data.current_rss_);
    HLOGI(name(), " Baseline=%lu Peak=%lu Burst=%lu Max=%lu Min=%lu Avg=%.2f Count=%lu",
          data.rss_baseline_, data.rss_peak_, 
          data.burst_rss_, data.rss_max_, data.rss_min_, 
          data.rss_avg_, data.sample_count_);
}
void ProcessMonitorCollector::print_leak_info(const ProcessMonitorData& data) {
    HLOGW(name(), "Memory leak Detected: %s (pid: %lu) State: %s RSS Current=%lu",  
          data.proc_name_.c_str(), data.current_pid_, 
          data.state_ == ProcessState::IDLE ? "IDLE" : "BUSY", data.current_rss_);
    HLOGW(name(), " Baseline=%lu Peak=%lu Burst=%lu Max=%lu Min=%lu Avg=%.2f Count=%lu",
          data.rss_baseline_, data.rss_peak_, 
          data.burst_rss_, data.rss_max_, data.rss_min_, 
          data.rss_avg_, data.sample_count_);
}

bool ProcessMonitorCollector::should_report(const std::string& proc_name) {
    const auto& config = ConfigManager::GetInstance()->get_config();
    for (const auto& name : config.process_monitor.no_report_processes) {
        if (name == proc_name) {
            return false;
        }
    }
    return true;
}



void ProcessMonitorCollector::collect() {
    const auto& config = ConfigManager::GetInstance()->get_config();
    
    // 只扫描一次 /proc 目录，获取所有监控进程的PID和RSS
    auto process_map = find_all_process_info(config.process_monitor.monitor_processes);
    
    // 处理每个监控进程
    for (const auto& proc_name : config.process_monitor.monitor_processes) {
        uint64_t pid = 0;
        uint64_t rss_kb = 0;
        auto it = process_map.find(proc_name);
        if (it != process_map.end()) {
            pid = it->second.pid;
            rss_kb = it->second.rss_kb;
        }
        
        if (pid == 0) {
            if (process_data_.find(proc_name) != process_data_.end()) {
                HLOGW(name(), "Process %s not found, pid was %lu", proc_name.c_str(), process_data_[proc_name].current_pid_);
                process_data_[proc_name].current_pid_ = 0;
            }
            continue;
        }
        
        update_process_data(proc_name, pid, rss_kb);
        
        auto& data = process_data_[proc_name];
        detect_memory_leak(data);
        
        
    }
}

}  // namespace system_monitor
