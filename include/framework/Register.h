#pragma once

#include "framework/Engine.h"

#define ENABLE_COLLECT_CPU_INFO                1
#define ENABLE_COLLECT_MEM_INFO                1
#define ENABLE_COLLECT_PROCESS_INFO            1
#define ENABLE_COLLECT_GPU_INFO                1
#define ENABLE_COLLECT_TEMP_INFO               1
#define ENABLE_COLLECT_IRQ_INFO                1
#define ENABLE_COLLECT_ZZLOGFS_DISK_SPACE_INFO 1
#define ENABLE_COLLECT_DMESG_INFO              0
#define ENABLE_COLLECT_LOGCAT_INFO             0
#define ENABLE_COLLECT_IOWAIT_INFO             1
#define ENABLE_COLLECT_PROCESS_MONITOR_INFO    1
#define ENABLE_COLLECT_SIGNAL_MONITOR_INFO     1

namespace system_monitor {

template <typename T>
struct CRegistrar {
    CRegistrar() {
        Engine::Instance()->register_collector([]() { return std::make_unique<T>(); });
    }
};

template <typename T>
struct MRegistrar {
    MRegistrar() {
        Engine::Instance()->register_monitor([]() { return std::make_unique<T>(); });
    }
};

#define REGISTER_COLLECTOR(T) static ::system_monitor::CRegistrar<T> _rc_##T
#define REGISTER_MONITOR(T)   static ::system_monitor::MRegistrar<T> _rm_##T

}  // namespace system_monitor
