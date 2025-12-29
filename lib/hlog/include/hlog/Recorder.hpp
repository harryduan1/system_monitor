#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#include "ArgumentAnalyzer.hpp"
#include "HLogEntry.hpp"
#include "backend/IRecorderBackend.hpp"

namespace hlog {

enum LogLevel { UNKNOWN = 0, DEBUG = 1, INFO = 2, WARN = 3, ERROR = 4, FATAL = 5 };

class Recorder {
 public:
  using RawEntry = std::vector<uint8_t>;
  Recorder();
  ~Recorder();

 public:
  void init(const char* module_name, const int level, const char* log_path);
  void setLogLevel(const int level);
  int getLogLevel();
  void timeSynced(int source_id);

 public:
  void registerEntryMeta(const EntryMetaPayload& recordMeta);
  uint8_t* allocateBufferForEntry(const int32_t entry_type_id, const uint32_t entry_data_size);
  void writeToEntryData(uint8_t** entry_data_ptr, const uint8_t* data, const int size);
  void recycleEntryBuffer(uint8_t** entry_data_ptr, uint32_t total_entry_size);
  uint32_t assignNewEntryTypeId(uint32_t& type_id);
  std::vector<std::vector<uint8_t>> log_file_header_cache_;  // log file header 缓存
  std::vector<std::vector<uint8_t>> entries_buffer_;         // log entries 缓存

 private:
  void initMagicNumberHeader();
  void initTime();
  void initModule(const char* module_name);
  bool maybeRotate(uint64_t incoming_size);
  std::string makeLogFileName(const char* current_log_path);
  void rotateLogFile();
  void writeRawEntry(const uint8_t* data, size_t size);
  std::string resolveInitialLogFile(const char* log_path);

  const std::unique_ptr<IRecorderBackend> backend_;
  int log_level_;
  int next_entry_type_id_;

  uint64_t max_file_size_{50 * 1024 * 1024};
  uint64_t current_file_size_{0};
  // 缓存所有 EntryMeta，用于 rotate 后重写
  std::vector<EntryMetaPayload> entry_metas_;
  // 记录 init 阶段的固定 meta
  std::string module_name_;
  char* file_path_{nullptr};
  std::atomic<bool> rotating_{false};                // 是否处于 rotate 中
  std::mutex rotate_mutex_;                          // rotate 互斥
  std::mutex buffer_mutex_;                          // 缓存保护
  std::vector<std::vector<uint8_t>> rotate_buffer_;  // rotate 期间的日志缓存
  // rotate 期间用于暂存“正在构建”的 entry
  std::unique_ptr<std::vector<uint8_t>> rotate_pending_entry_;
};

}  // namespace hlog