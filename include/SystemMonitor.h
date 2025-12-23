#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>
#include <thread>

#include "Collector.h"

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
    std::vector<Creator> creators_;
    std::vector<std::unique_ptr<Collector>> collectors_;
    std::vector<std::thread> threads_;
    SystemMonitor() {}
    SystemMonitor(const SystemMonitor &) = delete;
    SystemMonitor &operator=(const SystemMonitor &) = delete;
    SystemMonitor(SystemMonitor &&) = delete;
    inline static std::atomic<SystemMonitor *> instance_;
    inline static std::mutex mt_instance_;
};
}  // namespace system_monitor
