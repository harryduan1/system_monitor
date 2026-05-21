#include <map>

#include "Collector.h"

namespace system_monitor {

// 单位：MB
struct MemInfo {
    uint64_t mem_total = 0;
    uint64_t mem_free = 0;
    uint64_t mem_used = 0;
    uint64_t buffers = 0;
    uint64_t cached = 0;
    uint64_t mem_available = 0;

    uint64_t swap_total = 0;
    uint64_t swap_free = 0;
    uint64_t swap_used = 0;

#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const MemInfo& memInfo) {
        os << "[meminfo] "
           << "Total:" << memInfo.mem_total << " Free:" << memInfo.mem_free << " Used:" << memInfo.mem_used
           << " Buffers:" << memInfo.buffers << " Cached:" << memInfo.cached << " Avail:" << memInfo.mem_available
           << " SwapTotal:" << memInfo.swap_total << " SwapFree:" << memInfo.swap_free
           << " SwapUsed:" << memInfo.swap_used;
        return os;
    }
#endif
};

struct DmaInfo {
    uint64_t dma_total = 0;                 // 总dma个数
    uint64_t dma_buf_size = 0;              // dma内存的总字节数
    std::map<uint64_t, uint64_t> dma_bufs;  // 每个size的dma的个数，key=size, value=count

#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const DmaInfo& dmaInfo) {
        os << "[dmainfo] "
           << "Total:" << dmaInfo.dma_total << " BufSize:" << dmaInfo.dma_buf_size
           << "\n";
        int total = 0;
        for (const auto& [size, count] : dmaInfo.dma_bufs) {
            total += count;
            os << "size = " << size << ", count = " << count << "\n";
        }
        os << "cacul total = " << total << "\n";
        return os;
    }
#endif
};

class MemInfoCollector : public Collector {
   public:
    int interval_ms() const override { return 2000; }

    const char* name() const override { return "meminfo"; }

    void collect() override;

   private:
    void CollectDmaInfo();
    void parseObjectLine(const std::string &line, DmaInfo &info);
};
}  // namespace system_monitor
