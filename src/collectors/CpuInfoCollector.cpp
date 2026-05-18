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

    // 预读取唯一的 policy 文件，避免重复 IO（cpu 0-3→policy0, 4-6→policy4, 7→policy7）
    std::unordered_map<uint8_t, std::string> policyCache;
    for (const auto& [cpu, policyId] : cpuIdToPolicy) {
        if (policyCache.find(policyId) == policyCache.end()) {
            policyCache[policyId] = read_policy_file(policyId);
        }
    }

    std::array<CpuInfo, 8> cpuInfos;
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
        cpuInfo.policy = policyCache[cpuIdToPolicy.at(i)];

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
        cpuInfos[i] = cpuInfo;
        prevCpuTime = curTimes;
#if ENABLE_DEBUG_PRINTF
        std::cout << "[" << name() << "] " << cpuInfo << std::endl;
#endif
    }

    HLOGI(name(),
          "CpuInfo_1 cpu_id: {cpuInfo_1.cpu_id: %u}, online: {cpuInfo_1.online: %d}, cur_freq: {cpuInfo_1.cur_freq: "
          "%u}, temp: {cpuInfo_1.temp: %.2f}, user: {cpuInfo_1.user: %.2f}, sys: {cpuInfo_1.sys: %.2f}, nice: "
          "{cpuInfo_1.nice: %.2f}, idle: {cpuInfo_1.idle: %.2f}, iowait: {cpuInfo_1.iowait: %.2f}, irq: "
          "{cpuInfo_1.irq: %.2f}, softirq: {cpuInfo_1.softirq: %.2f}, steal: {cpuInfo_1.steal: %.2f}, policy: "
          "{cpuInfo_1.policy: %s}",
          cpuInfos[0].cpu_id, cpuInfos[0].online, cpuInfos[0].cur_freq, cpuInfos[0].temp, cpuInfos[0].user,
          cpuInfos[0].sys, cpuInfos[0].nice, cpuInfos[0].idle, cpuInfos[0].iowait, cpuInfos[0].irq, cpuInfos[0].softirq,
          cpuInfos[0].steal, cpuInfos[0].policy.c_str());
    HLOGI(name(),
          "CpuInfo_2 cpu_id: {cpuInfo_2.cpu_id: %u}, online: {cpuInfo_2.online: %d}, cur_freq: {cpuInfo_2.cur_freq: "
          "%u}, temp: {cpuInfo_2.temp: %.2f}, user: {cpuInfo_2.user: %.2f}, sys: {cpuInfo_2.sys: %.2f}, nice: "
          "{cpuInfo_2.nice: %.2f}, idle: {cpuInfo_2.idle: %.2f}, iowait: {cpuInfo_2.iowait: %.2f}, irq: "
          "{cpuInfo_2.irq: %.2f}, softirq: {cpuInfo_2.softirq: %.2f}, steal: {cpuInfo_2.steal: %.2f}, policy: "
          "{cpuInfo_2.policy: %s}",
          cpuInfos[1].cpu_id, cpuInfos[1].online, cpuInfos[1].cur_freq, cpuInfos[1].temp, cpuInfos[1].user,
          cpuInfos[1].sys, cpuInfos[1].nice, cpuInfos[1].idle, cpuInfos[1].iowait, cpuInfos[1].irq, cpuInfos[1].softirq,
          cpuInfos[1].steal, cpuInfos[1].policy.c_str());
    HLOGI(name(),
          "CpuInfo_3 cpu_id: {cpuInfo_3.cpu_id: %u}, online: {cpuInfo_3.online: %d}, cur_freq: {cpuInfo_3.cur_freq: "
          "%u}, temp: {cpuInfo_3.temp: %.2f}, user: {cpuInfo_3.user: %.2f}, sys: {cpuInfo_3.sys: %.2f}, nice: "
          "{cpuInfo_3.nice: %.2f}, idle: {cpuInfo_3.idle: %.2f}, iowait: {cpuInfo_3.iowait: %.2f}, irq: "
          "{cpuInfo_3.irq: %.2f}, softirq: {cpuInfo_3.softirq: %.2f}, steal: {cpuInfo_3.steal: %.2f}, policy: "
          "{cpuInfo_3.policy: %s}",
          cpuInfos[2].cpu_id, cpuInfos[2].online, cpuInfos[2].cur_freq, cpuInfos[2].temp, cpuInfos[2].user,
          cpuInfos[2].sys, cpuInfos[2].nice, cpuInfos[2].idle, cpuInfos[2].iowait, cpuInfos[2].irq, cpuInfos[2].softirq,
          cpuInfos[2].steal, cpuInfos[2].policy.c_str());
    HLOGI(name(),
          "CpuInfo_4 cpu_id: {cpuInfo_4.cpu_id: %u}, online: {cpuInfo_4.online: %d}, cur_freq: {cpuInfo_4.cur_freq: "
          "%u}, temp: {cpuInfo_4.temp: %.2f}, user: {cpuInfo_4.user: %.2f}, sys: {cpuInfo_4.sys: %.2f}, nice: "
          "{cpuInfo_4.nice: %.2f}, idle: {cpuInfo_4.idle: %.2f}, iowait: {cpuInfo_4.iowait: %.2f}, irq: "
          "{cpuInfo_4.irq: %.2f}, softirq: {cpuInfo_4.softirq: %.2f}, steal: {cpuInfo_4.steal: %.2f}, policy: "
          "{cpuInfo_4.policy: %s}",
          cpuInfos[3].cpu_id, cpuInfos[3].online, cpuInfos[3].cur_freq, cpuInfos[3].temp, cpuInfos[3].user,
          cpuInfos[3].sys, cpuInfos[3].nice, cpuInfos[3].idle, cpuInfos[3].iowait, cpuInfos[3].irq, cpuInfos[3].softirq,
          cpuInfos[3].steal, cpuInfos[3].policy.c_str());
    HLOGI(name(),
          "CpuInfo_5 cpu_id: {cpuInfo_5.cpu_id: %u}, online: {cpuInfo_5.online: %d}, cur_freq: {cpuInfo_5.cur_freq: "
          "%u}, temp: {cpuInfo_5.temp: %.2f}, user: {cpuInfo_5.user: %.2f}, sys: {cpuInfo_5.sys: %.2f}, nice: "
          "{cpuInfo_5.nice: %.2f}, idle: {cpuInfo_5.idle: %.2f}, iowait: {cpuInfo_5.iowait: %.2f}, irq: "
          "{cpuInfo_5.irq: %.2f}, softirq: {cpuInfo_5.softirq: %.2f}, steal: {cpuInfo_5.steal: %.2f}, policy: "
          "{cpuInfo_5.policy: %s}",
          cpuInfos[4].cpu_id, cpuInfos[4].online, cpuInfos[4].cur_freq, cpuInfos[4].temp, cpuInfos[4].user,
          cpuInfos[4].sys, cpuInfos[4].nice, cpuInfos[4].idle, cpuInfos[4].iowait, cpuInfos[4].irq, cpuInfos[4].softirq,
          cpuInfos[4].steal, cpuInfos[4].policy.c_str());
    HLOGI(name(),
          "CpuInfo_6 cpu_id: {cpuInfo_6.cpu_id: %u}, online: {cpuInfo_6.online: %d}, cur_freq: {cpuInfo_6.cur_freq: "
          "%u}, temp: {cpuInfo_6.temp: %.2f}, user: {cpuInfo_6.user: %.2f}, sys: {cpuInfo_6.sys: %.2f}, nice: "
          "{cpuInfo_6.nice: %.2f}, idle: {cpuInfo_6.idle: %.2f}, iowait: {cpuInfo_6.iowait: %.2f}, irq: "
          "{cpuInfo_6.irq: %.2f}, softirq: {cpuInfo_6.softirq: %.2f}, steal: {cpuInfo_6.steal: %.2f}, policy: "
          "{cpuInfo_6.policy: %s}",
          cpuInfos[5].cpu_id, cpuInfos[5].online, cpuInfos[5].cur_freq, cpuInfos[5].temp, cpuInfos[5].user,
          cpuInfos[5].sys, cpuInfos[5].nice, cpuInfos[5].idle, cpuInfos[5].iowait, cpuInfos[5].irq, cpuInfos[5].softirq,
          cpuInfos[5].steal, cpuInfos[5].policy.c_str());
    HLOGI(name(),
          "CpuInfo_7 cpu_id: {cpuInfo_7.cpu_id: %u}, online: {cpuInfo_7.online: %d}, cur_freq: {cpuInfo_7.cur_freq: "
          "%u}, temp: {cpuInfo_7.temp: %.2f}, user: {cpuInfo_7.user: %.2f}, sys: {cpuInfo_7.sys: %.2f}, nice: "
          "{cpuInfo_7.nice: %.2f}, idle: {cpuInfo_7.idle: %.2f}, iowait: {cpuInfo_7.iowait: %.2f}, irq: "
          "{cpuInfo_7.irq: %.2f}, softirq: {cpuInfo_7.softirq: %.2f}, steal: {cpuInfo_7.steal: %.2f}, policy: "
          "{cpuInfo_7.policy: %s}",
          cpuInfos[6].cpu_id, cpuInfos[6].online, cpuInfos[6].cur_freq, cpuInfos[6].temp, cpuInfos[6].user,
          cpuInfos[6].sys, cpuInfos[6].nice, cpuInfos[6].idle, cpuInfos[6].iowait, cpuInfos[6].irq, cpuInfos[6].softirq,
          cpuInfos[6].steal, cpuInfos[6].policy.c_str());
    HLOGI(name(),
          "CpuInfo_8 cpu_id: {cpuInfo_8.cpu_id: %u}, online: {cpuInfo_8.online: %d}, cur_freq: {cpuInfo_8.cur_freq: "
          "%u}, temp: {cpuInfo_8.temp: %.2f}, user: {cpuInfo_8.user: %.2f}, sys: {cpuInfo_8.sys: %.2f}, nice: "
          "{cpuInfo_8.nice: %.2f}, idle: {cpuInfo_8.idle: %.2f}, iowait: {cpuInfo_8.iowait: %.2f}, irq: "
          "{cpuInfo_8.irq: %.2f}, softirq: {cpuInfo_8.softirq: %.2f}, steal: {cpuInfo_8.steal: %.2f}, policy: "
          "{cpuInfo_8.policy: %s}",
          cpuInfos[7].cpu_id, cpuInfos[7].online, cpuInfos[7].cur_freq, cpuInfos[7].temp, cpuInfos[7].user,
          cpuInfos[7].sys, cpuInfos[7].nice, cpuInfos[7].idle, cpuInfos[7].iowait, cpuInfos[7].irq, cpuInfos[7].softirq,
          cpuInfos[7].steal, cpuInfos[7].policy.c_str());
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

static std::unordered_map<uint8_t, uint8_t> cpuIdToPolicy = {
    {0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 4}, {5, 4}, {6, 4}, {7, 7},
};
std::string CpuInfoCollector::read_policy_file(uint8_t policy_id) {
    char path[64];
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpufreq/policy%u/scaling_governor", policy_id);

    int fd = open(path, O_RDONLY);
    if (fd < 0) return "";

    char buf[32] = {0};
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);

    if (n <= 0) return "";

    buf[n] = '\0';
    if (buf[n - 1] == '\n') buf[n - 1] = '\0';

    return std::string(buf);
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
