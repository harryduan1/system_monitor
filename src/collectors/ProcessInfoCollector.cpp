#include "ProcessInfoCollector.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_PROCESS_INFO
REGISTER_COLLECTOR(ProcessInfoCollector);
#endif

ProcessInfoCollector::ProcessInfoCollector() {
    pageSize_ = sysconf(_SC_PAGESIZE);
    clkTck_ = sysconf(_SC_CLK_TCK);
    cachedCpuCores_ = sysconf(_SC_NPROCESSORS_ONLN);
    cachedMemTotalKB_ = getTotalMemoryKB();
}

uint64_t ProcessInfoCollector::readTotalCpuTime() {
    // 使用更高效的直接读取方式
    int fd = open("/proc/stat", O_RDONLY);
    if (fd < 0) return 0;
    
    char buf[256];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    
    if (n <= 0) return 0;
    buf[n] = '\0';
    
    // 跳过 "cpu " 前缀
    const char* s = buf;
    while (*s && *s != ' ') ++s;
    if (!*s) return 0;
    ++s;  // 跳过空格
    
    uint64_t user, nice, system, idle, iowait, irq, softirq, steal;
    if (sscanf(s, "%lu %lu %lu %lu %lu %lu %lu %lu", 
               &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) < 8) {
        return 0;
    }
    return user + nice + system + idle + iowait + irq + softirq + steal;
}

// bool ProcessInfoCollector::readProcessStatus(int pid, ProcessInfo& info) {
//     std::stringstream path;
//     path << "/proc/" << pid << "/status";
//     std::ifstream file(path.str());
//     if (!file) return false;

//     std::string key;
//     while (file >> key) {
//         if (key == "RssShmem:") {  // Shared Memory
//             file >> info.shared;   // KB
//             info.shared *= 1024;
//         }
//         if (key == "Cpus_allowed_list:") {
//             std::string dummy;
//             file >> dummy;
//         }
//     }
//     return true;
// }

uint32_t ProcessInfoCollector::getTotalMemoryKB() {
    // 使用更高效的直接读取方式
    int fd = open("/proc/meminfo", O_RDONLY);
    if (fd < 0) return 0;
    
    char buf[256];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    
    if (n <= 0) return 0;
    buf[n] = '\0';
    
    // 直接查找 "MemTotal:"
    const char* memTotalStr = strstr(buf, "MemTotal:");
    if (!memTotalStr) return 0;
    
    uint32_t memTotal = 0;
    sscanf(memTotalStr, "MemTotal: %u", &memTotal);
    return memTotal;
}

// 内联函数，提前检查内核进程，避免不必要的文件读取和解析
static inline bool IsKernelProcess(int pid) {
    char exePath[32];
    snprintf(exePath, sizeof(exePath), "/proc/%d/exe", pid);
    return access(exePath, F_OK) != 0;
}

bool ProcessInfoCollector::readProcessStatFast(int pid, ProcessInfo& info, CpuTasksInfo& cpuTasksInfo) {
    char path[32];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    int fd = open(path, O_RDONLY);
    if (fd < 0) return false;

    char buf[512];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);

    if (n <= 0) {
        return false;
    }

    buf[n] = '\0';

    // ---------------------------
    // 1. 找 comm = "(" 到 ")" 之间
    // ---------------------------
    char* lparen = strchr(buf, '(');
    char* rparen = strrchr(buf, ')');
    if (!lparen || !rparen) {
        return false;
    }

    // 进程名
    *rparen = '\0';
    info.name.assign(lparen + 1);  // faster than string = ...

    // 状态字符（字段3）
    char state = rparen[2];
    info.state = state;

    // 使用单次 stat 获取的 state
    switch (info.state) {
        case 'R':
            cpuTasksInfo.running++;
            break;
        case 'S':
        case 'D':
            cpuTasksInfo.sleeping++;
            break;
        case 'T':
            cpuTasksInfo.stopped++;
            break;
        case 'Z':
            cpuTasksInfo.zombie++;
            break;
    }

    if (IsKernelProcess(pid)) {
        return false;  // 内核进程，过滤掉
    }

    // ---------------------------
    // 2. 从 rparen 后开始解析字段 4 以后
    // ---------------------------
    const char* s = rparen + 4;

    long ppid, pgrp, session, tty_nr, tpgid, flags;      // 4-9
    unsigned long minflt, cminflt, majflt, cmajflt;      // 10-13
    unsigned long utime, stime, cutime, cstime;          // 14-17
    long priority, niceval;                              // 18-19
    unsigned long num_threads, itrealvalue, starttime;   // 20-22
    unsigned long vsize, rss, rsslim;                    // 23-25
    unsigned long startcode, endcode, startstack;        // 26-28
    unsigned long kstkesp, kstkeip;                      // 29-30
    unsigned long signal, blocked, sigignore, sigcatch;  // 31-34
    unsigned long wchan, nswap, cnswap;                  // 35-37
    long exit_signal, processor;                         // 38-39

    int ret = sscanf(s,
                     "%ld %ld %ld %ld %ld %ld "                  // 4-9
                     "%lu %lu %lu %lu "                          // 10-13
                     "%lu %lu %lu %lu "                          // 14-17
                     "%ld %ld %lu %lu %lu "                      // 18-22
                     "%lu %lu %lu %lu %lu %lu %lu %lu %lu %lu "  // 23-32
                     "%lu %lu %lu "                              // 33-35
                     "%lu %lu %ld %ld",                          // 36-39
                     &ppid, &pgrp, &session, &tty_nr, &tpgid, &flags, &minflt, &cminflt, &majflt, &cmajflt, &utime,
                     &stime, &cutime, &cstime, &priority, &niceval, &num_threads, &itrealvalue, &starttime, &vsize,
                     &rss, &rsslim, &startcode, &endcode, &startstack, &kstkesp, &kstkeip, &signal, &blocked,
                     &sigignore, &sigcatch, &wchan, &nswap, &cnswap, &exit_signal, &processor);

    if (ret < 36) {  // 需要解析到 36 个字段
        return false;
    }

    info.lastCpu = processor;  // <-- lastcpu 获取成功

    // ---------------------------
    // 4. 填充结构体
    // ---------------------------
    info.pid = pid;
    info.priority = priority;
    info.vsize = vsize;
    info.rss = (uint64_t)rss * pageSize_;

    // raw cpu time
    info.rawCpu = utime + stime;

    return true;
}

void ProcessInfoCollector::collect() {
    uint64_t curTotalCpuTimes = readTotalCpuTime();
    uint64_t totalCpuDelta = curTotalCpuTimes - lastTotalCpuTime_;


    CpuTasksInfo cpuTasksInfo;

    DIR* dir = opendir("/proc");
    if (!dir) return;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (!isdigit(ent->d_name[0])) continue;

        cpuTasksInfo.total_tasks++;

        int pid = atoi(ent->d_name);
        ProcessInfo info{};

        if (!readProcessStatFast(pid, info, cpuTasksInfo)) continue;

        // CPU 计算
        uint64_t old = lastProcessCpuTime_[pid];
        lastProcessCpuTime_[pid] = info.rawCpu;

        if (old > 0 && totalCpuDelta > 0) {
            uint64_t delta = info.rawCpu - old;
            info.cpuUsage = (double)delta / totalCpuDelta * cachedCpuCores_ * 100.0;
        } else {
            info.cpuUsage = 0.0;
        }

        info.memUsage = (double)info.rss / ((uint64_t)cachedMemTotalKB_ * 1024) * 100.0;

        HLOGI(name(),
              "ProcessInfo pid: {ProcessInfo.pid: %lu}, name: {ProcessInfo.name: %s}, cpuUsage: {ProcessInfo.cpuUsage: "
              "%.2f}, priority: {ProcessInfo.priority: %ld}, vsize: {ProcessInfo.vsize: "
              "%lu}, rss: {ProcessInfo.rss: %lu}, memUsage: {ProcessInfo.memUsage: "
              "%.2f}, lastCpu: {ProcessInfo.lastCpu: %lu}",
              info.pid, info.name.c_str(), info.cpuUsage, info.priority, info.vsize, info.rss, info.memUsage,
              info.lastCpu);
#if ENABLE_DEBUG_PRINTF
        std::cout << info << std::endl;
#endif
    }

    closedir(dir);
    lastTotalCpuTime_ = curTotalCpuTimes;

    HLOGI(name(),
          "Total: {cpuTasksInfo.total_tasks: %u}, Running: {cpuTasksInfo.running: %u}, Sleeping: "
          "{cpuTasksInfo.sleeping: %u}, Stopped: "
          "{cpuTasksInfo.stopped: %u}, Zombie: {cpuTasksInfo.zombie: %u}",
          cpuTasksInfo.total_tasks, cpuTasksInfo.running, cpuTasksInfo.sleeping, cpuTasksInfo.stopped,
          cpuTasksInfo.zombie);
#if ENABLE_DEBUG_PRINTF
    std::cout << "[" << name() << "] " << "Total: " << cpuTasksInfo.total_tasks << " Running: " << cpuTasksInfo.running
              << " Sleeping: " << cpuTasksInfo.sleeping << " Stopped: " << cpuTasksInfo.stopped
              << " Zombie: " << cpuTasksInfo.zombie << std::endl;
    std::cout << "====================================" << std::endl;
#endif
}

}  // namespace system_monitor
