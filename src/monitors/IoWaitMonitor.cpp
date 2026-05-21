#include "monitors/IoWaitMonitor.h"

#include <cmath>

#include "ConfigManager.hpp"
#include "HLog.hpp"
#include "framework/Register.h"
#include "libets.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_IOWAIT_INFO
REGISTER_MONITOR(IoWaitMonitor);
#endif

static const SystemMonitorConfig& cfg() { return ConfigManager::GetInstance()->get_config(); }

IoWaitMonitor::IoWaitMonitor()
    : thr_iowait_(cfg().iowait.iowait_high_threshold)
    , thr_io_rw_(cfg().iowait.io_rw_high_threshold)
    , thr_block_(cfg().iowait.block_processes_high_threshold)
    , thr_cache_(cfg().iowait.memory_leak_cache_threshold) {
    iowait_buffer_.reserve(kMaxBufferSize);
}

void IoWaitMonitor::on_collect(const Sample& s) {
    const auto& m = *static_cast<const IoWaitSample*>(s.payload);
    detect_iowait_high(m);
}

void IoWaitMonitor::detect_iowait_high(const IoWaitSample& m) {
    bool     is_iowait_high  = m.wa >= thr_iowait_;
    uint64_t total_io        = m.bi + m.bo;
    bool     is_io_rw_high   = total_io >= thr_io_rw_;
    bool     is_block_high   = m.b >= thr_block_;

    iowait_buffer_.push_back(m.wa);

    std::string detect_type;

    if (is_iowait_high) {
        if (is_io_rw_high) {
            if (is_block_high && m.cache <= thr_cache_) {
                detect_type   = "memory_leak";
                should_report_ = true;
                iowait_high_count_++;
                last_sample_       = m;
                last_iowait_high_type_  = detect_type;
            } else {
                detect_type = "normal_high_io";
            }
        } else {
            detect_type   = "io_latency_high";
            should_report_ = true;
            iowait_high_count_++;
            last_sample_       = m;
            last_iowait_high_type_  = detect_type;
        }
        HLOGW(name(), "iowait high type=%s ", detect_type.c_str());
    }

    if (iowait_buffer_.size() >= kMaxBufferSize) {
        if (should_report_) {
            std::string iowait_values;
            for (size_t i = 0; i < iowait_buffer_.size(); ++i) {
                if (i > 0) iowait_values += ",";
                iowait_values += std::to_string(static_cast<int>(std::round(iowait_buffer_[i])));
            }
            report_iowait_high(last_sample_, iowait_values, iowait_high_count_);
        }
        iowait_buffer_.clear();
        should_report_     = false;
        iowait_high_count_ = 0;
    }
}

void IoWaitMonitor::report_iowait_high(const IoWaitSample& m, const std::string& iowait_values, int high_count) {
    HLOGI(name(), "Ready to report iowait_high: type=%s wa=%.2f iowait_values=%s high_count=%d",
          last_iowait_high_type_.c_str(), m.wa, iowait_values.c_str(), high_count);
    auto event_builder = zz::ets::ETS::Instance().NewEvent();
    event_builder.SetEventType("iowait_high")
        .SetCategory(zz::ets::EventCategory::CATEGORY_SYSTEM)
        .SetModuleId("system_monitor")
        .SetPriority(zz::ets::Priority::PRIORITY_HIGH)
        .AddString("last_iowait_high_type", last_iowait_high_type_.c_str())
        .AddInt("iowait_percent", static_cast<int>(std::round(m.wa)))
        .AddInt("procs_blocked", static_cast<int>(m.b))
        .AddInt("bi", static_cast<int>(m.bi))
        .AddInt("bo", static_cast<int>(m.bo))
        .AddInt("si", static_cast<int>(m.si))
        .AddInt("so", static_cast<int>(m.so))
        .AddInt("free", static_cast<int>(m.free))
        .AddInt("buff", static_cast<int>(m.buff))
        .AddInt("cache_kb", static_cast<int>(m.cache))
        .AddInt("dma_buf_kb", static_cast<int>(m.dma_buf))
        .AddInt("iowait_high_count", high_count)
        .AddString("iowait_values", iowait_values.c_str())
        .Track();
}

}  // namespace system_monitor
