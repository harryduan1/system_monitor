#include "ProcessInfoCollector.hpp"

#include <dirent.h>
#include <sys/types.h>

#include <map>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_PROCESS_INFO
static CollectorRegistrar<ProcessInfoCollector> reg;
#endif

int ProcessInfoCollector::interval_ms() const { return 1000; }

const char* ProcessInfoCollector::name() const { return "processInfo"; }

void ProcessInfoCollector::collect() {
    process_infos_.clear();

    DIR* dir = opendir("/proc");
    if (!dir) return;

    struct dirent* entry;

    while ((entry = readdir(dir)) != nullptr) {
        if (!isdigit(entry->d_name[0])) continue;

        int pid = atoi(entry->d_name);
        std::string name;
        uint64_t cpu_time = 0;

        if (!readProcessStat(pid, name, cpu_time)) continue;

        ProcessInfo info;
        info.pid = pid;
        info.name = name;
        // info.cpu_usage = usage;

        process_infos_.push_back(info);
        // last_proc_cpu_[pid] = cpu_time;
    }

    closedir(dir);

    for (auto& info : process_infos_) {
        HLOGI(name(), "ProcessInfo pid: {ProcessInfo.pid: %u}, name: {ProcessInfo.name: %s}", info.pid, info.name.c_str());
        std::cout << info << std::endl;
    }
}

bool ProcessInfoCollector::readProcessStat(int pid, std::string& name, uint64_t& proc_cpu_time)
{
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    std::ifstream fin(path);
    if (!fin.is_open())
        return false;

    std::string line;
    std::getline(fin, line);

    std::stringstream ss(line);

    int tmp_pid;
    std::string comm;

    ss >> tmp_pid >> comm;

    // 提取进程名
    if (comm.front() == '(' && comm.back() == ')')
        name = comm.substr(1, comm.size() - 2);
    else
        name = comm;

    // 跳字段，直到 utime/stime
    long utime = 0, stime = 0;
    for (int i = 0; i < 11; i++)
        ss >> line;

    ss >> utime >> stime;

    proc_cpu_time = utime + stime;
    return true;
}

}  // namespace system_monitor
