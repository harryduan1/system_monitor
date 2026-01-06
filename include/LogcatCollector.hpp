#include <android/log.h>
#include <fcntl.h>
#include <log/log.h>
#include <log/log_read.h>
#include <log/logger.h>
#include <log/logprint.h>

#include "Collector.h"

namespace system_monitor {

struct LogcatItem {
    int pid;
    int tid;
    std::string tag;
    std::string msg;
    std::string priority;
    uint64_t timestampNs;
};

class LogcatCollector : public Collector {
   public:
    /*
    logcat设置android_logger_list_open的mode为非阻塞的话，会导致android_logger_list_read可能会读不到新生成的日志，
    如果设置为阻塞的话，会导致android_logger_list_read循环读不结束，所以如果要收集locat完整日志的话，需要单独开一个线程，然后阻塞打开读
    如果不单独开线程，会影响其他模块的日志收集。
    */
    LogcatCollector() {
        logger_ = android_logger_list_open(LOG_ID_MAIN,  // log buffer
                                           O_RDONLY,     // mode
                                           0,            // tail = read from newest
                                           getuid()      // uid
        );
    }

    ~LogcatCollector() {
        if (logger_) android_logger_list_close(logger_);
    }

    int interval_ms() const override { return 1000; }

    const char* name() const override { return "logcat"; }

    void collect() override;

   private:
    logger_list* logger_{nullptr};

    void ParseLogMsg(struct log_msg& msg);
};

}  // namespace system_monitor
