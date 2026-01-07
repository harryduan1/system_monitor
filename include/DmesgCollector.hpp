#pragma once

#include "Collector.h"
#include <fcntl.h>
#include <unistd.h>
#include <string>
#include <sys/uio.h>

namespace system_monitor{

class DmesgCollector : public Collector {
public:
    ~DmesgCollector() {
        if (fd_ >= 0) close(fd_);
    }
    int interval_ms() const override;

    const char* name() const override;

    void collect() override;
private:
    int fd_ = -1;   // /dev/kmsg fd

    void parseKmsgLine(const std::string& line);

};
}
