#include "TemperatureCollector.hpp"

#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <cerrno>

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

float TemperatureCollector::readTemp(const char* path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        std::cerr << "Failed to open temperature file: " << path 
                  << ", error: " << strerror(errno) << std::endl;
        return 0.0f;
    }
    
    char buffer[32] = {0};
    ssize_t bytes_read = read(fd, buffer, sizeof(buffer) - 1);
    
    close(fd);
    
    if (bytes_read <= 0) {
        std::cerr << "Failed to read temperature from: " << path << std::endl;
        return 0.0f;
    }
    
    buffer[bytes_read] = '\0';  // 确保字符串终止
    
    // 解析整数（更快的atoi替代方案）
    char* endptr = nullptr;
    long temp_milli = strtol(buffer, &endptr, 10);
    
    if (endptr == buffer || *endptr != '\n' && *endptr != '\0') {
        std::cerr << "Invalid temperature format in: " << path << std::endl;
        return 0.0f;
    }
    
    return temp_milli / 1000.0f;
}
}  // namespace system_monitor
