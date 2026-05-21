#pragma once

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

// 信号监控走 BPF perf-buffer，事件驱动，不依赖 Engine 周期采样。
// 这里只保留生命周期管理；事件来时直接由内部线程 HLOG + ETS 上报。
class SignalMonitorCollector : public ICollector {
public:
    SignalMonitorCollector();
    ~SignalMonitorCollector() override;

    const char* name() const override        { return "SignalMonitorCollector"; }
    uint32_t    interval_ms() const override { return 0x7FFFFFFF; }
    SampleType  type() const override        { return kSignalMonitor; }
    bool        collect(Sample& out) override { (void)out; return false; }  // 永不通过 Engine 派发

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace system_monitor
