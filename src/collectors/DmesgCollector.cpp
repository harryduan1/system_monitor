#include "DmesgCollector.hpp"
#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_DMESG_INFO
REGISTER_COLLECTOR(DmesgCollector);
#endif
int DmesgCollector::interval_ms() const { return 1000; }

const char* DmesgCollector::name() const { return "dmesg"; }

void DmesgCollector::collect() {
    std::string data;
    // if (read_file("/dev/kmsg", data)) {
    //     std::cout << "[dmesg]\n" << data;
    // }
    // std::cout << "[dmesg]\n" << data;
}
}  // namespace system_monitor
