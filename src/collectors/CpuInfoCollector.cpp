#include "CpuInfoCollector.hpp"

#include <dirent.h>
#include <sys/types.h>

#include <map>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_CPU_INFO
REGISTER_COLLECTOR(CpuInfoCollector);
#endif

CpuInfoCollector::CpuInfoCollector() {
    cpuCount_ = std::thread::hardware_concurrency();  // 获取 CPU 核心数
    prevCpuTimes_.reserve(cpuCount_);
    for (uint8_t i = 0; i < cpuCount_; ++i) {
        read_cpu_times(i, prevCpuTimes_[i]);
    }
}

int CpuInfoCollector::interval_ms() const {
    return 1000;  // 1s一次（静态信息）
}

const char* CpuInfoCollector::name() const { return "cpuinfo"; }

void CpuInfoCollector::collect() {
    for (int i = 0; i < cpuCount_; ++i) {
        CpuTimes& prevCpuTime = prevCpuTimes_[i];
        CpuTimes curTimes;
        if (!read_cpu_times(i, curTimes)) {
            std::cerr << "Failed to read cpu times for cpu " << i << std::endl;
            return;
        }
        uint64_t prev_total = prevCpuTime.total();
        uint64_t cur_total = curTimes.total();
        uint64_t total_delta = cur_total - prev_total;
        if (total_delta == 0) continue;

        CpuInfo cpuInfo;
        cpuInfo.cpu_id = i;
        cpuInfo.online = read_cpu_online(i);
        cpuInfo.cur_freq = read_cpu_freq(i);
        cpuInfo.temp = read_cpu_temp(i);

        auto percent = [&](uint64_t v_prev, uint64_t v_cur) {
            return 100.0 * (double)(v_cur - v_prev) / (double)total_delta;
        };
        cpuInfo.user = percent(prevCpuTime.user, curTimes.user);
        cpuInfo.nice = percent(prevCpuTime.nice, curTimes.nice);
        cpuInfo.sys = percent(prevCpuTime.system, curTimes.system);
        cpuInfo.idle = percent(prevCpuTime.idle, curTimes.idle);
        cpuInfo.iowait = percent(prevCpuTime.iowait, curTimes.iowait);
        cpuInfo.irq = percent(prevCpuTime.irq, curTimes.irq);
        cpuInfo.softirq = percent(prevCpuTime.softirq, curTimes.softirq);
        cpuInfo.steal = percent(prevCpuTime.steal, curTimes.steal);
        prevCpuTime = curTimes;

        HLOGI(name(),
              "CpuInfo cpu_id: {cpuInfo.cpu_id: %u}, online: {cpuInfo.online: %d}, cur_freq: {cpuInfo.cur_freq: %u}, "
              "temp: "
              "{cpuInfo.temp: %u}, user: {cpuInfo.user: %.2f}, sys: {cpuInfo.sys: %.2f}, nice: {cpuInfo.nice: %.2f}, "
              "idle: "
              "{cpuInfo.idle: %.2f}, iowait: {cpuInfo.iowait: %.2f}, irq: {cpuInfo.irq: %.2f}, softirq: "
              "{cpuInfo.softirq: %.2f}, "
              "steal: {cpuInfo.steal: %.2f}",
              cpuInfo.cpu_id, cpuInfo.online, cpuInfo.cur_freq, cpuInfo.temp, cpuInfo.user, cpuInfo.sys, cpuInfo.nice,
              cpuInfo.idle, cpuInfo.iowait, cpuInfo.irq, cpuInfo.softirq, cpuInfo.steal);
#if ENABLE_DEBUG_PRINTF
        std::cout << "[" << name() << "] " << cpuInfo << std::endl;
#endif
    }
    CpuTasksInfo info = get_cpu_tasks_info();
    HLOGI(name(),
          "Total: {info.total_tasks: %u}, Running: {info.running: %u}, Sleeping: {info.sleeping: %u}, Stopped: "
          "{info.stopped: %u}, Zombie: {info.zombie: %u}",
          info.total_tasks, info.running, info.sleeping, info.stopped, info.zombie);
#if ENABLE_DEBUG_PRINTF
    std::cout << "[" << name() << "] " << "Total: " << info.total_tasks << " Running: " << info.running
              << " Sleeping: " << info.sleeping << " Stopped: " << info.stopped << " Zombie: " << info.zombie
              << std::endl;
    std::cout << "====================================" << std::endl;
#endif
}

bool CpuInfoCollector::read_cpu_times(int cpu_id, CpuTimes& out) {
    std::ifstream fs("/proc/stat");
    if (!fs) return false;

    std::string line;
    const std::string target = "cpu" + std::to_string(cpu_id);

    while (std::getline(fs, line)) {
        if (line.rfind(target, 0) == 0) {
            std::stringstream ss(line);
            std::string name;
            ss >> name;
            ss >> out.user >> out.nice >> out.system >> out.idle >> out.iowait >> out.irq >> out.softirq >> out.steal;
            return true;
        }
    }
    return false;
}

int CpuInfoCollector::read_cpu_freq(int cpu_id) {
    std::string path = "/sys/devices/system/cpu/cpu" + std::to_string(cpu_id) + "/cpufreq/scaling_cur_freq";
    std::ifstream fs(path);
    int freq = 0;
    fs >> freq;
    return freq;
}

bool CpuInfoCollector::read_cpu_online(int cpu_id) {
    std::string path = "/sys/devices/system/cpu/cpu" + std::to_string(cpu_id) + "/online";
    std::ifstream fs(path);
    int val = 1;
    fs >> val;
    return val == 1;
}

int CpuInfoCollector::read_cpu_temp(uint8_t cpu_id) {
    static const std::map<uint8_t, uint8_t> cpuIdToThermalZone = {
        {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 7}, {5, 8}, {6, 9}, {7, 10},
    };
    std::string path = "/sys/class/thermal/thermal_zone" + std::to_string(cpuIdToThermalZone.at(cpu_id)) + "/temp";
    std::ifstream fs(path);
    int temp = 0;
    fs >> temp;  // 单位：摄氏度
    return temp / 1000;
}

CpuTasksInfo CpuInfoCollector::get_cpu_tasks_info() {
    CpuTasksInfo info;

    DIR* dir = opendir("/proc");
    if (!dir) return info;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (!isdigit(entry->d_name[0])) continue;

        info.total_tasks++;

        std::string statusPath = std::string("/proc/") + entry->d_name + "/status";
        std::ifstream f(statusPath);
        if (!f.is_open()) continue;

        std::string line;
        while (std::getline(f, line)) {
            if (line.rfind("State:", 0) == 0) {
                char state = 0;
                sscanf(line.c_str(), "State:\t%c", &state);

                switch (state) {
                    case 'R':
                        info.running++;
                        break;
                    case 'S':  // sleeping
                        info.sleeping++;
                        break;
                    case 'D':  // disk sleep (top counts as sleeping)
                        info.sleeping++;
                        break;
                    case 'T':  // stopped
                        info.stopped++;
                        break;
                    case 'Z':  // zombie
                        info.zombie++;
                        break;
                    default:
                        break;
                }

                break;
            }
        }
    }

    closedir(dir);
    return info;
}

}  // namespace system_monitor
