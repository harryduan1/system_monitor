#pragma once
#include "SystemMonitor.h"

namespace system_monitor {

template<typename T>
class CollectorRegistrar {
public:
    CollectorRegistrar() {
        SystemMonitor::GetInstance()->register_creator([]() {
            return std::make_unique<T>();
        });
    }
};

} // namespace system_monitor
