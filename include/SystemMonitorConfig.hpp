#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace system_monitor {

struct SystemMonitorConfig {
    // Warning: Every time you modify the config, you must update DEFAULT_CONFIG_VERSION.
    // Otherwise, /hover/system_monitor/system_monitor_config.json will not be updated.
    static constexpr int DEFAULT_CONFIG_VERSION = 4;
    static constexpr const char* CONFIG_FILE_PATH =
        "/hover/system_monitor/system_monitor_config.json";

    int config_version = DEFAULT_CONFIG_VERSION;

    struct IOWaitConfig {
        double   iowait_high_threshold          = 8.0;
        uint64_t io_rw_high_threshold           = 50000;
        uint64_t block_processes_high_threshold = 12;
        uint64_t memory_leak_cache_threshold    = 150000;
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
            "system_monitor",
            "event_tracking"
        };
        std::vector<std::string> no_report_processes = {"camera_service"};
        double   busy_rss_ratio_threshold      = 1.3;
        uint64_t busy_rss_delta_threshold      = 51200;
        uint64_t idle_leak_rss_delta_threshold = 30720;
        double   leak_back_to_idle_ratio       = 0.5;
        int      leak_detect_count_threshold   = 1;
        double   camera_service_cpu_low_threshold = 30.0;
    };
    ProcessMonitorConfig process_monitor;
};

}  // namespace system_monitor
