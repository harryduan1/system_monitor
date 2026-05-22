#include "collectors/TemperatureCollector.h"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

#include "HLog.hpp"
#include "framework/Register.h"

namespace system_monitor {

#if ENABLE_COLLECT_TEMP_INFO
REGISTER_COLLECTOR(TemperatureCollector);
#endif

TemperatureCollector::TemperatureCollector() {
    for (int i = 0; i < kMaxTempSensors; i++) {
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
    for (int i = 0; i < kMaxTempSensors; i++) {
        if (temp_fds_[i] >= 0) close(temp_fds_[i]);
    }
}

float TemperatureCollector::readTemp(int index) {
    int fd = temp_fds_[index];
    if (fd < 0) return 0.0f;

    if (lseek(fd, 0, SEEK_SET) == (off_t)-1) return 0.0f;

    char    buffer[32] = {0};
    ssize_t bytes_read = read(fd, buffer, sizeof(buffer) - 1);
    if (bytes_read <= 0) return 0.0f;

    buffer[bytes_read] = '\0';  // 确保字符串终止
    // 解析整数
    char* endptr = nullptr;
    long  temp_milli = strtol(buffer, &endptr, 10);
    if (endptr == buffer || (*endptr != '\n' && *endptr != '\0' && *endptr != '\r')) {
        return 0.0f;
    }
    return temp_milli / 1000.0f;
}

bool TemperatureCollector::collect(Sample& out) {
    cur_.aoss_temp1  = readTemp(0);
    cur_.aoss_temp2  = readTemp(1);
    cur_.ddr_temp    = readTemp(2);
    cur_.q6hvx_temp  = readTemp(3);
    cur_.mpss_temp   = readTemp(4);
    cur_.wlan_temp   = readTemp(5);
    cur_.camera_temp = readTemp(6);
    cur_.video_temp  = readTemp(7);
    cur_.npu_temp    = readTemp(8);

    HLOGI(name(),
          "TemperatureInfo aoss_temp1: {TemperatureInfo.aoss_temp1: %.2f}, aoss_temp2: {TemperatureInfo.aoss_temp2: "
          "%.2f}, ddr_temp: {TemperatureInfo.ddr_temp: %.2f}, q6hvx_temp: {TemperatureInfo.q6hvx_temp: %.2f}, "
          "mpss_temp: {TemperatureInfo.mpss_temp: %.2f}, wlan_temp: {TemperatureInfo.wlan_temp: %.2f}, camera_temp: "
          "{TemperatureInfo.camera_temp: %.2f}, video_temp: {TemperatureInfo.video_temp: %.2f}, npu_temp: "
          "{TemperatureInfo.npu_temp: %.2f",
          cur_.aoss_temp1, cur_.aoss_temp2, cur_.ddr_temp, cur_.q6hvx_temp, cur_.mpss_temp, cur_.wlan_temp,
          cur_.camera_temp, cur_.video_temp, cur_.npu_temp);

    out = {kTemp, 0, &cur_};
    return true;
}

}  // namespace system_monitor
