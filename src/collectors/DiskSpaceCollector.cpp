#include "collectors/DiskSpaceCollector.h"

#include <sys/statvfs.h>

#include <cstdio>

#include "HLog.hpp"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_ZZLOGFS_DISK_SPACE_INFO
REGISTER_COLLECTOR(DiskSpaceCollector);
#endif

bool DiskSpaceCollector::collect(Sample& out) {
    struct statvfs st{};
    if (statvfs("/zzlogfs", &st) != 0) {
        HLOGW(name(), "statvfs failed on /zzlogfs");
        return false;
    }

    uint64_t available_bytes = (uint64_t)st.f_bavail * st.f_frsize;
    cur_.available_kb        = available_bytes / 1024;
    cur_.low_space           = cur_.available_kb < kMinSpaceLimitKB;

    HLOGI(name(), "DiskSpaceInfo zzlogfs available_kb: %lu, low_space: %d",
          cur_.available_kb, (int)cur_.low_space);

    if (cur_.low_space) {
        interval_ms_ = 10 * 60 * 1000;  // 10 minutes
        FILE* fp = fopen("/dev/kmsg", "w");
        if (fp) {
            fprintf(fp, "[system_monitor] Warning: Low disk space on zzlogfs.\n");
            fclose(fp);
        }
    } else {
        interval_ms_ = 5 * 1000;  // 5 seconds
    }

    out = {kDisk, 0, &cur_};
    return true;
}

}  // namespace system_monitor
