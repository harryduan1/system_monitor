#include "ProcessInfoCollector.hpp"

#include <dirent.h>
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

uint64_t ProcessInfoCollector::readProcessCpuTime(int pid) {
    std::stringstream path;
    path << "/proc/" << pid << "/stat";
    std::ifstream file(path.str());
    if (!file) return 0;

    std::string dummy;
    uint64_t utime, stime, cutime, cstime;

    for (int i = 1; i <= 13; i++) file >> dummy;  // skip first 13
    file >> utime >> stime >> cutime >> cstime;

    return utime + stime + cutime + cstime;
}

bool ProcessInfoCollector::readProcessStat(int pid, ProcessInfo& info) {
    std::stringstream path;
    path << "/proc/" << pid << "/stat";
    std::ifstream file(path.str());
    if (!file) return false;

    std::string line;
    std::getline(file, line);
    std::stringstream ss(line);

    std::string comm, state;
    int64_t ppid, pgrp, session, tty_nr, tpgid, flags;
    uint64_t minflt, cminflt, majflt, cmajflt;
    uint64_t utime, stime, cutime, cstime;
    int64_t priority, nice;
    uint64_t num_threads, itrealvalue, starttime;
    uint64_t vsize;
    int64_t rss;
    uint64_t rsslim;

    // parse
    ss >> info.pid >> comm >> state;
    ss >> ppid >> pgrp >> session >> tty_nr >> tpgid;
    ss >> flags >> minflt >> cminflt >> majflt >> cmajflt;
    ss >> utime >> stime >> cutime >> cstime;
    ss >> priority >> nice >> num_threads >> itrealvalue >> starttime;
    ss >> vsize >> rss >> rsslim;

    std::string dummy;
    for (int i = 0; i < 13; ++i) ss >> dummy;
    ss >> info.lastCpu;

    // 去掉括号
    info.name = comm.substr(1, comm.length() - 2);

    info.priority = static_cast<int64_t>(priority);
    info.vsize = vsize;                                 // bytes
    info.rss = static_cast<uint64_t>(rss) * pageSize_;  // convert to bytes

    return true;
}

bool ProcessInfoCollector::readProcessStatus(int pid, ProcessInfo& info) {
    std::stringstream path;
    path << "/proc/" << pid << "/status";
    std::ifstream file(path.str());
    if (!file) return false;

    std::string key;
    while (file >> key) {
        if (key == "RssShmem:") {  // Shared Memory
            file >> info.shared;   // KB
            info.shared *= 1024;
        }
        if (key == "Cpus_allowed_list:") {
            std::string dummy;
            file >> dummy;
        }
    }
    return true;
}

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

void ProcessInfoCollector::collect() {
    uint64_t curTotalCpuTimes = readTotalCpuTime();
    uint64_t totalCpuDelta = curTotalCpuTimes - lastTotalCpuTime_;

    uint32_t memTotalKB = getTotalMemoryKB();

    static int cpuCores = sysconf(_SC_NPROCESSORS_ONLN);
    if (cpuCores <= 0) cpuCores = 1;

    CpuTasksInfo cpuTasksInfo;

    DIR* dir = opendir("/proc");
    if (!dir) return;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (!isdigit(ent->d_name[0])) continue;
        
        cpuTasksInfo.total_tasks++;

        int pid = atoi(ent->d_name);
        ProcessInfo info{};
        info.pid = pid;

        // read stat
        if (!readProcessStat(pid, info)) continue;

        // read status
        readProcessStatus(pid, info);

        // CPU usage
        uint64_t curProcessCpuTime = readProcessCpuTime(pid);

        if (lastProcessCpuTime_.count(pid) == 0) {
            info.cpuUsage = 0.0;
        } else {
            uint64_t pdelta = curProcessCpuTime - lastProcessCpuTime_[pid];
            if ((pdelta <= 0) || (totalCpuDelta <= 0) || (lastTotalCpuTime_ == 0)) {
                info.cpuUsage = 0.0;
            } else {
                info.cpuUsage = (double)pdelta / (double)totalCpuDelta * cpuCores * 100.0;
            }
        }
        lastProcessCpuTime_[pid] = curProcessCpuTime;

        // memory usage
        info.memUsage = (double)info.rss / (memTotalKB * 1024.0) * 100.0;

        HLOGI(name(),
              "ProcessInfo pid: {ProcessInfo.pid: %lu}, name: {ProcessInfo.name: %s}, cpuUsage: {ProcessInfo.cpuUsage: "
              "%.2f}, priority: {ProcessInfo.priority: %ld}, vsize: {ProcessInfo.vsize: "
              "%lu}, rss: {ProcessInfo.rss: %lu}, shared: {ProcessInfo.shared: %lu}, memUsage: {ProcessInfo.memUsage: "
              "%.2f}, lastCpu: {ProcessInfo.lastCpu: %lu}",
              info.pid, info.name.c_str(), info.cpuUsage, info.priority, info.vsize, info.rss, info.shared,
              info.memUsage, info.lastCpu);
#if ENABLE_DEBUG_PRINTF
        std::cout << info << std::endl;
#endif

        get_cpu_tasks_info(pid, cpuTasksInfo);
    }
#if ENABLE_DEBUG_PRINTF
    std::cout << "=============================totalProcesses = " << cpuTasksInfo.total_tasks << std::endl;
#endif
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

    closedir(dir);
}

void ProcessInfoCollector::get_cpu_tasks_info(int pid, CpuTasksInfo& cpuTasksInfo) {
    std::stringstream path;
    path << "/proc/" << pid << "/status";
    std::ifstream f(path.str());
    if (!f.is_open()) return;

    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("State:", 0) == 0) {
            char state = 0;
            sscanf(line.c_str(), "State:\t%c", &state);

            switch (state) {
                case 'R':
                    cpuTasksInfo.running++;
                    break;
                case 'S':  // sleeping
                    cpuTasksInfo.sleeping++;
                    break;
                case 'D':  // disk sleep (top counts as sleeping)
                    cpuTasksInfo.sleeping++;
                    break;
                case 'T':  // stopped
                    cpuTasksInfo.stopped++;
                    break;
                case 'Z':  // zombie
                    cpuTasksInfo.zombie++;
                    break;
                default:
                    break;
            }

            break;
        }
    }
}

}  // namespace system_monitor
