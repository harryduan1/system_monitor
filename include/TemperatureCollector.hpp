#include "Collector.h"
#include "ProcReader.h"

namespace system_monitor {

constexpr int MAX_TEMP_SENSORS = 9;

struct TemperatureInfo {
    float aoss_temp1 = 0.0f;  // 摄氏度
    float aoss_temp2 = 0.0f;
    float ddr_temp = 0.0f;
    float q6hvx_temp = 0.0f;
    float mpss_temp = 0.0f;
    float wlan_temp = 0.0f;
    float camera_temp = 0.0f;
    float video_temp = 0.0f;
    float npu_temp = 0.0f;

#if ENABLE_DEBUG_PRINTF
    friend std::ostream& operator<<(std::ostream& os, const TemperatureInfo& tempInfo) {
        os << "aoss_temp1: " << tempInfo.aoss_temp1 << "aoss_temp2: " << tempInfo.aoss_temp2
           << "ddr_temp: " << tempInfo.ddr_temp << "q6hvx_temp: " << tempInfo.q6hvx_temp
           << "mpss_temp: " << tempInfo.mpss_temp << "wlan_temp: " << tempInfo.wlan_temp
           << "camera_temp: " << tempInfo.camera_temp << "video_temp: " << tempInfo.video_temp
           << "npu_temp: " << tempInfo.npu_temp;
        return os;
    }
#endif
};

class TemperatureCollector : public Collector {
   public:
    int interval_ms() const override { return 3000; }

    const char* name() const override { return "temperatureInfo"; }

    void collect() override;

    TemperatureCollector();
    ~TemperatureCollector();

   private:
    float readTemp(const int index);
    std::array<int, MAX_TEMP_SENSORS> zone_nums_{0, 16, 19, 20, 22, 17, 21, 18, 23};
    // std::array<float, MAX_TEMP_SENSORS> temp_vals_;
    std::array<int, MAX_TEMP_SENSORS> temp_fds_;
};

}  // namespace system_monitor
