#include "IRQCollector.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_IRQ_INFO
REGISTER_COLLECTOR(IRQCollector);
#endif

IRQCollector::IRQCollector() { last_time_ = std::chrono::steady_clock::now(); }

void IRQCollector::collect() {
    auto now = std::chrono::steady_clock::now();
    interval_ = std::chrono::duration_cast<std::chrono::seconds>(now - last_time_).count();
    if (interval_ == 0) interval_ = 1;

    IRQReport rpt;

    // softirq
    rpt.softirqs = collectSoftirqDelta();

    // hardirq
    rpt.hardirqs = collectHardirqDelta();

    HLOGI(name(), "softirqs:");
    for (auto& s : rpt.softirqs) {
        HLOGI(name(),
              "SoftirqDelta name: {SoftirqDelta.name: %s}, delta: {SoftirqDelta.delta: %ld}, rate: {SoftirqDelta.rate: "
              "%.2f}, total: {SoftirqDelta.total: %lu}, anomaly: {SoftirqDelta.anomaly: %s}",
              s.name.c_str(), s.delta, s.rate, s.total_curr, s.anomaly.c_str());
    }
    HLOGI(name(), "hardirqs:");
    for (auto& h : rpt.hardirqs) {
        HLOGI(name(),
              "HardirqDelta irq_num: {HardirqDelta.irq_num: %lu}, irq_name: {HardirqDelta.irq_name: %s}, delta: "
              "{HardirqDelta.delta: %ld}, rate: {HardirqDelta.rate: %.2f}, total: {HardirqDelta.total: %lu},anomaly: "
              "{HardirqDelta.anomaly: %s}",
              h.irq_num, h.irq_name.c_str(), h.delta, h.rate, h.total_curr, h.anomaly.c_str());
    }
#if ENABLE_DEBUG_PRINTF
    std::cout << rpt << std::endl;
#endif

    last_time_ = now;
}

std::vector<SoftirqDelta> IRQCollector::collectSoftirqDelta() {
    std::vector<SoftirqDelta> result;

    std::ifstream fin("/proc/softirqs");
    std::string line;
    bool skip_header = true;

    while (std::getline(fin, line)) {
        if (skip_header) {
            skip_header = false;
            continue;
        }

        std::stringstream ss(line);
        std::string name;
        ss >> name;
        name.pop_back();  // remove ':'

        uint64_t val = 0, sum = 0;
        while (ss >> val) sum += val;

        uint64_t prev = prev_softirq_.count(name) ? prev_softirq_[name] : 0;
        int64_t delta = (int64_t)sum - (int64_t)prev;
        double rate = delta / (double)interval_;

        std::string anomaly;
        if (rate > 10000)
            anomaly = "CRITICAL";
        else if (rate > 5000)
            anomaly = "HIGH";
        else if (rate > 1000)
            anomaly = "WARNING";

        if (delta > 0) {
            SoftirqDelta d;
            d.name = name;
            d.total_prev = prev;
            d.total_curr = sum;
            d.delta = delta;
            d.rate = rate;
            d.anomaly = anomaly;
            result.push_back(d);
        }

        // update state
        prev_softirq_[name] = sum;
    }
    return result;
}

std::vector<HardirqDelta> IRQCollector::collectHardirqDelta() {
    std::vector<HardirqDelta> result;

    std::ifstream fin("/proc/interrupts");
    std::string line;
    bool skip_header = true;

    while (std::getline(fin, line)) {
        if (skip_header) {
            skip_header = false;
            continue;
        }

        std::stringstream ss(line);
        std::string irq_field;
        ss >> irq_field;

        if (irq_field.back() != ':') continue;
        irq_field.pop_back();

        if (!std::all_of(irq_field.begin(), irq_field.end(), ::isdigit)) continue;

        uint64_t irq_num = std::stoull(irq_field);

        // parse cpu counts
        uint64_t sum = 0;
        std::string tok;
        while (ss >> tok) {
            if (std::all_of(tok.begin(), tok.end(), ::isdigit)) {
                sum += std::stoull(tok);
            } else
                break;
        }
        ss >> tok >> tok;
        std::string irq_name = tok;

        uint64_t prev = prev_hardirq_.count(irq_num) ? prev_hardirq_[irq_num] : 0;
        int64_t delta = (int64_t)sum - (int64_t)prev;
        double rate = delta / (double)interval_;

        std::string anomaly;
        if (rate > 50000)
            anomaly = "CRITICAL";
        else if (rate > 10000)
            anomaly = "HIGH";
        else if (rate > 1000)
            anomaly = "WARNING";

        if (delta > 0) {
            HardirqDelta d;
            d.irq_num = irq_num;
            d.irq_name = irq_name;
            d.total_prev = prev;
            d.total_curr = sum;
            d.delta = delta;
            d.rate = rate;
            d.anomaly = anomaly;
            result.push_back(d);
        }

        prev_hardirq_[irq_num] = sum;
    }

    // sort: highest delta rate first (top behavior from shell)
    std::sort(result.begin(), result.end(),
              [](const HardirqDelta& a, const HardirqDelta& b) { return a.delta > b.delta; });

    return result;
}
}  // namespace system_monitor
