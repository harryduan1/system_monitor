#include "SystemMonitor.h"
#include "CpuInfoCollector.hpp"
#include "DmesgCollector.hpp"

using namespace system_monitor;

int main(int argc, char* argv[]) {
    SystemMonitor::GetInstance()->init();
    SystemMonitor::GetInstance()->run();
    return 0;
}