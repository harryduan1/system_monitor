#pragma once

#include <array>
#include <cassert>
#include <cstdio>
#include <limits>
#include <stdexcept>

#include "ArgumentAnalyzer.hpp"
#include "FormatAnalyzer.hpp"
#include "HLogEntry.hpp"
#include "Recorder.hpp"

#if defined(__GNUC__)
#define PRINTF_LIKE(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define PRINTF_LIKE(fmt, args)
#endif

namespace hlog {

void init(const char* module_name, const int level);
void init(const char* module_name, const int level, const char* log_path);
void setLogLevel(const hlog::LogLevel logLevel);
void timeSynced(int source_id);
void setLogLevel(const int level);
int getLogLevel();

extern Recorder default_recorder_;

/**
 * Stores a single printf argument into a buffer and bumps the buffer pointer.
 *
 * Non-string types are stored (full-width) and string types are stored
 * with a uint32_t header describing the string length in bytes followed
 * by the string itself with no NULL terminator.
 *
 * Note: This is the non-string specialization of the function
 * (hence the std::enable_if below), so it contains extra
 * parameters that are unused.
 *
 * \tparam T
 *      Type to store (automatically deduced)
 *
 * \param[in/out] storage
 *      Buffer to store the argument into
 * \param arg
 *      Argument to store
 * \param paramType
 *      Type information deduced from the format string about this
 *      argument (unused here)
 * \param stringSize
 *      Stores the byte length of the argument, if it is a string (unused here)
 */
template <typename T>
inline typename std::enable_if<!std::is_same<T, const wchar_t*>::value && !std::is_same<T, const char*>::value &&
                                   !std::is_same<T, wchar_t*>::value && !std::is_same<T, char*>::value &&
                                   !std::is_same<T, uint8_t*>::value,
                               void>::type
store_argument(char** storage, Recorder& recorder, T arg, ParamType paramType, size_t stringSize) {
  recorder.writeToEntryData((uint8_t**)storage, (uint8_t*)&arg, sizeof(T));
}

// string specialization of the above
template <typename T>
inline typename std::enable_if<std::is_same<T, const wchar_t*>::value || std::is_same<T, const char*>::value ||
                                   std::is_same<T, wchar_t*>::value || std::is_same<T, char*>::value,
                               void>::type
store_argument(char** storage, Recorder& recorder, T arg, const ParamType paramType, const size_t stringSize) {
  // If the printf style format string's specifier says the arg is not
  // a string, we save it as a pointer instead
  if (paramType <= ParamType::NON_STRING) {
    store_argument<const void*>(storage, recorder, static_cast<const void*>(arg), paramType, stringSize);
    return;
  }

  // Since we've already paid the cost to find the string length earlier,
  // might as well save it in the stream so that the compression function
  // can later avoid another strlen/wsclen invocation.
  if (stringSize > std::numeric_limits<uint32_t>::max()) {
    throw std::invalid_argument("Strings larger than std::numeric_limits<uint32_t>::max() are unsupported");
  }
  if (paramType == ParamType::STRING) {
  }
  auto size = static_cast<uint32_t>(stringSize);
  recorder.writeToEntryData((uint8_t**)storage, (uint8_t*)&size, sizeof(uint32_t));

#ifdef ENABLE_DEBUG_PRINTING
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpointer-arith"
#pragma GCC diagnostic ignored "-Wformat"
  if (sizeof(typename std::remove_pointer<T>::type) == 1) {
    printf("\tRString[%p-%u]= %s\r\n", *buffer, size, arg);
  } else {
    printf("\tRWString[%p-%u]= %ls\r\n", *buffer, size, arg);
  }
#pragma GCC diagnostic pop
#endif

  recorder.writeToEntryData((uint8_t**)storage, (uint8_t*)arg, stringSize);
  return;
}

/**
 * Given a variable number of arguments to a NANO_LOG (i.e. printf-like)
 * statement, recursively unpack the arguments, store them to a buffer, and
 * bump the buffer pointer.
 *
 * \tparam argNum
 *      Internal counter indicating which parameter we're storing
 *      (aka the recursion depth).
 * \tparam N
 *      Size of the isArgString array (automatically deduced)
 * \tparam M
 *      Size of the stringSizes array (automatically deduced)
 * \tparam T1
 *      Type of the Head of the remaining variable number of arguments (deduced)
 * \tparam Ts
 *      Type of the Rest of the remaining variable number of arguments (deduced)
 *
 * \param paramTypes
 *      Type information deduced from the printf format string about the
 *      n-th argument to be processed.
 * \param[in/out] stringBytes
 *      Stores the byte length of the n-th argument, if it is a string
 *      (if not, it is undefined).
 * \param[in/out] storage
 *      Buffer to store the arguments to
 * \param head
 *      Head of the remaining number of variable arguments
 * \param rest
 *      Rest of the remaining variable number of arguments
 */
template <int argNum = 0, unsigned long N, int M, typename T1, typename... Ts>
inline void store_arguments(const std::array<ParamType, N>& paramTypes, size_t (&stringBytes)[M], char** storage,
                            Recorder& recorder, T1 head, Ts... rest) {
  // Peel off one argument to store, and then recursively process rest
  store_argument(storage, recorder, head, paramTypes[argNum], stringBytes[argNum]);
  store_arguments<argNum + 1>(paramTypes, stringBytes, storage, recorder, rest...);
}

/**
 * Specialization of store_arguments that processes no arguments, i.e. this
 * is the end of the head/rest recursion. See above for full documentation.
 */
template <int argNum = 0, unsigned long N, int M>
inline void store_arguments(const std::array<ParamType, N>&, size_t (&stringSizes)[M], char**, Recorder& recorder) {
  // No arguments, do nothing.
}

template <long unsigned int N, long unsigned int M, typename... ArgTs>
inline void record(Recorder& recorder, uint32_t& recordTypeId, const int logLevel, const char* filename,
                   const int linenum, const char* tags, const std::array<hlog::ParamType, N>& paramTypes,
                   const char (&format)[M], ArgTs... args) {
  if (logLevel < recorder.getLogLevel()) {
    return;
  }
  if (recordTypeId == EntryTypeId::ENTRY_TYPE_ID_UNASSIGNED) {
    auto argInfos = hlog::analyzeLogArgs(args...);
    EntryMetaPayload entryMeta(recorder.assignNewEntryTypeId(recordTypeId), logLevel, filename, linenum, tags, format,
                               sizeof...(args), paramTypes.data(), argInfos.size(), argInfos.data());
    recorder.registerEntryMeta(entryMeta);
  }

  uint64_t previousPrecision = -1;
  size_t stringSizes[N + 1] = {};  // HACK: Zero length arrays are not allowed
  size_t entry_data_size = getArgSizes(paramTypes, previousPrecision, stringSizes, args...);

  uint8_t* entry_data_ptr = recorder.allocateBufferForEntry(recordTypeId, entry_data_size);

  store_arguments(paramTypes, stringSizes, (char**)&entry_data_ptr, recorder, args...);

  recorder.recycleEntryBuffer(&entry_data_ptr, entry_data_size);
}

inline void record_data(Recorder& recorder, uint32_t& recordTypeId, const int logLevel, const char* filename,
                        const int linenum, const char* tags, const uint32_t data_size, const uint8_t* data) {
  if (logLevel < recorder.getLogLevel()) {
    return;
  }

  if (recordTypeId == EntryTypeId::ENTRY_TYPE_ID_UNASSIGNED) {
    static constexpr std::array<hlog::ParamType, 1> paramTypes = {hlog::ParamType::BUFFER};
    static constexpr std::array<hlog::ArgumentInfo, 1> argumentInfos = {
        hlog::ArgumentInfo(1, ArgumentType::ARGUMENT_TYPE_POINTER)};
    EntryMetaPayload entryMeta(recorder.assignNewEntryTypeId(recordTypeId), logLevel, filename, linenum, tags, "", 1,
                               paramTypes.data(), 1, argumentInfos.data());
    recorder.registerEntryMeta(entryMeta);
  }

  size_t entry_data_size = data_size;
  uint8_t* entry_data_ptr = recorder.allocateBufferForEntry(recordTypeId, entry_data_size);
  recorder.writeToEntryData(&entry_data_ptr, data, data_size);
  recorder.recycleEntryBuffer(&entry_data_ptr, entry_data_size);
}

/**
 * @brief 默认日志版本的 log
 *
 * @tparam M
 * @tparam ArgTs
 * @param recordTypeId
 * @param logLevel
 * @param filename
 * @param linenum
 * @param tags
 * @param args
 */
template <long unsigned int N, long unsigned int M, typename... ArgTs>
inline void record(uint32_t& recordTypeId, const int logLevel, const char* filename, const int linenum,
                   const char* tags, const std::array<hlog::ParamType, N>& paramTypes, const char (&format)[M],
                   ArgTs... args  // 可变参数列表
) {
  record(default_recorder_, recordTypeId, logLevel, filename, linenum, tags, paramTypes, format, args...);
}

inline void record_data(uint32_t& recordTypeId, const int logLevel, const char* filename, const int linenum,
                        const char* tags, const uint32_t data_size, const uint8_t* data) {
  record_data(default_recorder_, recordTypeId, logLevel, filename, linenum, tags, data_size, data);
}

#ifdef ENABLE_HLOG_FORMAT_CHECK
static void PRINTF_LIKE(1, 2) FORMAT_CHECK(const char*, ...) {}
#else
static void FORMAT_CHECK(const char*, ...) {}
#endif

#define HLOG_RECORD(level, tags, format, ...)                                                                          \
  do {                                                                                                                 \
    constexpr int numParams = hlog::countFmtParams(format);                                                            \
                                                                                                                       \
    static constexpr std::array<hlog::ParamType, numParams> paramTypes = hlog::analyzeFormatString<numParams>(format); \
    static uint32_t recordTypeId = hlog::ENTRY_TYPE_ID_UNASSIGNED;                                                     \
                                                                                                                       \
    if (false) {                                                                                                       \
      hlog::FORMAT_CHECK(format, ##__VA_ARGS__);                                                                       \
    }                                                                                                                  \
    hlog::record(recordTypeId, level, __FILE__, __LINE__, tags, paramTypes, format, ##__VA_ARGS__);                    \
  } while (0)

#define HLOG_RECORD_BINARY(level, tags, len, data)                                               \
  do {                                                                                           \
    static uint32_t recordTypeId = hlog::ENTRY_TYPE_ID_UNASSIGNED;                               \
    hlog::record_data(recordTypeId, level, __FILE__, __LINE__, tags, len, (const uint8_t*)data); \
  } while (0)

}  // namespace hlog

#define HLOG_NOTAG(level, format, ...) HLOG_RECORD(level, nullptr, format, ##__VA_ARGS__)
#define HLOGD_NOTAG(format, ...) HLOG_RECORD(hlog::DEBUG, nullptr, format, ##__VA_ARGS__)
#define HLOGI_NOTAG(format, ...) HLOG_RECORD(hlog::INFO, nullptr, format, ##__VA_ARGS__)
#define HLOGW_NOTAG(format, ...) HLOG_RECORD(hlog::WARN, nullptr, format, ##__VA_ARGS__)
#define HLOGE_NOTAG(format, ...) HLOG_RECORD(hlog::ERROR, nullptr, format, ##__VA_ARGS__)
#define HLOGF_NOTAG(format, ...) HLOG_RECORD(hlog::FATAL, nullptr, format, ##__VA_ARGS__)

#define HLOG(level, tags, format, ...) HLOG_RECORD(level, tags, format, ##__VA_ARGS__)
#define HLOGD(tags, format, ...) HLOG_RECORD(hlog::DEBUG, tags, format, ##__VA_ARGS__)
#define HLOGI(tags, format, ...) HLOG_RECORD(hlog::INFO, tags, format, ##__VA_ARGS__)
#define HLOGW(tags, format, ...) HLOG_RECORD(hlog::WARN, tags, format, ##__VA_ARGS__)
#define HLOGE(tags, format, ...) HLOG_RECORD(hlog::ERROR, tags, format, ##__VA_ARGS__)
#define HLOGF(tags, format, ...) HLOG_RECORD(hlog::FATAL, tags, format, ##__VA_ARGS__)

#define HBINLOG(level, tags, len, data) HLOG_RECORD_BINARY(level, tags, len, data)
#define HBINLOGD(tags, len, data) HLOG_RECORD_BINARY(hlog::DEBUG, tags, len, data)
#define HBINLOGI(tags, len, data) HLOG_RECORD_BINARY(hlog::INFO, tags, len, data)
#define HBINLOGW(tags, len, data) HLOG_RECORD_BINARY(hlog::WARN, tags, len, data)
#define HBINLOGE(tags, len, data) HLOG_RECORD_BINARY(hlog::ERROR, tags, len, data)
#define HBINLOGF(tags, len, data) HLOG_RECORD_BINARY(hlog::FATAL, tags, len, data)
