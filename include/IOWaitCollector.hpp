#pragma once

#include <string>
#include <cstdint>
#include "Collector.h"
#include "ConfigManager.hpp"

namespace system_monitor {

struct VmstatInfo {
    uint64_t pgpgin = 0;   // bi
    uint64_t pgpgout = 0;  // bo
    uint64_t pswpin = 0;   // si
    uint64_t pswpout = 0;  // so
};

struct ProcStatInfo {
    uint64_t user = 0;
    uint64_t nice = 0;
    uint64_t system = 0;
    uint64_t idle = 0;
    uint64_t iowait = 0;
    uint64_t irq = 0;
    uint64_t softirq = 0;
    uint64_t steal = 0;
    uint64_t procs_r = 0;  // r
    uint64_t procs_b = 0;  // b
    uint64_t intr = 0;     // in (interrupts)
    uint64_t ctxt = 0;     // cs (context switches)
};

struct IOWaitMetrics {
    // vmstat format output
    uint64_t r = 0;
    uint64_t b = 0;
    uint64_t swpd = 0;
    uint64_t free = 0;
    uint64_t buff = 0;
    uint64_t cache = 0;
    uint64_t dma_buf = 0;
    uint64_t si = 0;
    uint64_t so = 0;
    uint64_t bi = 0;
    uint64_t bo = 0;
    uint64_t in_ = 0;
    uint64_t cs = 0;
    double us = 0.0;
    double sy = 0.0;
    double id = 0.0;
    double wa = 0.0;
    double st = 0.0;
    std::string timestamp;

    // iowait anomaly detection
    bool is_iowait_high = false;
    bool is_io_rw_high = false;
    bool is_block_processes_high = false;
    std::string anomaly_type;
    std::string anomaly_description;
};

class IOWaitCollector : public Collector {
public:
    IOWaitCollector();
    ~IOWaitCollector() override;
    
    int interval_ms() const override;
    const char* name() const override;
    void collect() override;

private:
    bool read_vmstat(VmstatInfo& info);
    bool read_proc_stat(ProcStatInfo& info);
    bool read_meminfo(uint64_t& swpd, uint64_t& free_mem, uint64_t& buff, uint64_t& cache);
    bool read_dma_buf(uint64_t& dma_buf);
    void calculate_metrics(const VmstatInfo& prev_vm, const VmstatInfo& curr_vm,
                           const ProcStatInfo& prev_stat, const ProcStatInfo& curr_stat,
                           IOWaitMetrics& metrics);
    void detect_anomaly(IOWaitMetrics& metrics);
    void print_vmstat_format(const IOWaitMetrics& metrics);
    std::string get_timestamp();

    // Previous values for rate calculation
    VmstatInfo prev_vmstat_;
    ProcStatInfo prev_stat_;
    bool first_sample_ = true;
    uint64_t prev_swap_total_ = 0;
    uint64_t prev_free_ = 0;
    uint64_t prev_buff_ = 0;
    uint64_t prev_cache_ = 0;
};

} // namespace system_monitor
