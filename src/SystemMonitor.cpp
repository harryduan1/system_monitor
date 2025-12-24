#include "SystemMonitor.h"

#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

namespace system_monitor {

static uint64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void SystemMonitor::run() {
    while (true) {
        uint64_t now = now_ms();

        for (auto& item : collectors_) {
            if (now - item.last_run_time >= item.collector->interval_ms()) {
                item.collector->collect();
                item.last_run_time = now;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));  // 500ms循环一次
    }
}

void SystemMonitor::register_creator(Creator creator) { creators_.push_back(std::move(creator)); }

void SystemMonitor::init() {
    for (auto& c : creators_) {
        collectors_.push_back({std::move(c()), 0});
    }
}
}  // namespace system_monitor
