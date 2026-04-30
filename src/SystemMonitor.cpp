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
        uint64_t next_wakeup = UINT64_MAX;

        for (auto& item : collectors_) {
            if (now - item.last_run_time >= item.collector->interval_ms()) {
                item.collector->collect();
                item.last_run_time = now;
            }
            
            // 计算下次需要执行的时间
            uint64_t next_run = item.last_run_time + item.collector->interval_ms();
            if (next_run < next_wakeup) {
                next_wakeup = next_run;
            }
        }
        
        if (next_wakeup != UINT64_MAX) {
            uint64_t sleep_ms = next_wakeup > now ? (next_wakeup - now) : 1;
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}

void SystemMonitor::register_creator(Creator creator) { creators_.push_back(std::move(creator)); }

void SystemMonitor::init() {
    ConfigManager::GetInstance()->init();
    
    for (auto& c : creators_) {
        collectors_.push_back({std::move(c()), 0});
    }
}
}  // namespace system_monitor
