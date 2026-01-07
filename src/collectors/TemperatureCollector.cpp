#include "TemperatureCollector.hpp"

#include <fstream>
#include <sstream>

#include "CollectorRegistrar.hpp"

namespace system_monitor {

#if ENABLE_COLLECT_TEMP_INFO
REGISTER_COLLECTOR(TemperatureCollector);
#endif

void TemperatureCollector::collect() {
    TemperatureInfo info;

    info.aoss_temp1 = readTemp("/sys/devices/virtual/thermal/thermal_zone0/temp");
    info.aoss_temp2 = readTemp("/sys/devices/virtual/thermal/thermal_zone16/temp");
    info.ddr_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone19/temp");
    info.q6hvx_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone20/temp");
    info.mpss_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone22/temp");
    info.wlan_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone17/temp");
    info.camera_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone21/temp");
    info.video_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone18/temp");
    info.npu_temp = readTemp("/sys/devices/virtual/thermal/thermal_zone23/temp");

    HLOGI(name(),
          "TemperatureInfo aoss_temp1: {TemperatureInfo.aoss_temp1: %.2f}, aoss_temp2: {TemperatureInfo.aoss_temp2: "
          "%.2f}, ddr_temp: {TemperatureInfo.ddr_temp: %.2f}, q6hvx_temp: {TemperatureInfo.q6hvx_temp: %.2f}, "
          "mpss_temp: {TemperatureInfo.mpss_temp: %.2f}, wlan_temp: {TemperatureInfo.wlan_temp: %.2f}, camera_temp: "
          "{TemperatureInfo.camera_temp: %.2f}, video_temp: {TemperatureInfo.video_temp: %.2f}, npu_temp: "
          "{TemperatureInfo.npu_temp: %.2f",
          info.aoss_temp1, info.aoss_temp2, info.ddr_temp, info.q6hvx_temp, info.mpss_temp, info.wlan_temp,
          info.camera_temp, info.video_temp, info.npu_temp);
#if ENABLE_DEBUG_PRINTF
    std::cout << "Temperature Info:" << info << std::endl;
#endif
}

float TemperatureCollector::readTemp(const std::string &path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to open temperature file: " << path << std::endl;
        return 0.0f;
    }
    long temp_milli = 0;
    file >> temp_milli;
    return temp_milli / 1000.0f;  // 转换为摄氏度
}
}  // namespace system_monitor
