#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace system_monitor {

struct SystemMonitorConfig {
    static constexpr int DEFAULT_CONFIG_VERSION = 1;
    static constexpr const char* CONFIG_FILE_PATH = "/hover/system_monitor/system_monitor_config.json";
    
    int config_version = DEFAULT_CONFIG_VERSION;
    
    struct IOWaitConfig {
        double iowait_high_threshold = 6.0;
        uint64_t io_rw_high_threshold = 50000;
        uint64_t block_processes_high_threshold = 12;
        uint64_t memory_leak_cache_threshold = 150000;
    };
    IOWaitConfig iowait;
    
    struct ProcessMonitorConfig {
        std::vector<std::string> monitor_processes = {
            "zzlogd",
            "confman2",
            "video_repair_service",
            "captain",
            "fcs",
            "bt_service",
            "gui_manager",
            "sealed_check",
            "camera_service",
            "recovery",
            "power_manager",
            "thermal_engine",
            "TrackManager",
            "vio_hover",
            "battery_service",
            "control_engine",
            "lora_service",
            "gimbal_service",
            "exception_manager",
            "camera_service_pwm",
            "system_monitor"
        };
        std::vector<std::string> no_report_processes = {"camera_service"};
        double busy_rss_ratio_threshold = 1.3;
        uint64_t busy_rss_delta_threshold = 51200;
        double idle_leak_rss_ratio_threshold = 1.2;
        uint64_t idle_leak_rss_delta_threshold = 30720;
        double leak_back_to_idle_ratio = 0.5;
        int leak_detect_count_threshold = 2;
        double idle_high_threshold = 60.0;
    };
    ProcessMonitorConfig process_monitor;
    
    struct SystemState {
        double idle_percent = 0.0;
    };
    SystemState system_state;
};

}  // namespace system_monitor
