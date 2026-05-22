#include "collectors/IRQCollector.h"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#include "HLog.hpp"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_IRQ_INFO
REGISTER_COLLECTOR(IRQCollector);
#endif

IRQCollector::IRQCollector() {
    last_time_ = std::chrono::steady_clock::now();
}

// 把整个 /proc/<file> 一次性读进 buf；返回实际字节数（含末尾 \0）。失败返回 0。
// buf 末尾会被置 '\0'。
static size_t slurp_proc(const char* path, char* buf, size_t buf_size) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;

    size_t total = 0;
    while (total < buf_size - 1) {
        ssize_t n = read(fd, buf + total, buf_size - 1 - total);
        if (n <= 0) break;
        total += (size_t)n;
    }
    close(fd);
    if (total == 0) return 0;
    buf[total] = '\0';
    return total;
}

// 返回下一行起始指针；line 的尾部 '\n' 会被替换为 '\0'。文件末尾返回 nullptr。
static char* next_line(char*& cursor) {
    if (!cursor || !*cursor) return nullptr;
    char* line = cursor;
    char* nl   = strchr(cursor, '\n');
    if (nl) {
        *nl    = '\0';
        cursor = nl + 1;
    } else {
        cursor = cursor + strlen(cursor);
    }
    return line;
}

// 跳过空格，返回下一个非空格位置
static inline char* skip_spaces(char* p) {
    while (*p == ' ' || *p == '\t') ++p;
    return p;
}

// 跳过非空格，返回第一个空格或行尾
static inline char* skip_word(char* p) {
    while (*p && *p != ' ' && *p != '\t') ++p;
    return p;
}

bool IRQCollector::collect(Sample& out) {
    auto now = std::chrono::steady_clock::now();
    interval_ = std::chrono::duration_cast<std::chrono::seconds>(now - last_time_).count();
    if (interval_ == 0) interval_ = 1;

    cur_.softirqs.clear();
    cur_.hardirqs.clear();
    collectSoftirqDelta(cur_.softirqs);
    collectHardirqDelta(cur_.hardirqs);

    HLOGI(name(), "softirqs:");
    for (auto& d : cur_.softirqs) {
        HLOGI(name(),
              "SoftirqDelta name: {SoftirqDelta.name: %s}, delta: {SoftirqDelta.delta: %ld}, rate: {SoftirqDelta.rate: "
              "%.2f}, total: {SoftirqDelta.total: %lu}, anomaly: {SoftirqDelta.anomaly: %s}",
              d.name.c_str(), d.delta, d.rate, d.total_curr, d.anomaly.c_str());
    }
    HLOGI(name(), "hardirqs:");
    for (auto& d : cur_.hardirqs) {
        HLOGI(name(),
              "HardirqDelta irq_num: {HardirqDelta.irq_num: %lu}, irq_name: {HardirqDelta.irq_name: %s}, delta: "
              "{HardirqDelta.delta: %ld}, rate: {HardirqDelta.rate: %.2f}, total: {HardirqDelta.total: %lu},anomaly: "
              "{HardirqDelta.anomaly: %s}",
              d.irq_num, d.irq_name.c_str(), d.delta, d.rate, d.total_curr, d.anomaly.c_str());
    }

    last_time_ = now;
    out = {kIrq, 0, &cur_};
    return true;
}

void IRQCollector::collectSoftirqDelta(std::vector<SoftirqDelta>& result) {
    static char  buf[8192];
    size_t       sz = slurp_proc("/proc/softirqs", buf, sizeof(buf));
    if (sz == 0) return;

    char* cursor = buf;
    next_line(cursor);  // skip header (CPU0 CPU1 ...)

    char* line;
    char  name_storage[32];
    while ((line = next_line(cursor)) != nullptr) {
        char* p = skip_spaces(line);
        if (!*p) continue;

        char* name_start = p;
        char* name_end   = skip_word(p);
        if (name_end == name_start) continue;
        // name 以 ':' 结尾，去掉
        size_t name_len = name_end - name_start;
        if (name_len > 0 && name_start[name_len - 1] == ':') --name_len;
        if (name_len == 0 || name_len >= sizeof(name_storage)) continue;
        memcpy(name_storage, name_start, name_len);
        name_storage[name_len] = '\0';

        // 累加每核计数
        uint64_t sum = 0;
        char*    q   = name_end;
        while (*q) {
            q = skip_spaces(q);
            if (!*q) break;
            char*    e;
            uint64_t v = strtoull(q, &e, 10);
            if (e == q) break;
            sum += v;
            q = e;
        }

        auto prev_it = prev_softirq_.find(std::string(name_storage, name_len));
        if (prev_it == prev_softirq_.end()) {
            prev_softirq_[std::string(name_storage, name_len)] = sum;
            continue;
        }
        uint64_t prev  = prev_it->second;
        int64_t  delta = (int64_t)sum - (int64_t)prev;
        double   rate  = delta / (double)interval_;

        const char* anomaly = "";
        if (rate > 10000)       anomaly = "CRITICAL";
        else if (rate > 5000)   anomaly = "HIGH";
        else if (rate > 1000)   anomaly = "WARNING";

        if (delta > 0) {
            SoftirqDelta d;
            d.name.assign(name_storage, name_len);
            d.total_prev = prev;
            d.total_curr = sum;
            d.delta      = delta;
            d.rate       = rate;
            d.anomaly    = anomaly;
            result.push_back(std::move(d));
        }
        prev_softirq_[std::string(name_storage, name_len)] = sum;
    }
}

void IRQCollector::collectHardirqDelta(std::vector<HardirqDelta>& result) {
    static char  buf[65536];   // /proc/interrupts 可能比较大
    size_t       sz = slurp_proc("/proc/interrupts", buf, sizeof(buf));
    if (sz == 0) return;

    char* cursor = buf;
    next_line(cursor);  // skip header

    char* line;
    while ((line = next_line(cursor)) != nullptr) {
        char* p = skip_spaces(line);
        if (!*p) continue;

        // irq_num: 解析数字 + 后面必须是 ':'
        char*    e;
        uint64_t irq_num = strtoull(p, &e, 10);
        if (e == p || *e != ':') continue;
        p = e + 1;

        // 累加每核计数（直到遇到非数字 token，即字符设备名）
        uint64_t sum = 0;
        while (*p) {
            p = skip_spaces(p);
            if (!*p) break;
            if (!isdigit((unsigned char)*p)) break;
            char*    e2;
            uint64_t v = strtoull(p, &e2, 10);
            if (e2 == p) break;
            sum += v;
            p = e2;
        }

        // 跳过 controller name (e.g. "GICv3")
        p = skip_spaces(p);
        char* ctrl_end = skip_word(p);
        p = skip_spaces(ctrl_end);
        // edge/level 等
        char* lvl_end  = skip_word(p);
        p = skip_spaces(lvl_end);
        // 剩下的就是 irq_name；行尾已是 \0
        const char* irq_name_start = p;
        size_t      irq_name_len   = strlen(p);

        auto prev_it = prev_hardirq_.find(irq_num);
        if (prev_it == prev_hardirq_.end()) {
            prev_hardirq_[irq_num] = sum;
            continue;
        }
        uint64_t prev  = prev_it->second;
        int64_t  delta = (int64_t)sum - (int64_t)prev;
        double   rate  = delta / (double)interval_;

        const char* anomaly = "";
        if (rate > 50000)       anomaly = "CRITICAL";
        else if (rate > 10000)  anomaly = "HIGH";
        else if (rate > 1000)   anomaly = "WARNING";

        if (delta > 0) {
            HardirqDelta d;
            d.irq_num    = irq_num;
            d.irq_name.assign(irq_name_start, irq_name_len);
            d.total_prev = prev;
            d.total_curr = sum;
            d.delta      = delta;
            d.rate       = rate;
            d.anomaly    = anomaly;
            result.push_back(std::move(d));
        }
        prev_hardirq_[irq_num] = sum;
    }

    // sort: highest delta rate first (top behavior from shell)
    std::sort(result.begin(), result.end(),
              [](const HardirqDelta& a, const HardirqDelta& b) { return a.delta > b.delta; });
}

}  // namespace system_monitor
