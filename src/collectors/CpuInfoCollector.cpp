#include "CpuInfoCollector.hpp"

#include <map>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

static CollectorRegistrar<CpuInfoCollector> reg;

CpuInfoCollector::CpuInfoCollector() {
    cpuCount_ = std::thread::hardware_concurrency();  // 获取 CPU 核心数
    prevCpuTimes_.reserve(cpuCount_);
    for (int i = 0; i < cpuCount_; ++i) {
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
        uint64_t cur_total  = curTimes.total();
        uint64_t total_delta = cur_total - prev_total;
        uint64_t idle_delta = curTimes.idle - prevCpuTime.idle;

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
        std::cout << "[" << name() << "] " << cpuInfo << std::endl;
    }
    CpuTasksInfo info = get_cpu_tasks_info();
        std::cout << "[" << name() << "] " <<"Total: " << info.total_tasks
                  << " Running: " << info.running
                  << " Sleeping: " << info.sleeping
                  << " Stopped: " << info.stopped
                  << " Zombie: " << info.zombie << std::endl;
    std::cout << "====================================" << std::endl;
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
    fs >> temp;
    return temp;  // 单位：毫摄氏度
}

CpuTasksInfo CpuInfoCollector::get_cpu_tasks_info() {
    CpuTasksInfo info;

    // 1. 总任务数 + 运行中任务数: /proc/stat
    std::ifstream stat("/proc/stat");
    std::string line;
    while (std::getline(stat, line)) {
        if (line.rfind("processes", 0) == 0) {
            // processes N
            std::istringstream ss(line);
            std::string key;
            ss >> key >> info.total_tasks;
        } else if (line.rfind("procs_running", 0) == 0) {
            std::istringstream ss2(line);
            std::string key;
            ss2 >> key >> info.running;
        }
    }
    stat.close();

    // 2. 遍历 /proc 获取 sleeping/stopped/zombie
    for (int pid = 1; pid < 32768; ++pid) {
        std::string stat_path = "/proc/" + std::to_string(pid) + "/stat";
        std::ifstream f(stat_path);
        if (!f.is_open()) continue;

        std::string content;
        std::getline(f, content);
        f.close();

        std::istringstream ss(content);
        std::string token;
        int field = 1;
        char state = 0;
        while (ss >> token) {
            if (field == 3) {  // 第3个字段是进程状态
                state = token[0];
                break;
            }
            ++field;
        }

        switch (state) {
            case 'R':
                info.running++;
                break;  // 运行中
            case 'S':
                info.sleeping++;
                break;  // 休眠
            case 'T':
                info.stopped++;
                break;  // 停止
            case 'Z':
                info.zombie++;
                break;  // 僵尸
            default:
                break;
        }
    }

    return info;
}

}  // namespace system_monitor
