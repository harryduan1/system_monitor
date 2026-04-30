#pragma once
#include <string>
#include "HLog.hpp"

#define ENABLE_DEBUG_PRINTF 0

#define ENABLE_COLLECT_CPU_INFO 1
#define ENABLE_COLLECT_MEM_INFO 1
#define ENABLE_COLLECT_PROCESS_INFO 1
#define ENABLE_COLLECT_GPU_INFO 1
#define ENABLE_COLLECT_TEMP_INFO 1
#define ENABLE_COLLECT_IRQ_INFO 1
#define ENABLE_COLLECT_ZZLOGFS_DISK_SPACE_INFO 1
#define ENABLE_COLLECT_DMESG_INFO 0
#define ENABLE_COLLECT_LOGCAT_INFO 0
#define ENABLE_COLLECT_IOWAIT_INFO 1
#define ENABLE_COLLECT_PROCESS_MONITOR_INFO 1

namespace system_monitor{

class Collector {
public:
    virtual ~Collector() = default;

    // 采集周期（ms）
    virtual int interval_ms() const = 0;

    // 采集一次
    virtual void collect() = 0;

    // 名字（用于日志 tag）
    virtual const char* name() const = 0;
};

}
