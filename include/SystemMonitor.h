#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>
#include <thread>

#include "Collector.h"
#include "ConfigManager.hpp"

namespace system_monitor {
class SystemMonitor {
   public:
    using Creator = std::function<std::unique_ptr<Collector>()>;
    static SystemMonitor *GetInstance() {
        SystemMonitor *sin = instance_.load(std::memory_order_acquire);
        if (!sin) {
            std::lock_guard<std::mutex> lock_instance(mt_instance_);
            sin = instance_.load(std::memory_order_relaxed);
            if (!sin) {
                sin = new SystemMonitor();
                instance_.store(sin, std::memory_order_release);
            }
        }
        return sin;
    }
    virtual ~SystemMonitor() {}

    void register_creator(Creator creator);

    void init();

    void run();

   private:
    struct Entry {
        std::unique_ptr<Collector> collector;
        uint64_t last_run_time;
    };
    std::vector<Creator> creators_;
    std::vector<Entry> collectors_;
    SystemMonitor() {}
    SystemMonitor(const SystemMonitor &) = delete;
    SystemMonitor &operator=(const SystemMonitor &) = delete;
    SystemMonitor(SystemMonitor &&) = delete;
    inline static std::atomic<SystemMonitor *> instance_;
    inline static std::mutex mt_instance_;
};
}  // namespace system_monitor
