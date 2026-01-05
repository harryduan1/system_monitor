#pragma once

#include <vector>
#include "Collector.h"
#include "ProcReader.h"

namespace system_monitor {

struct ProcessInfo {
    uint64_t pid = 0;
    std::string name;
    // double cpu_usage = 0.0;

    friend std::ostream& operator<<(std::ostream& os, const ProcessInfo& processInfo) {
        os << "pid: " << (int)processInfo.pid << ", " << "name: " << processInfo.name.c_str();
        return os;
    }
};

class ProcessInfoCollector : public Collector {
   public:
    int interval_ms() const override;

    const char* name() const override;

    void collect() override;

   private:
    std::vector<ProcessInfo> process_infos_;

    bool readProcessStat(int pid, std::string& name, uint64_t& proc_cpu_time);
};
}  // namespace system_monitor
