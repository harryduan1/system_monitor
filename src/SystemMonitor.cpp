#include "SystemMonitor.h"

#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

namespace system_monitor {

void SystemMonitor::run() {
    for (auto& item : collectors_) {
        threads_.emplace_back([c = item.get()]() {
            int interval = c->interval_ms();
            while (true) {
                c->collect();
                std::this_thread::sleep_for(std::chrono::milliseconds(interval));
            }
        });
    }
    for (auto& t : threads_) t.join();
}

void SystemMonitor::register_creator(Creator creator) { creators_.push_back(std::move(creator)); }

void SystemMonitor::init() {
    for (auto& c : creators_) {
        collectors_.push_back(std::move(c()));
    }
}
}  // namespace system_monitor
