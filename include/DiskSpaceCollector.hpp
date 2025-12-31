#include "Collector.h"
#include "ProcReader.h"

namespace system_monitor {

constexpr uint32_t MIN_SPACE_LIMIT_SIZE = 51200; // 50M

// struct DiskSpaceInfo {
//     uint64_t available_bytes = 0;   // 可用空间
//     uint64_t total_bytes = 0;       // 总空间
//     bool low_space = false;         // 是否低于指定阈值
// };

class DiskSpaceCollector : public Collector {
   public:
    int interval_ms() const override { return interval_ms_; }

    const char* name() const override { return "diskSpaceInfo"; }

    void collect() override;

   private:
    int interval_ms_ = 5 * 1000; // 默认5秒

    void set_interval_ms(int interval_ms) {
        interval_ms_ = interval_ms;
    }
   
};

}  // namespace system_monitor
