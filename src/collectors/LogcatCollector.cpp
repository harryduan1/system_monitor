#include "LogcatCollector.hpp"

#include <iostream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_LOGCAT_INFO
REGISTER_COLLECTOR(LogcatCollector);
#endif

void LogcatCollector::collect() {
    if (!logger_) return;
    struct log_msg msg;
    while (true) {
        int ret = android_logger_list_read(logger_, &msg);

        if (ret > 0) {
            ParseLogMsg(msg);
        } else if (ret == -EAGAIN) {
            // 没有新日志，正常情况，sleep 一下继续
            // printf("No new log, sleep 2ms\n");
            usleep(2000);
        } else {
            // 其它错误
            // printf("Read logcat error: %s\n", strerror(errno));
            usleep(10000);
        }
    }
}

void LogcatCollector::ParseLogMsg(struct log_msg &msg) {
    // logger_entry_v3 兼容 v1/v2
    struct logger_entry_v3 *entry = &msg.entry_v3;

    uint16_t hdrSize = entry->hdr_size ? entry->hdr_size : sizeof(struct logger_entry);

    char *payload = (char *)msg.buf + hdrSize;
    int payloadLen = entry->len;

    // payload 格式: <priority><tag>\0<message>\0
    if (payloadLen <= 0) return;

    char prio = payload[0];

    // 获取 tag
    const char *tag = payload + 1;
    const char *msgStart = tag + strlen(tag) + 1;

    if (msgStart >= payload + payloadLen) return;

    LogcatItem item;
    item.pid = entry->pid;
    item.tid = entry->tid;
    item.timestampNs = (uint64_t)entry->sec * 1000000000ULL + entry->nsec;

    // priority 映射
    switch (prio) {
        case ANDROID_LOG_VERBOSE:
            item.priority = "V";
            break;
        case ANDROID_LOG_DEBUG:
            item.priority = "D";
            break;
        case ANDROID_LOG_INFO:
            item.priority = "I";
            break;
        case ANDROID_LOG_WARN:
            item.priority = "W";
            break;
        case ANDROID_LOG_ERROR:
            item.priority = "E";
            break;
        case ANDROID_LOG_FATAL:
            item.priority = "F";
            break;
        default:
            item.priority = "?";
            break;
    }

    item.tag = tag;
    item.msg = msgStart;

#if ENABLE_DEBUG_PRINTF
    printf("[%lu] %s/%d %s: %s\n", item.timestampNs, item.priority.c_str(), item.pid, item.tag.c_str(),
           item.msg.c_str());
#endif
}

}  // namespace system_monitor