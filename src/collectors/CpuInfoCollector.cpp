#include "CpuInfoCollector.hpp"

#include <dirent.h>
#include <sys/types.h>

#include <unordered_map>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_CPU_INFO
REGISTER_COLLECTOR(CpuInfoCollector);
#endif

CpuInfoCollector::CpuInfoCollector() {
    cpuCount_ = std::thread::hardware_concurrency();  // 获取 CPU 核心数
    prevCpuTimes_.resize(cpuCount_);
    curCpuTimes_.resize(cpuCount_);
    read_all_cpu_times(prevCpuTimes_);
}

int CpuInfoCollector::interval_ms() const {
    return 1000;  // 1s一次（静态信息）
}

const char* CpuInfoCollector::name() const { return "cpuinfo"; }

void CpuInfoCollector::collect() {
    read_all_cpu_times(curCpuTimes_);
    for (int i = 0; i < cpuCount_; ++i) {
        CpuTimes& prevCpuTime = prevCpuTimes_[i];
        CpuTimes& curTimes = curCpuTimes_[i];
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
              "{cpuInfo.temp: %.2f}, user: {cpuInfo.user: %.2f}, sys: {cpuInfo.sys: %.2f}, nice: {cpuInfo.nice: %.2f}, "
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
}

bool CpuInfoCollector::read_all_cpu_times(std::vector<CpuTimes>& out) {
    std::ifstream fs("/proc/stat");
    if (!fs) return false;

    std::string line;
    while (std::getline(fs, line)) {
        if (line.rfind("cpu", 0) != 0) break;
        if (line.rfind("cpu ", 0) == 0) continue;  // 跳过总体统计

        // 解析CPU编号
        size_t space_pos = line.find(' ');
        if (space_pos == std::string::npos) continue;

        int cpu_id = std::stoi(line.substr(3, space_pos - 3));
        if (cpu_id >= out.size()) continue;

        // 解析时间数据
        std::stringstream ss(line.substr(space_pos + 1));
        ss >> out[cpu_id].user >> out[cpu_id].nice >> out[cpu_id].system >> out[cpu_id].idle >> out[cpu_id].iowait >>
            out[cpu_id].irq >> out[cpu_id].softirq >> out[cpu_id].steal;
    }
    return true;
}

int CpuInfoCollector::read_cpu_freq(int cpu_id) {
    char path[64];
    sprintf(path, "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", cpu_id);
    std::cout << "cpu_id: " << cpu_id << "path: " << path << std::endl;

    long freq = 0;
    if (!read_file_value(path, freq)) {
        return 0;
    }
    return freq;
}

bool CpuInfoCollector::read_cpu_online(int cpu_id) {
    char path[64];
    sprintf(path, "/sys/devices/system/cpu/cpu%d/online", cpu_id);
    std::cout << "cpu_id: " << cpu_id << "path: " << path << std::endl;

    long online = 0;
    if (!read_file_value(path, online)) {
        return false;
    }
    return online == 1;
}

float CpuInfoCollector::read_cpu_temp(uint8_t cpu_id) {
    static const std::unordered_map<uint8_t, uint8_t> cpuIdToThermalZone = {
        {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 7}, {5, 8}, {6, 9}, {7, 10},
    };
    char path[64];
    sprintf(path, "/sys/class/thermal/thermal_zone%d/temp", cpuIdToThermalZone.at(cpu_id));
    std::cout << "cpu_id: " << cpu_id << "path: " << path << std::endl;

    long temp_milli = 0;
    if (!read_file_value(path, temp_milli)) {
        return 0.00f;
    }

    return temp_milli / 1000.0f;  // 返回摄氏度
}
}  // namespace system_monitor
