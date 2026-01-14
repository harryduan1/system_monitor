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

TemperatureCollector::TemperatureCollector() {
    for (int i = 0; i < MAX_TEMP_SENSORS; i++) {
        char path[256];
        snprintf(path, sizeof(path), "/sys/devices/virtual/thermal/thermal_zone%d/temp", i);
        int fd = open(path, O_RDONLY);
        if (fd < 0) {
            std::cerr << "Failed to open temperature file: " << path 
                    << ", error: " << strerror(errno) << std::endl;
        }
        temp_fds_[i] = fd;
    }
}

TemperatureCollector::~TemperatureCollector() {
    for (int i = 0; i < MAX_TEMP_SENSORS; i++) {
        if (temp_fds_[i] >= 0) {
            close(temp_fds_[i]);
        }
    }
}

void TemperatureCollector::collect() {
    TemperatureInfo info;

    info.aoss_temp1 = readTemp(0);
    info.aoss_temp2 = readTemp(1);
    info.ddr_temp = readTemp(2);
    info.q6hvx_temp = readTemp(3);
    info.mpss_temp = readTemp(4);
    info.wlan_temp = readTemp(5);
    info.camera_temp = readTemp(6);
    info.video_temp = readTemp(7);
    info.npu_temp = readTemp(8);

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

float TemperatureCollector::readTemp(const int index) {
    int fd = temp_fds_[index];
    if (fd < 0) {
        std::cerr << "Invalid temperature file descriptor, index = " << index << std::endl;
        return 0.0f;
    }
    
    if (lseek(fd, 0, SEEK_SET) == (off_t)-1) {
        std::cerr << "lseek failed, index = " << index << std::endl;
        return 0.0f;
    }

    char buffer[32] = {0};
    ssize_t bytes_read = read(fd, buffer, sizeof(buffer) - 1);
    
    if (bytes_read <= 0) {
        std::cerr << "Failed to read temperature file, index = " << index << std::endl;
        return 0.0f;
    }
    
    buffer[bytes_read] = '\0';  // 确保字符串终止
    
    // 解析整数
    char* endptr = nullptr;
    long temp_milli = strtol(buffer, &endptr, 10);
    
    if (endptr == buffer || (*endptr != '\n' && *endptr != '\0' && *endptr != '\r')) {
        std::cerr << "Invalid temperature format, index = " << index << std::endl;
        return 0.0f;
    }
    
    return temp_milli / 1000.0f;
}
}  // namespace system_monitor
