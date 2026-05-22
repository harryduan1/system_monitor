#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "framework/ICollector.h"
#include "framework/IMonitor.h"

namespace system_monitor {

class Engine {
public:
    using CollectorFactory = std::function<std::unique_ptr<ICollector>()>;
    using MonitorFactory   = std::function<std::unique_ptr<IMonitor>()>;

    static Engine* Instance();

    void register_collector(CollectorFactory factory);
    void register_monitor(MonitorFactory factory);

    void init();

    void run();

    void stop();

private:
    Engine() = default;
    ~Engine() = default;
    Engine(const Engine&)            = delete;
    Engine& operator=(const Engine&) = delete;

    struct CollectorEntry {
        std::unique_ptr<ICollector> collector;
        uint64_t                    next_ms = 0;
    };

    static uint64_t now_ms();

    std::vector<CollectorFactory>                        collector_factories_;
    std::vector<MonitorFactory>                          monitor_factories_;
    std::vector<CollectorEntry>                          collector_entries_;
    std::vector<std::unique_ptr<IMonitor>>               monitors_;
    std::array<std::vector<IMonitor*>, kSampleTypeCount> monitors_by_type_;
    std::atomic<bool>                                    running_{false};
};

}  // namespace system_monitor
