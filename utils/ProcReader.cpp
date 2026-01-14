#include "ProcReader.h"

bool read_file_value(const char* path, long& out) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        std::cerr << "Failed to open temperature file: " << path 
                << ", error: " << strerror(errno) << std::endl;
        return false;
    }

    char buffer[32] = {0};
    ssize_t bytes_read = read(fd, buffer, sizeof(buffer) - 1);

    close(fd);
    
    if (bytes_read <= 0) {
        std::cerr << "Failed to read file, path = " << path << std::endl;
        return false;
    }
    
    buffer[bytes_read] = '\0';  // 确保字符串终止
    
    // 解析整数
    char* endptr = nullptr;
    out = strtol(buffer, &endptr, 10);
    
    if (endptr == buffer || (*endptr != '\n' && *endptr != '\0' && *endptr != '\r')) {
        std::cerr << "Invalid format, path = " << path << std::endl;
        return false;
    }
    return true;
}