#include <log/log.h>
#include <log/log_read.h>
#include <log/logger.h>
#include <log/logprint.h>
#include <android/log.h>
#include <fcntl.h>

#include "Collector.h"

namespace system_monitor {

class LogcatCollector : public Collector {
   public:
    LogcatCollector() {
        logger_ = android_logger_list_open(
            LOG_ID_MAIN,                  // log buffer
            O_RDONLY | O_NONBLOCK,        // mode
            0,                            // tail = read from newest
            0                             // pid = all processes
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
};

}  // namespace system_monitor
