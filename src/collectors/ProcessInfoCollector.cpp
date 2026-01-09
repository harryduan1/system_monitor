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
}

uint64_t ProcessInfoCollector::readTotalCpuTime() {
    std::ifstream file("/proc/stat");
    std::string cpu;
    uint64_t user, nice, system, idle, iowait, irq, softirq, steal;
    file >> cpu >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;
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
    std::ifstream file("/proc/meminfo");
    std::string key;
    uint32_t memTotal = 0;
    while (file >> key) {
        if (key == "MemTotal:") {
            file >> memTotal;
            return memTotal;
        }
        file.ignore(1024, '\n');
    }
    return 0;
}

bool ProcessInfoCollector::readProcessStatFast(int pid, ProcessInfo& info) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    int fd = open(path, O_RDONLY);
    if (fd < 0) return false;

    char buf[512];
    int n = read(fd, buf, sizeof(buf) - 1);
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

    // ---------------------------
    // 2. 从 rparen 后开始解析字段 4 以后
    // ---------------------------
    const char* s = rparen + 4;

    long ppid, pgrp, session, tty_nr, tpgid, flags;
    unsigned long minflt, cminflt, majflt, cmajflt;
    unsigned long utime, stime, cutime, cstime;
    long priority, niceval;
    unsigned long num_threads, itrealvalue, starttime;
    unsigned long vsize;
    long rss;

    // 解析到 rss（第 23 字段）
    int ret =
        sscanf(s,
               "%ld %ld %ld %ld %ld %ld "
               "%lu %lu %lu %lu "
               "%lu %lu %lu %lu "
               "%ld %ld %lu %lu %lu "
               "%lu %ld",
               &ppid, &pgrp, &session, &tty_nr, &tpgid, &flags, &minflt, &cminflt, &majflt, &cmajflt, &utime, &stime,
               &cutime, &cstime, &priority, &niceval, &num_threads, &itrealvalue, &starttime, &vsize, &rss);

    if (ret < 21) {
        return false;
    }

    // ---------------------------
    // 3. 继续向后解析 processor 字段（第 39 字段）
    // ---------------------------
    // rss 是字段 23，processor 是字段 39，需要跳过后面 15 个字段

    const char* p = s;

    int skip = 15;  // 跳过从字段24 到 字段38
    while (skip-- > 0 && p) {
        p = strchr(p, ' ');
        if (p) p++;
    }

    if (!p) return false;

    int processor = 0;
    sscanf(p, "%d", &processor);

    info.lastCpu = processor;  // <-- lastcpu 获取成功

    // ---------------------------
    // 4. 填充结构体
    // ---------------------------
    info.pid = pid;
    info.priority = priority;
    info.vsize = vsize;
    info.rss = (uint64_t)rss * pageSize_;

    // raw cpu time
    info.rawCpu = utime + stime + cutime + cstime;

    return true;
}

void ProcessInfoCollector::collect() {
    uint64_t curTotalCpuTimes = readTotalCpuTime();
    uint64_t totalCpuDelta = curTotalCpuTimes - lastTotalCpuTime_;

    uint32_t memTotalKB = getTotalMemoryKB();
    int cpuCores = sysconf(_SC_NPROCESSORS_ONLN);

    CpuTasksInfo cpuTasksInfo;

    DIR* dir = opendir("/proc");
    if (!dir) return;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (!isdigit(ent->d_name[0])) continue;

        cpuTasksInfo.total_tasks++;

        int pid = atoi(ent->d_name);
        ProcessInfo info{};

        if (!readProcessStatFast(pid, info)) continue;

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

        // CPU 计算
        uint64_t old = lastProcessCpuTime_[pid];
        lastProcessCpuTime_[pid] = info.rawCpu;

        if (old > 0 && totalCpuDelta > 0) {
            uint64_t delta = info.rawCpu - old;
            info.cpuUsage = (double)delta / totalCpuDelta * cpuCores * 100.0;
        } else {
            info.cpuUsage = 0.0;
        }

        info.memUsage = (double)info.rss / (memTotalKB * 1024) * 100.0;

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
