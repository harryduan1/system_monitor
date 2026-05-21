#include "framework/Engine.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace system_monitor {

uint64_t Engine::now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

Engine* Engine::Instance() {
    static Engine inst;
    return &inst;
}

void Engine::register_collector(CollectorFactory factory) {
    if (factory) collector_factories_.push_back(std::move(factory));
}

void Engine::register_monitor(MonitorFactory factory) {
    if (factory) monitor_factories_.push_back(std::move(factory));
}

void Engine::init() {
    for (auto& factory : collector_factories_) {
        auto collector = factory();
        if (collector) collector_entries_.push_back({std::move(collector), 0});
    }
    for (auto& factory : monitor_factories_) {
        auto monitor = factory();
        if (monitor) monitors_.push_back(std::move(monitor));
    }
    for (auto& monitor : monitors_) {
        for (SampleType sample_type : monitor->subscribe()) {
            if (sample_type < kSampleTypeCount) {
                monitors_by_type_[sample_type].push_back(monitor.get());
            }
        }
    }
}

void Engine::run() {
    if (running_.exchange(true)) return;

    while (running_.load(std::memory_order_relaxed)) {
        uint64_t now         = now_ms();
        uint64_t next_wakeup = UINT64_MAX;

        for (auto& entry : collector_entries_) {
            if (now >= entry.next_ms) {
                Sample sample{};
                if (entry.collector->collect(sample)) {
                    sample.ts_ms = now;
                    for (auto* monitor : monitors_by_type_[sample.type]) {
                        monitor->on_collect(sample);
                    }
                }
                entry.next_ms = now + entry.collector->interval_ms();
            }
            if (entry.next_ms < next_wakeup) next_wakeup = entry.next_ms;
        }

        uint64_t now2 = now_ms();
        if (next_wakeup != UINT64_MAX && next_wakeup > now2) {
            std::this_thread::sleep_for(std::chrono::milliseconds(next_wakeup - now2));
        } else if (next_wakeup == UINT64_MAX) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}

void Engine::stop() {
    running_.store(false, std::memory_order_relaxed);
}

}  // namespace system_monitor
