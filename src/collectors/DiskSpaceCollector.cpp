#include "DiskSpaceCollector.hpp"

#include <fstream>
#include <sstream>
#include <sys/statvfs.h>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_ZZLOGFS_DISK_SPACE_INFO
REGISTER_COLLECTOR(DiskSpaceCollector);
#endif

void DiskSpaceCollector::collect() {
    struct statvfs stat {};

    if (statvfs("/zzlogfs", &stat) != 0) {
        printf("DiskSpaceCollector: statvfs failed on /zzlogfs");
        return;
    }

    uint64_t available_bytes = stat.f_bavail * stat.f_frsize;
    uint64_t available_kb = available_bytes / 1024;

    if (available_kb < MIN_SPACE_LIMIT_SIZE) {
        set_interval_ms(10 * 60 * 1000); // 10 minutes

        FILE* fp = fopen("/dev/kmsg", "w");
        if (fp) {
            fprintf(fp, "[system_monitor] Warning: Low disk space on zzlogfs.\n");
            fclose(fp);
        }
    } else {
        set_interval_ms(5 * 1000);  // 5 seconds
    }
}
}  // namespace system_monitor
