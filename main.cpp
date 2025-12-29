#include "SystemMonitor.h"
#include "CpuInfoCollector.hpp"
#include "DmesgCollector.hpp"

using namespace system_monitor;

#undef LOG_TAG
#define LOG_TAG "system_monitor"

int main(int argc, char* argv[]) {
    hlog::init(LOG_TAG, hlog::INFO, "./system_monitor.hlog");
    SystemMonitor::GetInstance()->init();
    SystemMonitor::GetInstance()->run();
    return 0;
}