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

        std::string cpuLabel = "CpuInfo_" + std::to_string(i + 1);
        std::string fieldPrefix = "cpuInfo_" + std::to_string(i + 1);

        std::string logMsg = cpuLabel + " cpu_id: {" + fieldPrefix + ".cpu_id: %u}, " + "online: {" + fieldPrefix +
                             ".online: %d}, " + "cur_freq: {" + fieldPrefix + ".cur_freq: %u}, " + "temp: {" +
                             fieldPrefix + ".temp: %.2f}, " + "user: {" + fieldPrefix + ".user: %.2f}, " + "sys: {" +
                             fieldPrefix + ".sys: %.2f}, " + "nice: {" + fieldPrefix + ".nice: %.2f}, " + "idle: {" +
                             fieldPrefix + ".idle: %.2f}, " + "iowait: {" + fieldPrefix + ".iowait: %.2f}, " +
                             "irq: {" + fieldPrefix + ".irq: %.2f}, " + "softirq: {" + fieldPrefix +
                             ".softirq: %.2f}, " + "steal: {" + fieldPrefix + ".steal: %.2f}";

        HLOGI(name(), logMsg.c_str(), cpuInfo.cpu_id, cpuInfo.online, cpuInfo.cur_freq, cpuInfo.temp, cpuInfo.user,
              cpuInfo.sys, cpuInfo.nice, cpuInfo.idle, cpuInfo.iowait, cpuInfo.irq, cpuInfo.softirq, cpuInfo.steal);
#if ENABLE_DEBUG_PRINTF
        std::cout << "[" << name() << "] " << cpuInfo << std::endl;
#endif
    }
}

bool CpuInfoCollector::read_all_cpu_times(std::vector<CpuTimes>& out) {
    // 使用更高效的直接读取方式
    int fd = open("/proc/stat", O_RDONLY);
    if (fd < 0) return false;
    
    char buf[8192];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    
    if (n <= 0) return false;
    buf[n] = '\0';
    
    const char* line_start = buf;
    
    while (*line_start) {
        // 检查是否是cpu行
        if (line_start[0] != 'c' || line_start[1] != 'p' || line_start[2] != 'u') {
            line_start = strchr(line_start, '\n');
            if (!line_start) break;
            ++line_start;
            continue;
        }
        
        // 跳过 "cpu " (总体统计)
        if (line_start[3] == ' ') {
            line_start = strchr(line_start, '\n');
            if (!line_start) break;
            ++line_start;
            continue;
        }
        
        // 解析CPU编号 (cpu0, cpu1, ...)
        if (line_start[3] < '0' || line_start[3] > '9') {
            line_start = strchr(line_start, '\n');
            if (!line_start) break;
            ++line_start;
            continue;
        }
        
        int cpu_id = 0;
        const char* p = line_start + 3;
        while (*p >= '0' && *p <= '9') {
            cpu_id = cpu_id * 10 + (*p - '0');
            ++p;
        }
        
        if (cpu_id >= static_cast<int>(out.size())) {
            line_start = strchr(line_start, '\n');
            if (!line_start) break;
            ++line_start;
            continue;
        }
        
        // 跳过空格
        while (*p == ' ') ++p;
        
        // 解析8个时间值
        if (sscanf(p, "%lu %lu %lu %lu %lu %lu %lu %lu",
                   &out[cpu_id].user, &out[cpu_id].nice, &out[cpu_id].system,
                   &out[cpu_id].idle, &out[cpu_id].iowait, &out[cpu_id].irq,
                   &out[cpu_id].softirq, &out[cpu_id].steal) < 8) {
            line_start = strchr(line_start, '\n');
            if (!line_start) break;
            ++line_start;
            continue;
        }
        
        line_start = strchr(line_start, '\n');
        if (!line_start) break;
        ++line_start;
    }
    return true;
}

int CpuInfoCollector::read_cpu_freq(int cpu_id) {
    char path[64];
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", cpu_id);

    long freq = 0;
    if (!read_file_value(path, freq)) {
        return 0;
    }
    return freq;
}

bool CpuInfoCollector::read_cpu_online(int cpu_id) {
    char path[64];
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/online", cpu_id);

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
    snprintf(path, sizeof(path), "/sys/class/thermal/thermal_zone%d/temp", cpuIdToThermalZone.at(cpu_id));

    long temp_milli = 0;
    if (!read_file_value(path, temp_milli)) {
        return 0.00f;
    }

    return temp_milli / 1000.0f;  // 返回摄氏度
}
}  // namespace system_monitor
