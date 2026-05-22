#pragma once

#include "framework/ICollector.h"
#include "samples/Samples.h"

namespace system_monitor {

struct VmstatInfo {
    uint64_t pgpgin  = 0;
    uint64_t pgpgout = 0;
    uint64_t pswpin  = 0;
    uint64_t pswpout = 0;
};

struct ProcStatInfo {
    uint64_t user    = 0;
    uint64_t nice    = 0;
    uint64_t system  = 0;
    uint64_t idle    = 0;
    uint64_t iowait  = 0;
    uint64_t irq     = 0;
    uint64_t softirq = 0;
    uint64_t steal   = 0;
    uint64_t procs_r = 0;
    uint64_t procs_b = 0;
    uint64_t intr    = 0;
    uint64_t ctxt    = 0;
};

class IOWaitCollector : public ICollector {
public:
    IOWaitCollector();

    const char* name() const override        { return "IOWaitCollector"; }
    uint32_t    interval_ms() const override { return 1000; }
    SampleType  type() const override        { return kIoWait; }
    bool        collect(Sample& out) override;

private:
    bool read_vmstat(VmstatInfo& info);
    bool read_proc_stat(ProcStatInfo& info);
    bool read_meminfo(uint64_t& swpd, uint64_t& free_mem, uint64_t& buff, uint64_t& cache);
    bool read_dma_buf(uint64_t& dma_buf);

    void calculate_metrics(const VmstatInfo&   prev_vm, const VmstatInfo&   curr_vm,
                           const ProcStatInfo& prev_st, const ProcStatInfo& curr_st,
                           IoWaitSample&       out);
    std::string get_timestamp();
    void        print_vmstat_format(const IoWaitSample& m);

    VmstatInfo   prev_vmstat_{};
    ProcStatInfo prev_stat_{};
    bool         first_sample_  = true;
    int          line_count_    = 0;
    bool         header_printed_= false;
    IoWaitSample cur_{};
};

}  // namespace system_monitor
