#include "LogcatCollector.hpp"
#include "CollectorRegistrar.hpp"

#include <iostream>

namespace system_monitor{

#if ENABLE_COLLECT_LOGCAT_INFO
static CollectorRegistrar<LogcatCollector> reg;
#endif

void LogcatCollector::collect() {
    struct log_msg msg;
    while (android_logger_list_read(logger_, &msg) > 0) {
        const char* payload = msg.msg();
        printf("[logcat] %s \n", payload);
    }
}

} // namespace system_monitor