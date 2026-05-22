#include "collectors/SignalMonitorCollector.h"

#include "HLog.hpp"
#include "framework/Register.h"

#if ENABLE_COLLECT_SIGNAL_MONITOR_INFO
#include <bpf/libbpf.h>
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include <atomic>
#include <memory>
#include <thread>

#include "libets.hpp"
#include "signal_monitor.h"
#include "signal_monitor.skel.h"
#endif

namespace system_monitor {

#if ENABLE_COLLECT_SIGNAL_MONITOR_INFO
REGISTER_COLLECTOR(SignalMonitorCollector);
#endif

#if ENABLE_COLLECT_SIGNAL_MONITOR_INFO
// 用于将信号号转换为字符串的辅助函数
static const char* sig_to_str(int sig) {
    switch (sig) {
        case 11: return "SIGSEGV";
        case 4:  return "SIGILL";
        case 8:  return "SIGFPE";
        case 7:  return "SIGBUS";
        case 6:  return "SIGABRT";
        case 31: return "SIGSYS";
        case 5:  return "SIGTRAP";
        case 24: return "SIGXCPU";
        case 25: return "SIGXFSZ";
        case 16: return "SIGSTKFLT";
        default: return "UNKNOWN";
    }
}

struct SignalMonitorCollector::Impl {
    signal_monitor_bpf* skel = nullptr;
    struct perf_buffer* pb   = nullptr;
    std::thread         poll_thread;
    std::atomic<bool>   running{false};

    static void handle_event(void* ctx, int cpu, void* data, __u32 size) {
        Impl* impl = static_cast<Impl*>(ctx);
        (void)impl;
        const struct signal_event* e = static_cast<const struct signal_event*>(data);
        if (size < sizeof(*e)) {
            HLOGW("SignalMonitor", "Received partial event: size=%u", size);
            return;
        }

        HLOGI("SignalMonitor", "Ready to report CRASH! sig=%d(%s) pid=%d tid=%d comm=%s (CPU=%d)",
              e->sig, sig_to_str(e->sig), e->pid, e->tid, e->comm, cpu);

        // 提交到事件追踪系统
        auto& ets = zz::ets::ETS::Instance();
        auto  event = ets.NewEvent();
        event.SetEventType("process_crash")
            .SetModuleId("system_monitor")
            .SetPriority(zz::ets::Priority::PRIORITY_HIGH)
            .SetCategory(zz::ets::EventCategory::CATEGORY_SYSTEM)
            .AddInt("signal", e->sig)
            .AddString("signal_name", sig_to_str(e->sig))
            .AddInt("pid", e->pid)
            .AddInt("tid", e->tid)
            .AddString("comm", e->comm);
        event.Track();
        HLOGI("SignalMonitor", "Event tracked successfully");
    }

    static void handle_lost_events(void* ctx, int cpu, __u64 lost_cnt) {
        (void)ctx;
        HLOGW("SignalMonitor", "Lost %llu events on CPU #%d", lost_cnt, cpu);
    }

    void poll_loop() {
        while (running) {
            int ret = perf_buffer__poll(pb, 1000 /* timeout, ms */);
            if (ret < 0 && ret != -EINTR) {
                HLOGE("SignalMonitor", "perf_buffer__poll failed: %d", ret);
                break;
            }
        }
    }

    bool init() {
        skel = signal_monitor_bpf__open();
        if (!skel) {
            HLOGE("SignalMonitor", "Failed to open BPF skeleton");
            return false;
        }
        int err = signal_monitor_bpf__load(skel);
        if (err != 0) {
            HLOGE("SignalMonitor", "Failed to load BPF skeleton: %d", err);
            signal_monitor_bpf__destroy(skel);
            skel = nullptr;
            return false;
        }
        pb = perf_buffer__new(bpf_map__fd(skel->maps.pb), 16 /* page count */,
                              handle_event, handle_lost_events, this, nullptr /* opts */);
        if (!pb) {
            HLOGE("SignalMonitor", "Failed to create perf buffer");
            signal_monitor_bpf__destroy(skel);
            skel = nullptr;
            return false;
        }
        // 附加 tracepoint
        err = signal_monitor_bpf__attach(skel);
        if (err != 0) {
            HLOGE("SignalMonitor", "Failed to attach BPF programs: %d", err);
            perf_buffer__free(pb);
            pb = nullptr;
            signal_monitor_bpf__destroy(skel);
            skel = nullptr;
            return false;
        }
        running = true;
        // 启动轮询线程
        poll_thread = std::thread(&Impl::poll_loop, this);
        HLOGI("SignalMonitor", "Initialized successfully");
        return true;
    }

    void shutdown() {
        running = false;
        if (poll_thread.joinable()) poll_thread.join();
        if (pb) {
            perf_buffer__free(pb);
            pb = nullptr;
        }
        if (skel) {
            signal_monitor_bpf__destroy(skel);
            skel = nullptr;
        }
    }
};
#endif

SignalMonitorCollector::SignalMonitorCollector() {
#if ENABLE_COLLECT_SIGNAL_MONITOR_INFO
    HLOGI("SignalMonitor", "Constructor called");
    impl_ = new Impl();
    if (!impl_->init()) {
        HLOGE("SignalMonitor", "Initialization failed, disabling");
        delete impl_;
        impl_ = nullptr;
    } else {
        HLOGI("SignalMonitor", "Initialization successful");
    }
#endif
}

SignalMonitorCollector::~SignalMonitorCollector() {
#if ENABLE_COLLECT_SIGNAL_MONITOR_INFO
    if (impl_) {
        impl_->shutdown();
        delete impl_;
        impl_ = nullptr;
    }
#endif
}

}  // namespace system_monitor
