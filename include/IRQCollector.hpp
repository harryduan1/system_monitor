#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "Collector.h"
#include "ProcReader.h"

namespace system_monitor {

struct SoftirqDelta {
    std::string name;
    uint64_t total_prev = 0;
    uint64_t total_curr = 0;
    int64_t delta = 0;
    double rate = 0.0;
    std::string anomaly;  // warning / high / critical
};

struct HardirqDelta {
    uint64_t irq_num = 0;
    std::string irq_name;
    uint64_t total_prev = 0;
    uint64_t total_curr = 0;
    int64_t delta = 0;
    double rate = 0.0;
    std::string anomaly;
};

struct IRQReport {
    std::vector<SoftirqDelta> softirqs;
    std::vector<HardirqDelta> hardirqs;

#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const IRQReport& report) {
        os << "Softirqs:" << std::endl;
        for (const auto& softirq : report.softirqs) {
            os << "softirq.name:" << softirq.name << ", softirq.delta:" << softirq.delta
               << ", softirq.rate:" << softirq.rate << ", softirq.total:" << softirq.total_curr
               << ", softirq.anomaly:" << softirq.anomaly.c_str() << std::endl;
        }

        os << "Hardirqs:" << std::endl;
        for (const auto& hardirq : report.hardirqs) {
            os << "hardirq.num:" << hardirq.irq_num << ", hardirq.name:" << hardirq.irq_name
               << ", hardirq.delta:" << hardirq.delta << ", hardirq.rate:" << hardirq.rate
               << ", hardirq.total:" << hardirq.total_curr << ", hardirq.anomaly:" << hardirq.anomaly.c_str()
               << std::endl;
        }

        return os;
    }
#endif
};

class IRQCollector : public Collector {
   public:
    IRQCollector();
    int interval_ms() const override { return 3000; }

    const char* name() const override { return "irqInfo"; }

    void collect() override;

   private:
    uint64_t interval_;
    std::unordered_map<std::string, uint64_t> prev_softirq_;
    std::unordered_map<uint64_t, uint64_t> prev_hardirq_;
    std::chrono::steady_clock::time_point last_time_;

    std::vector<HardirqDelta> collectHardirqDelta();

    std::vector<SoftirqDelta> collectSoftirqDelta();
};

}  // namespace system_monitor
