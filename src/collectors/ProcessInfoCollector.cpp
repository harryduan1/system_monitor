#include "collectors/ProcessInfoCollector.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_set>
#include <vector>

#include "ConfigManager.hpp"
#include "HLog.hpp"
#include "framework/Register.h"


// 1: 采集内核线程, 0: 不采集内核线程
#define COLLECT_KERNEL_THREADS 1
namespace system_monitor {

static const int TOP_N_PROCESS = 20;

#if ENABLE_COLLECT_PROCESS_INFO
REGISTER_COLLECTOR(ProcessInfoCollector);
#endif

ProcessInfoCollector::~ProcessInfoCollector() {
    for (auto& [pid, fd] : statFdCache_) close(fd);
    for (auto& [pid, fd] : ioFdCache_) close(fd);
}

ProcessInfoCollector::ProcessInfoCollector() {
    pageSize_         = sysconf(_SC_PAGESIZE);
    cachedCpuCores_   = sysconf(_SC_NPROCESSORS_ONLN);
    cachedMemTotalKB_ = getTotalMemoryKB();
    lastProcessCpuTime_.reserve(512);
    cur_.items.reserve(512);
}

bool ProcessInfoCollector::readTotalCpuStat(CpuStat& stat) {
    int fd = open("/proc/stat", O_RDONLY);
    if (fd < 0) return false;

    char    buf[256];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);

    if (n <= 0) return false;
    buf[n] = '\0';

    const char* s = buf;
    while (*s && *s != ' ') ++s;
    if (!*s) return false;
    ++s;

    if (sscanf(s, "%lu %lu %lu %lu %lu %lu %lu %lu",
               &stat.user, &stat.nice, &stat.system, &stat.idle,
               &stat.iowait, &stat.irq, &stat.softirq, &stat.steal) < 8) {
        return false;
    }
    return true;
}

uint32_t ProcessInfoCollector::getTotalMemoryKB() {
    int fd = open("/proc/meminfo", O_RDONLY);
    if (fd < 0) return 0;

    char    buf[256];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);

    if (n <= 0) return 0;
    buf[n] = '\0';

    const char* memTotalStr = strstr(buf, "MemTotal:");
    if (!memTotalStr) return 0;

    uint32_t memTotal = 0;
    sscanf(memTotalStr, "MemTotal: %u", &memTotal);
    HLOGI(name(), "MemTotal: %u", memTotal);
    return memTotal;
}

static size_t read_proc_name(int pid, char* out, size_t out_size) {
    char path[32];
    snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;

    char    buf[256];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return 0;

    size_t cmd_len = 0;
    while (cmd_len < (size_t)n && buf[cmd_len] != '\0') ++cmd_len;
    if (cmd_len == 0) return 0;

    const char* base = buf;
    for (size_t i = 0; i < cmd_len; ++i) {
        if (buf[i] == '/') base = buf + i + 1;
    }
    size_t base_len = cmd_len - (base - buf);
    if (base_len == 0 || base_len >= out_size) return 0;

    memcpy(out, base, base_len);
    return base_len;
}

// 读取 /proc/<pid>/comm 作为内核线程名（cmdline 为空时使用）
static size_t read_proc_comm(int pid, char* out, size_t out_size) {
    char path[32];
    snprintf(path, sizeof(path), "/proc/%d/comm", pid);
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;

    char    buf[64];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return 0;

    // comm 末尾有换行符
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) --n;
    if (n <= 0 || (size_t)n >= out_size) return 0;

    memcpy(out, buf, n);
    return (size_t)n;
}

// 解析 /proc/<pid>/stat 字段 14(utime) 15(stime) 18(priority) 19(nice) 23(vsize) 24(rss) 39(processor)
static inline bool parseStatFields(const char* s_in,
                                   unsigned long& utime, unsigned long& stime,
                                   unsigned long& vsize, unsigned long& rss,
                                   long& priority, long& nice_val, long& processor) {
    const char* s = s_in;
    // skip 字段 4-13（10 个）
    for (int i = 0; i < 10; ++i) {
        while (*s == ' ') ++s;
        while (*s && *s != ' ') ++s;
    }
    char* endptr;
    // 字段 14: utime
    while (*s == ' ') ++s;
    utime = strtoul(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    s = endptr;
    // 字段 15: stime
    while (*s == ' ') ++s;
    stime = strtoul(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    s = endptr;
    // skip 16-17 (cutime, cstime)
    for (int i = 0; i < 2; ++i) {
        while (*s == ' ') ++s;
        while (*s && *s != ' ') ++s;
    }
    // 字段 18: priority
    while (*s == ' ') ++s;
    priority = strtol(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    s = endptr;
    // 字段 19: nice
    while (*s == ' ') ++s;
    nice_val = strtol(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    s = endptr;
    // skip 20-22 (num_threads, itrealvalue, starttime)
    for (int i = 0; i < 3; ++i) {
        while (*s == ' ') ++s;
        while (*s && *s != ' ') ++s;
    }
    // 字段 23: vsize
    while (*s == ' ') ++s;
    vsize = strtoul(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    s = endptr;
    // 字段 24: rss
    while (*s == ' ') ++s;
    rss = strtoul(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    s = endptr;
    // skip 25-38（14 个）
    for (int i = 0; i < 14; ++i) {
        while (*s == ' ') ++s;
        while (*s && *s != ' ') ++s;
    }
    // 字段 39: processor
    while (*s == ' ') ++s;
    processor = strtol(const_cast<char*>(s), &endptr, 10);
    if (endptr == const_cast<char*>(s)) return false;
    return true;
}

bool ProcessInfoCollector::readProcessStatFast(int pid, ProcessInfo& info) {
    int fd;
    auto it = statFdCache_.find(pid);
    if (it != statFdCache_.end()) {
        fd = it->second;
        if (lseek(fd, 0, SEEK_SET) < 0) {
            close(fd);
            statFdCache_.erase(it);
            fd = -1;
        }
    } else {
        fd = -1;
    }
    if (fd < 0) {
        char path[32];
        snprintf(path, sizeof(path), "/proc/%d/stat", pid);
        fd = open(path, O_RDONLY);
        if (fd < 0) return false;
        statFdCache_[pid] = fd;
    }

    char    buf[512];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    if (n <= 0) {
        close(fd);
        statFdCache_.erase(pid);
        return false;
    }
    buf[n] = '\0';

    char* rparen = strrchr(buf, ')');
    if (!rparen) return false;

    info.state = rparen[2];

    const char* s = rparen + 4;
    unsigned long utime, stime, vsize, rss;
    long          priority, nice_val, processor;

    if (!parseStatFields(s, utime, stime, vsize, rss, priority, nice_val, processor)) {
        return false;
    }

    info.lastCpu  = processor;
    info.pid      = pid;
    info.priority = priority;
    info.ni       = nice_val;
    info.vsize    = vsize;
    info.rss      = (uint64_t)rss * pageSize_ >> 10;
    info.rawCpu   = utime + stime;
    return true;
}

bool ProcessInfoCollector::readProcessIoFast(int pid, uint64_t& writeBytes, uint64_t& wChar) {
    int fd;
    auto it = ioFdCache_.find(pid);
    if (it != ioFdCache_.end()) {
        fd = it->second;
        if (lseek(fd, 0, SEEK_SET) < 0) {
            close(fd);
            ioFdCache_.erase(it);
            fd = -1;
        }
    } else {
        fd = -1;
    }
    if (fd < 0) {
        char path[32];
        snprintf(path, sizeof(path), "/proc/%d/io", pid);
        fd = open(path, O_RDONLY);
        if (fd < 0) return false;
        ioFdCache_[pid] = fd;
    }

    char    buf[512];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    if (n <= 0) {
        close(fd);
        ioFdCache_.erase(pid);
        return false;
    }
    buf[n] = '\0';

    const char* writeBytesStr = strstr(buf, "write_bytes:");
    if (!writeBytesStr) return false;

    if (sscanf(writeBytesStr, "write_bytes: %lu", &writeBytes) < 1) {
        return false;
    }

    const char* wCharStr = strstr(buf, "wchar:");
    if (!wCharStr) return false;

    if (sscanf(wCharStr, "wchar: %lu", &wChar) < 1) {
        return false;
    }

    return true;
}

bool ProcessInfoCollector::collect(Sample& out) {
    CpuStat curCpuStat;
    bool cpuStatValid = readTotalCpuStat(curCpuStat);
    uint64_t totalCpuDelta = 0;
    if (cpuStatValid) {
        uint64_t curTotalCpuTimes = curCpuStat.user + curCpuStat.nice + curCpuStat.system + curCpuStat.idle +
                                     curCpuStat.iowait + curCpuStat.irq + curCpuStat.softirq + curCpuStat.steal;
        uint64_t lastTotalCpuTimes = lastCpuStat_.user + lastCpuStat_.nice + lastCpuStat_.system + lastCpuStat_.idle +
                                      lastCpuStat_.iowait + lastCpuStat_.irq + lastCpuStat_.softirq + lastCpuStat_.steal;
        totalCpuDelta = (curTotalCpuTimes >= lastTotalCpuTimes) ? (curTotalCpuTimes - lastTotalCpuTimes) : 0;
    }

    cur_.items.clear();

    DIR* dir = opendir("/proc");
    if (!dir) {
        if (cpuStatValid) {
            lastCpuStat_ = curCpuStat;
        }
        out = {kProcess, 0, &cur_};
        return true;
    }

    char name_buf[64];
    struct dirent* ent;
    int userProcs = 0, kernelThreads = 0;
    std::unordered_set<int> alivePids;
    alivePids.reserve(procNameCache_.size());
    while ((ent = readdir(dir)) != nullptr) {
        if (!isdigit(ent->d_name[0])) continue;
        int pid = atoi(ent->d_name);
        if (pid <= 0) continue;
        alivePids.insert(pid);

        ProcessInfo info{};
        bool is_kernel_thread = false;

        auto it = procNameCache_.find(pid);
        if (it != procNameCache_.end()) {
            info.name = it->second;
            is_kernel_thread = (!info.name.empty() && info.name[0] == '[');
#if !COLLECT_KERNEL_THREADS
            if (is_kernel_thread) continue;
#endif
        } else {
            size_t name_len = read_proc_name(pid, name_buf, sizeof(name_buf));
            if (name_len == 0) {
                name_len = read_proc_comm(pid, name_buf, sizeof(name_buf));
                if (name_len > 0 && name_len + 2 < sizeof(name_buf)) {
                    memmove(name_buf + 1, name_buf, name_len);
                    name_buf[0] = '[';
                    name_buf[name_len + 1] = ']';
                    name_len += 2;
                    is_kernel_thread = true;
                }
            }
            if (name_len == 0) continue;
            info.name.assign(name_buf, name_len);
            procNameCache_.emplace(pid, info.name);
#if !COLLECT_KERNEL_THREADS
            if (is_kernel_thread) continue;
#endif
        }

        if (!readProcessStatFast(pid, info)) continue;

        // 统计
        if (is_kernel_thread) {
            ++kernelThreads;
            info.writeBytes = 0;
            info.wChar = 0;
        } else {
            ++userProcs;
            uint64_t writeBytes = 0;
            uint64_t wChar = 0;
            if (readProcessIoFast(pid, writeBytes, wChar)) {
                info.writeBytes = writeBytes;
                info.wChar = wChar;
            } else {
                info.writeBytes = 0;
                info.wChar = 0;
            }
        }

        // CPU 使用率
        uint64_t old             = lastProcessCpuTime_[pid];
        lastProcessCpuTime_[pid] = info.rawCpu;
        if (old > 0 && totalCpuDelta > 0 && info.rawCpu >= old) {
            uint64_t delta = info.rawCpu - old;
            info.cpuUsage  = (double)delta / totalCpuDelta * cachedCpuCores_ * 100.0;
        }

        // 内存使用率
        info.memUsage = (cachedMemTotalKB_ > 0)
            ? ((double)info.rss / cachedMemTotalKB_ * 100.0)
            : 0.0;

        cur_.items.push_back(std::move(info));
    }
    closedir(dir);

    HLOGI(name(), "top collected: user_procs=%d kernel_threads=%d", userProcs, kernelThreads);

    // 清理已消失进程的 CPU 时间缓存（每 60 次采集清理一次，避免每次都遍历）
    static int cleanupCounter = 0;
    static int ioTopCounter = 0;
    if (++cleanupCounter >= 60) {
        cleanupCounter = 0;
        std::unordered_map<int, uint64_t> aliveProcessCpu;
        aliveProcessCpu.reserve(alivePids.size());
        for (int pid : alivePids) {
            auto it = lastProcessCpuTime_.find(pid);
            if (it != lastProcessCpuTime_.end()) {
                aliveProcessCpu[pid] = it->second;
            }
        }
        lastProcessCpuTime_.swap(aliveProcessCpu);
        for (auto it2 = procNameCache_.begin(); it2 != procNameCache_.end(); ) {
            if (alivePids.find(it2->first) == alivePids.end()) {
                it2 = procNameCache_.erase(it2);
            } else {
                ++it2;
            }
        }

        for (auto it2 = statFdCache_.begin(); it2 != statFdCache_.end(); ) {
            if (alivePids.find(it2->first) == alivePids.end()) {
                close(it2->second);
                it2 = statFdCache_.erase(it2);
            } else {
                ++it2;
            }
        }

        for (auto it2 = ioFdCache_.begin(); it2 != ioFdCache_.end(); ) {
            if (alivePids.find(it2->first) == alivePids.end()) {
                close(it2->second);
                it2 = ioFdCache_.erase(it2);
            } else {
                ++it2;
            }
        }
    }

    // 每 5 次采集（5s）对 write_bytes 进行排序，输出前 20 名
    if (++ioTopCounter >= 5) {
        ioTopCounter = 0;
        size_t ioTopN = std::min<size_t>(TOP_N_PROCESS, cur_.items.size());
        std::vector<ProcessInfo> ioSortedItems = cur_.items;
        std::partial_sort(ioSortedItems.begin(), ioSortedItems.begin() + ioTopN, ioSortedItems.end(),
                          [](const ProcessInfo& a, const ProcessInfo& b) {
                              return a.writeBytes > b.writeBytes;
                          });
        // 输出 top IO 写入前 TOP_N_PROCESS 名日志
        HLOGI(name(), " topio %zu write processes:", ioTopN);
        HLOGI(name(), " %6s %14s %14s %s", "PID", "WRITE_BYTES(KB)", "W_CHAR(KB)", "COMMAND");
        for (size_t i = 0; i < ioTopN; ++i) {
            const auto& p = ioSortedItems[i];
            HLOGI(name(), " %6lu %14lu %14lu __%s", p.pid, p.writeBytes >> 10, p.wChar >> 10, p.name.c_str());
        }
    }

    // partial_sort 取 CPU 前 TOP_N_PROCESS 名
    size_t topN = std::min<size_t>(TOP_N_PROCESS, cur_.items.size());
    std::partial_sort(cur_.items.begin(), cur_.items.begin() + topN, cur_.items.end(),
                      [](const ProcessInfo& a, const ProcessInfo& b) {
                          return a.cpuUsage > b.cpuUsage;
                      });

    // 输出 %Cpu(s) 信息
    if (cpuStatValid && totalCpuDelta > 0) {
        double us = 100.0 * (curCpuStat.user - lastCpuStat_.user) / totalCpuDelta;
        double sy = 100.0 * (curCpuStat.system - lastCpuStat_.system) / totalCpuDelta;
        double ni = 100.0 * (curCpuStat.nice - lastCpuStat_.nice) / totalCpuDelta;
        double id = 100.0 * (curCpuStat.idle - lastCpuStat_.idle) / totalCpuDelta;
        double wa = 100.0 * (curCpuStat.iowait - lastCpuStat_.iowait) / totalCpuDelta;
        double hi = 100.0 * (curCpuStat.irq - lastCpuStat_.irq) / totalCpuDelta;
        double si = 100.0 * (curCpuStat.softirq - lastCpuStat_.softirq) / totalCpuDelta;
        double st = 100.0 * (curCpuStat.steal - lastCpuStat_.steal) / totalCpuDelta;
        HLOGI(name(), " %%Cpu(s): %4.1f us, %4.1f sy, %4.1f ni, %4.1f id, %4.1f wa, %4.1f hi, %4.1f si, %4.1f st",
              us, sy, ni, id, wa, hi, si, st);
    }

    // 输出 top 前TOP_N_PROCESS 名日志
    HLOGI(name(), " %6s %3s %3s %9s %8s %s %5s %5s %s %s",
          "PID", "PR", "NI", "VIRT", "RES", "S", "%CPU", "%MEM", "P", "COMMAND");
    for (size_t i = 0; i < topN; ++i) {
        const auto& p = cur_.items[i];
        HLOGI(name(), " %6lu %3ld %3ld %9lu %8lu %c %5.1f %5.1f %lu %s",
              p.pid, p.priority, p.ni,
              p.vsize >> 10,   // VIRT: bytes → KB
              p.rss,           // RES: KB
              p.state, p.cpuUsage, p.memUsage,
              p.lastCpu, p.name.c_str());
    }

    if (cpuStatValid) {
        lastCpuStat_ = curCpuStat;
    }

    out = {kProcess, 0, &cur_};
    return true;
}

}  // namespace system_monitor
