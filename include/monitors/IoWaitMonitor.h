#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "framework/IMonitor.h"
#include "samples/Samples.h"

namespace system_monitor {

// 装：常规 vmstat 风格 HLOG + 10 秒滑窗 + 阈值判定 + ETS 上报
class IoWaitMonitor : public IMonitor {
public:
    IoWaitMonitor();

    const char*             name() const override      { return "IOWaitCollector"; }
    std::vector<SampleType> subscribe() const override { return {kIoWait}; }
    void                    on_collect(const Sample& s) override;

private:
    void detect_iowait_high(const IoWaitSample& m);
    void report_iowait_high(const IoWaitSample& m, const std::string& iowait_values, int high_count);

    const double   thr_iowait_;
    const uint64_t thr_io_rw_;
    const uint64_t thr_block_;
    const uint64_t thr_cache_;

    static constexpr int kMaxBufferSize = 10;
    std::vector<double>  iowait_buffer_;
    bool                 should_report_     = false;
    IoWaitSample         last_sample_;
    int                  iowait_high_count_ = 0;
    std::string          last_iowait_high_type_;
};

}  // namespace system_monitor
