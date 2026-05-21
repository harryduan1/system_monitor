#include "DmesgCollector.hpp"
#include "CollectorRegistrar.hpp"
#include <fstream>
#include <sstream>

namespace system_monitor {

#if ENABLE_COLLECT_DMESG_INFO
REGISTER_COLLECTOR(DmesgCollector);
#endif
int DmesgCollector::interval_ms() const { return 0; }

const char* DmesgCollector::name() const { return "dmesg"; }

void DmesgCollector::collect() {
    // 打开一次即可，一直复用 fd
    if (fd_ < 0) {
        fd_ = open("/dev/kmsg", O_RDONLY | O_NONBLOCK);
        if (fd_ < 0) {
            perror("open /dev/kmsg");
            return;
        }

        // 首次读取前跳到日志末尾，不读取历史日志
        // lseek(fd_, 0, SEEK_END);
    }

    char buf[4096];
    while (true) {
        ssize_t n = read(fd_, buf, sizeof(buf) - 1);
        if (n <= 0) break;     // 没有增量数据
        
        buf[n] = '\0';
        parseKmsgLine(std::string(buf));
    }
}

void DmesgCollector::parseKmsgLine(const std::string& line) {
    // 查找 header 与 message 的分隔点
    size_t pos = line.find(';');
    if (pos == std::string::npos) return;

    std::string header = line.substr(0, pos);
    std::string message = line.substr(pos + 1);

    // header: level,seq,timestamp,flags
    // 示例: "6,123,4567890,-"

    std::istringstream iss(header);
    std::string part;

    int level = 0;
    long long seq = 0;
    long long timestamp = 0;

    // 解析 level
    if (!std::getline(iss, part, ',')) return;
    level = std::stoi(part);

    // 解析 sequence
    if (!std::getline(iss, part, ',')) return;
    seq = std::stoll(part);

    // 解析 timestamp
    if (!std::getline(iss, part, ',')) return;
    timestamp = std::stoll(part);

    // flags 用不到，可以忽略（再getline一次）
    std::getline(iss, part, ',');
#if ENABLE_DEBUG_PRINTF
    printf("[KMSG level=%d seq=%lld time=%lld] %s",
           level, seq, timestamp, message.c_str());
#endif
}
}  // namespace system_monitor
