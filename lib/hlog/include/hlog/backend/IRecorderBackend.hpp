#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace hlog {

class IRecorderBackend {
 public:
  virtual ~IRecorderBackend() = default;

  virtual void setup(const char* log_path) = 0;
  virtual uint8_t* allocateBuffer(size_t size) = 0;
  virtual void recycleBuffer(uint8_t* buffer, size_t size) = 0;

  // 新增：关闭并重新打开文件
  virtual void rotate(const char* new_log_path) = 0;

  // 新增：返回当前文件大小（init 用）
  virtual uint64_t currentFileSize() const = 0;
};

}  // namespace hlog