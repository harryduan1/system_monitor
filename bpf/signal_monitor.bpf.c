
#include "vmlinux.h"
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_tracing.h>
#include <bpf/bpf_core_read.h>
#include "signal_monitor.h"

char LICENSE[] SEC("license") = "GPL";

struct {
    __uint(type, BPF_MAP_TYPE_PERF_EVENT_ARRAY);
    __uint(key_size, sizeof(u32));
    __uint(value_size, sizeof(u32));
    __uint(max_entries, 128);
} pb SEC(".maps");

// 直接定义信号常量值（避免依赖未定义的宏）
#define SIGSEGV 11   // 段错误（无效内存引用）
#define SIGILL  4    // 非法指令
#define SIGFPE  8    // 浮点异常（包括除数为 0）
#define SIGBUS  7    // 总线错误
#define SIGABRT 6    // abort() 调用
#define SIGSYS  31   // 坏系统调用
#define SIGTRAP 5    // 跟踪陷阱/断点
#define SIGXCPU 24   // 超过 CPU 时限
#define SIGXFSZ 25   // 文件大小超限
#define SIGSTKFLT 16 // 协处理器栈错误

static bool is_fatal_signal(int sig)
{
    switch (sig) {
        case SIGSEGV:
        case SIGILL:
        case SIGFPE:
        case SIGBUS:
        case SIGABRT:
        case SIGSYS:
        case SIGTRAP:
        case SIGXCPU:
        case SIGXFSZ:
        case SIGSTKFLT:
            return true;
        default:
            return false;
    }
}

SEC("tracepoint/signal/signal_generate")
int tracepoint__signal_generate(struct trace_event_raw_signal_generate *ctx)
{
    int sig = ctx->sig;
    u64 pid_tgid = bpf_get_current_pid_tgid();
    int pid = (int)(pid_tgid >> 32);
    int tid = (int)(pid_tgid & 0xffffffffUL);

    if (!is_fatal_signal(sig)) {
        return 0;
    }

    struct signal_event e = {
        .sig = sig,
        .pid = pid,
        .tid = tid,
    };
    bpf_get_current_comm(&e.comm, sizeof(e.comm));

    bpf_perf_event_output(ctx, &pb, BPF_F_CURRENT_CPU, &e, sizeof(e));
    return 0;
}
