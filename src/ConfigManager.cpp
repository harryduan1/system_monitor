#include "ConfigManager.hpp"
#include <fstream>
#include <sstream>
#include <cstdio>

namespace system_monitor {

std::atomic<ConfigManager*> ConfigManager::instance_;
std::mutex ConfigManager::mt_instance_;

ConfigManager* ConfigManager::GetInstance() {
    ConfigManager* sin = instance_.load(std::memory_order_acquire);
    if (!sin) {
        std::lock_guard<std::mutex> lock_instance(mt_instance_);
        sin = instance_.load(std::memory_order_relaxed);
        if (!sin) {
            sin = new ConfigManager();
            instance_.store(sin, std::memory_order_release);
        }
    }
    return sin;
}

bool ConfigManager::init() {
    std::lock_guard<std::mutex> lock(mutex_);
    return load_config();
}

bool ConfigManager::load_config() {
    try {
        HLOGI("ConfigManager","config version=%d \n", SystemMonitorConfig::DEFAULT_CONFIG_VERSION);
        std::ifstream file(SystemMonitorConfig::CONFIG_FILE_PATH);
        if (!file.is_open()) {
            HLOGW("ConfigManager", "Failed to open config file, writing default config");
            return write_default_config();
        }
        
        json root;
        file >> root;
        
        if (!check_and_fix_version(root)) {
            HLOGW("ConfigManager", "Version check failed, writing default config");
            return write_default_config();
        }
        
        if (!parse_config(root)) {
            HLOGW("ConfigManager", "Failed to parse config, writing default config");
            return write_default_config();
        }
        
        config_loaded_ = true;
        HLOGI("ConfigManager", "Config loaded successfully");
        return true;
    } catch (const std::exception& e) {
        HLOGE("ConfigManager", "Exception loading config: %s", e.what());
        return write_default_config();
    }
}

bool ConfigManager::check_and_fix_version(const json& root) {
    if (!root.contains("config_version")) {
        HLOGW("ConfigManager", "Config missing version field");
        return false;
    }
    
    int version = root["config_version"];
    if (version != SystemMonitorConfig::DEFAULT_CONFIG_VERSION) {
        HLOGW("ConfigManager", 
              "Config version mismatch: expected %d, got %d", 
              SystemMonitorConfig::DEFAULT_CONFIG_VERSION, version);
        return false;
    }
    
    return true;
}

bool ConfigManager::parse_config(const json& root) {
    from_json(root, config_);
    return true;
}

bool ConfigManager::write_default_config() {
    try {
        SystemMonitorConfig default_cfg;
        
        json root;
        to_json(root, default_cfg);
        
        std::ofstream file(SystemMonitorConfig::CONFIG_FILE_PATH);
        if (!file.is_open()) {
            HLOGE("ConfigManager", "Failed to open config file for writing");
        } else {
            file << root.dump(4);
            bool write_success = file.good();
            file.close();
            
            if (!write_success) {
                HLOGE("ConfigManager", "Failed to write config file (disk full or I/O error)");
                // 尝试删除可能损坏的文件
                std::remove(SystemMonitorConfig::CONFIG_FILE_PATH);
            } else {
                HLOGI("ConfigManager", "Default config written to file");
            }
        }
        
        // 无论写入是否成功，都使用内存中的默认配置
        config_ = std::move(default_cfg);
        config_loaded_ = true;
        
        return true;
    } catch (const std::exception& e) {
        HLOGE("ConfigManager", "Exception writing config: %s", e.what());
        return false;
    }
}

bool ConfigManager::reload() {
    std::lock_guard<std::mutex> lock(mutex_);
    return load_config();
}

const SystemMonitorConfig& ConfigManager::get_config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

double ConfigManager::get_idle_percent() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_.system_state.idle_percent;
}

void ConfigManager::set_idle_percent(double idle_percent) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_.system_state.idle_percent = idle_percent;
}

void ConfigManager::from_json(const json& root, SystemMonitorConfig& cfg) {
    if (root.contains("config_version")) {
        cfg.config_version = root["config_version"];
    }
    
    if (root.contains("iowait")) {
        const json& iowait = root["iowait"];
        if (iowait.contains("iowait_high_threshold")) {
            cfg.iowait.iowait_high_threshold = iowait["iowait_high_threshold"];
        }
        if (iowait.contains("io_rw_high_threshold")) {
            cfg.iowait.io_rw_high_threshold = iowait["io_rw_high_threshold"];
        }
        if (iowait.contains("block_processes_high_threshold")) {
            cfg.iowait.block_processes_high_threshold = iowait["block_processes_high_threshold"];
        }
        if (iowait.contains("memory_leak_cache_threshold")) {
            cfg.iowait.memory_leak_cache_threshold = iowait["memory_leak_cache_threshold"];
        }
    }
    
    if (root.contains("process_monitor")) {
        const json& pm = root["process_monitor"];
        if (pm.contains("monitor_processes")) {
            cfg.process_monitor.monitor_processes = pm["monitor_processes"].get<std::vector<std::string>>();
        }
        if (pm.contains("no_report_processes")) {
            cfg.process_monitor.no_report_processes = pm["no_report_processes"].get<std::vector<std::string>>();
        }
        if (pm.contains("busy_rss_ratio_threshold")) {
            cfg.process_monitor.busy_rss_ratio_threshold = pm["busy_rss_ratio_threshold"];
        }
        if (pm.contains("busy_rss_delta_threshold")) {
            cfg.process_monitor.busy_rss_delta_threshold = pm["busy_rss_delta_threshold"];
        }
        if (pm.contains("idle_leak_rss_ratio_threshold")) {
            cfg.process_monitor.idle_leak_rss_ratio_threshold = pm["idle_leak_rss_ratio_threshold"];
        }
        if (pm.contains("idle_leak_rss_delta_threshold")) {
            cfg.process_monitor.idle_leak_rss_delta_threshold = pm["idle_leak_rss_delta_threshold"];
        }
        if (pm.contains("leak_back_to_idle_ratio")) {
            cfg.process_monitor.leak_back_to_idle_ratio = pm["leak_back_to_idle_ratio"];
        }
        if (pm.contains("leak_detect_count_threshold")) {
            cfg.process_monitor.leak_detect_count_threshold = pm["leak_detect_count_threshold"];
        }
        if (pm.contains("idle_high_threshold")) {
            cfg.process_monitor.idle_high_threshold = pm["idle_high_threshold"];
        }
    }
}

void ConfigManager::to_json(json& root, const SystemMonitorConfig& cfg) {
    root["config_version"] = cfg.config_version;
    
    root["iowait"]["iowait_high_threshold"] = cfg.iowait.iowait_high_threshold;
    root["iowait"]["io_rw_high_threshold"] = cfg.iowait.io_rw_high_threshold;
    root["iowait"]["block_processes_high_threshold"] = cfg.iowait.block_processes_high_threshold;
    root["iowait"]["memory_leak_cache_threshold"] = cfg.iowait.memory_leak_cache_threshold;
    
    root["process_monitor"]["monitor_processes"] = cfg.process_monitor.monitor_processes;
    root["process_monitor"]["no_report_processes"] = cfg.process_monitor.no_report_processes;
    root["process_monitor"]["busy_rss_ratio_threshold"] = cfg.process_monitor.busy_rss_ratio_threshold;
    root["process_monitor"]["busy_rss_delta_threshold"] = cfg.process_monitor.busy_rss_delta_threshold;
    root["process_monitor"]["idle_leak_rss_ratio_threshold"] = cfg.process_monitor.idle_leak_rss_ratio_threshold;
    root["process_monitor"]["idle_leak_rss_delta_threshold"] = cfg.process_monitor.idle_leak_rss_delta_threshold;
    root["process_monitor"]["leak_back_to_idle_ratio"] = cfg.process_monitor.leak_back_to_idle_ratio;
    root["process_monitor"]["leak_detect_count_threshold"] = cfg.process_monitor.leak_detect_count_threshold;
    root["process_monitor"]["idle_high_threshold"] = cfg.process_monitor.idle_high_threshold;
}

}  // namespace system_monitor
