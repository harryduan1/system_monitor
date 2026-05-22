#include "collectors/CpuInfoCollector.h"

#include <fcntl.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <thread>
#include <unordered_map>

#include "HLog.hpp"
#include "ProcReader.h"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_CPU_INFO
REGISTER_COLLECTOR(CpuInfoCollector);
#endif

static const std::unordered_map<uint8_t, uint8_t> cpuIdToPolicy = {
    {0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 4}, {5, 4}, {6, 4}, {7, 7},
};

CpuInfoCollector::CpuInfoCollector() {
    cpuCount_ = std::thread::hardware_concurrency();  // 获取 CPU 核心数
    if (cpuCount_ > kMaxCpuCores) cpuCount_ = kMaxCpuCores;
    prevCpuTimes_.resize(cpuCount_);
    curCpuTimes_.resize(cpuCount_);
    read_all_cpu_times(prevCpuTimes_);
    cur_.count = cpuCount_;
}

bool CpuInfoCollector::collect(Sample& out) {
    if (!read_all_cpu_times(curCpuTimes_)) return false;

    std::unordered_map<uint8_t, std::string> policyCache;
    for (const auto& [cpu, policyId] : cpuIdToPolicy) {
        if (policyCache.find(policyId) == policyCache.end()) {
            policyCache[policyId] = read_policy_file(policyId);
        }
    }

    for (int i = 0; i < cpuCount_; ++i) {
        CpuTimes& prev = prevCpuTimes_[i];
        CpuTimes& curr = curCpuTimes_[i];
        uint64_t  total_delta = curr.total() - prev.total();

        CpuInfo info{};
        info.cpu_id = i;
        info.online = read_cpu_online(i);
        info.cur_freq = read_cpu_freq(i);
        info.temp = read_cpu_temp(i);
        auto policyIt = cpuIdToPolicy.find(i);
        if (policyIt != cpuIdToPolicy.end()) info.policy = policyCache[policyIt->second];

        if (total_delta > 0) {
            auto pct = [&](uint64_t a, uint64_t b) {
                return 100.0 * (double)(b - a) / (double)total_delta;
            };
            info.user    = pct(prev.user, curr.user);
            info.nice    = pct(prev.nice, curr.nice);
            info.sys     = pct(prev.system, curr.system);
            info.idle    = pct(prev.idle, curr.idle);
            info.iowait  = pct(prev.iowait, curr.iowait);
            info.irq     = pct(prev.irq, curr.irq);
            info.softirq = pct(prev.softirq, curr.softirq);
            info.steal   = pct(prev.steal, curr.steal);
        }

        cur_.cores[i] = info;
        prev = curr;
    }

    const auto& c = cur_.cores;
    HLOGI(name(),
          "CpuInfo_1 cpu_id: {cpuInfo_1.cpu_id: %u}, online: {cpuInfo_1.online: %d}, cur_freq: {cpuInfo_1.cur_freq: "
          "%u}, temp: {cpuInfo_1.temp: %.2f}, user: {cpuInfo_1.user: %.2f}, sys: {cpuInfo_1.sys: %.2f}, nice: "
          "{cpuInfo_1.nice: %.2f}, idle: {cpuInfo_1.idle: %.2f}, iowait: {cpuInfo_1.iowait: %.2f}, irq: "
          "{cpuInfo_1.irq: %.2f}, softirq: {cpuInfo_1.softirq: %.2f}, steal: {cpuInfo_1.steal: %.2f}, policy: "
          "{cpuInfo_1.policy: %s}",
          c[0].cpu_id, c[0].online, c[0].cur_freq, c[0].temp, c[0].user,
          c[0].sys, c[0].nice, c[0].idle, c[0].iowait, c[0].irq, c[0].softirq, c[0].steal,
          c[0].policy.c_str());
    HLOGI(name(),
          "CpuInfo_2 cpu_id: {cpuInfo_2.cpu_id: %u}, online: {cpuInfo_2.online: %d}, cur_freq: {cpuInfo_2.cur_freq: "
          "%u}, temp: {cpuInfo_2.temp: %.2f}, user: {cpuInfo_2.user: %.2f}, sys: {cpuInfo_2.sys: %.2f}, nice: "
          "{cpuInfo_2.nice: %.2f}, idle: {cpuInfo_2.idle: %.2f}, iowait: {cpuInfo_2.iowait: %.2f}, irq: "
          "{cpuInfo_2.irq: %.2f}, softirq: {cpuInfo_2.softirq: %.2f}, steal: {cpuInfo_2.steal: %.2f}, policy: "
          "{cpuInfo_2.policy: %s}",
          c[1].cpu_id, c[1].online, c[1].cur_freq, c[1].temp, c[1].user,
          c[1].sys, c[1].nice, c[1].idle, c[1].iowait, c[1].irq, c[1].softirq, c[1].steal,
          c[1].policy.c_str());
    HLOGI(name(),
          "CpuInfo_3 cpu_id: {cpuInfo_3.cpu_id: %u}, online: {cpuInfo_3.online: %d}, cur_freq: {cpuInfo_3.cur_freq: "
          "%u}, temp: {cpuInfo_3.temp: %.2f}, user: {cpuInfo_3.user: %.2f}, sys: {cpuInfo_3.sys: %.2f}, nice: "
          "{cpuInfo_3.nice: %.2f}, idle: {cpuInfo_3.idle: %.2f}, iowait: {cpuInfo_3.iowait: %.2f}, irq: "
          "{cpuInfo_3.irq: %.2f}, softirq: {cpuInfo_3.softirq: %.2f}, steal: {cpuInfo_3.steal: %.2f}, policy: "
          "{cpuInfo_3.policy: %s}",
          c[2].cpu_id, c[2].online, c[2].cur_freq, c[2].temp, c[2].user,
          c[2].sys, c[2].nice, c[2].idle, c[2].iowait, c[2].irq, c[2].softirq, c[2].steal,
          c[2].policy.c_str());
    HLOGI(name(),
          "CpuInfo_4 cpu_id: {cpuInfo_4.cpu_id: %u}, online: {cpuInfo_4.online: %d}, cur_freq: {cpuInfo_4.cur_freq: "
          "%u}, temp: {cpuInfo_4.temp: %.2f}, user: {cpuInfo_4.user: %.2f}, sys: {cpuInfo_4.sys: %.2f}, nice: "
          "{cpuInfo_4.nice: %.2f}, idle: {cpuInfo_4.idle: %.2f}, iowait: {cpuInfo_4.iowait: %.2f}, irq: "
          "{cpuInfo_4.irq: %.2f}, softirq: {cpuInfo_4.softirq: %.2f}, steal: {cpuInfo_4.steal: %.2f}, policy: "
          "{cpuInfo_4.policy: %s}",
          c[3].cpu_id, c[3].online, c[3].cur_freq, c[3].temp, c[3].user,
          c[3].sys, c[3].nice, c[3].idle, c[3].iowait, c[3].irq, c[3].softirq, c[3].steal,
          c[3].policy.c_str());
    HLOGI(name(),
          "CpuInfo_5 cpu_id: {cpuInfo_5.cpu_id: %u}, online: {cpuInfo_5.online: %d}, cur_freq: {cpuInfo_5.cur_freq: "
          "%u}, temp: {cpuInfo_5.temp: %.2f}, user: {cpuInfo_5.user: %.2f}, sys: {cpuInfo_5.sys: %.2f}, nice: "
          "{cpuInfo_5.nice: %.2f}, idle: {cpuInfo_5.idle: %.2f}, iowait: {cpuInfo_5.iowait: %.2f}, irq: "
          "{cpuInfo_5.irq: %.2f}, softirq: {cpuInfo_5.softirq: %.2f}, steal: {cpuInfo_5.steal: %.2f}, policy: "
          "{cpuInfo_5.policy: %s}",
          c[4].cpu_id, c[4].online, c[4].cur_freq, c[4].temp, c[4].user,
          c[4].sys, c[4].nice, c[4].idle, c[4].iowait, c[4].irq, c[4].softirq, c[4].steal,
          c[4].policy.c_str());
    HLOGI(name(),
          "CpuInfo_6 cpu_id: {cpuInfo_6.cpu_id: %u}, online: {cpuInfo_6.online: %d}, cur_freq: {cpuInfo_6.cur_freq: "
          "%u}, temp: {cpuInfo_6.temp: %.2f}, user: {cpuInfo_6.user: %.2f}, sys: {cpuInfo_6.sys: %.2f}, nice: "
          "{cpuInfo_6.nice: %.2f}, idle: {cpuInfo_6.idle: %.2f}, iowait: {cpuInfo_6.iowait: %.2f}, irq: "
          "{cpuInfo_6.irq: %.2f}, softirq: {cpuInfo_6.softirq: %.2f}, steal: {cpuInfo_6.steal: %.2f}, policy: "
          "{cpuInfo_6.policy: %s}",
          c[5].cpu_id, c[5].online, c[5].cur_freq, c[5].temp, c[5].user,
          c[5].sys, c[5].nice, c[5].idle, c[5].iowait, c[5].irq, c[5].softirq, c[5].steal,
          c[5].policy.c_str());
    HLOGI(name(),
          "CpuInfo_7 cpu_id: {cpuInfo_7.cpu_id: %u}, online: {cpuInfo_7.online: %d}, cur_freq: {cpuInfo_7.cur_freq: "
          "%u}, temp: {cpuInfo_7.temp: %.2f}, user: {cpuInfo_7.user: %.2f}, sys: {cpuInfo_7.sys: %.2f}, nice: "
          "{cpuInfo_7.nice: %.2f}, idle: {cpuInfo_7.idle: %.2f}, iowait: {cpuInfo_7.iowait: %.2f}, irq: "
          "{cpuInfo_7.irq: %.2f}, softirq: {cpuInfo_7.softirq: %.2f}, steal: {cpuInfo_7.steal: %.2f}, policy: "
          "{cpuInfo_7.policy: %s}",
          c[6].cpu_id, c[6].online, c[6].cur_freq, c[6].temp, c[6].user,
          c[6].sys, c[6].nice, c[6].idle, c[6].iowait, c[6].irq, c[6].softirq, c[6].steal,
          c[6].policy.c_str());
    HLOGI(name(),
          "CpuInfo_8 cpu_id: {cpuInfo_8.cpu_id: %u}, online: {cpuInfo_8.online: %d}, cur_freq: {cpuInfo_8.cur_freq: "
          "%u}, temp: {cpuInfo_8.temp: %.2f}, user: {cpuInfo_8.user: %.2f}, sys: {cpuInfo_8.sys: %.2f}, nice: "
          "{cpuInfo_8.nice: %.2f}, idle: {cpuInfo_8.idle: %.2f}, iowait: {cpuInfo_8.iowait: %.2f}, irq: "
          "{cpuInfo_8.irq: %.2f}, softirq: {cpuInfo_8.softirq: %.2f}, steal: {cpuInfo_8.steal: %.2f}, policy: "
          "{cpuInfo_8.policy: %s}",
          c[7].cpu_id, c[7].online, c[7].cur_freq, c[7].temp, c[7].user,
          c[7].sys, c[7].nice, c[7].idle, c[7].iowait, c[7].irq, c[7].softirq, c[7].steal,
          c[7].policy.c_str());

    out = {kCpu, 0, &cur_};
    return true;
}

bool CpuInfoCollector::read_all_cpu_times(std::vector<CpuTimes>& out) {
    // 使用更高效的直接读取方式
    int fd = open("/proc/stat", O_RDONLY);
    if (fd < 0) return false;

    char    buf[8192];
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

        int         cpu_id = 0;
        const char* p      = line_start + 3;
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
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_cur_freq", cpu_id);
    long freq = 0;
    if (!read_file_value(path, freq)) return 0;
    return freq;
}

std::string CpuInfoCollector::read_policy_file(uint8_t policy_id) {
    char path[64];
    snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpufreq/policy%u/scaling_governor", policy_id);

    int fd = open(path, O_RDONLY);
    if (fd < 0) return "";

    char    buf[32] = {0};
    ssize_t n       = read(fd, buf, sizeof(buf) - 1);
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
    if (!read_file_value(path, online)) return false;
    return online == 1;
}

float CpuInfoCollector::read_cpu_temp(uint8_t cpu_id) {
    static const std::unordered_map<uint8_t, uint8_t> cpuIdToThermalZone = {
        {0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 7}, {5, 8}, {6, 9}, {7, 10},
    };
    auto it = cpuIdToThermalZone.find(cpu_id);
    if (it == cpuIdToThermalZone.end()) return 0.0f;

    char path[64];
    snprintf(path, sizeof(path), "/sys/class/thermal/thermal_zone%d/temp", it->second);
    long temp_milli = 0;
    if (!read_file_value(path, temp_milli)) return 0.0f;
    return temp_milli / 1000.0f;  // 返回摄氏度
}

}  // namespace system_monitor
