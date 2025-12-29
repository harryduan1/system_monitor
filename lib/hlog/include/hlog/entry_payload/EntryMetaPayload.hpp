#pragma once

#include <cstring>
#include <iostream>

#include "hlog/HLogFormat.hpp"
#include "hlog/entry_payload/BasePayload.hpp"
namespace hlog {

class EntryMetaPayload : public BaseEntryPayload {
 public:
 public:
  constexpr EntryMetaPayload(const uint32_t type_id, const int level, const char *filename, const int linenum,
                             const char *tags, const char *format, const uint8_t numParams, const ParamType *paramTypes,
                             const uint8_t numArgs, const ArgumentInfo *argumentInfos)
      : type_id_(type_id),
        level(level),
        filename(filename),
        linenum(linenum),
        tags(tags == nullptr ? "" : tags),
        format(format),
        numParams(numParams),
        paramTypes(paramTypes),
        argumentInfos(argumentInfos),
        numArgs(numArgs) {}

  const uint32_t type_id_;
  const uint8_t level;
  const char *filename;
  const int32_t linenum;
  const char *tags;
  const char *format;
  const uint8_t numParams;
  const ParamType *paramTypes;
  const ArgumentInfo *argumentInfos;
  const uint8_t numArgs;

  size_t getEntryDataSize() const override {
    return sizeof(level) + sizeof(linenum) + strlen(filename) + 1 + ((tags == nullptr) ? 1 : (strlen(tags) + 1)) +
           strlen(format) + 1 + sizeof(numParams) + sizeof(numArgs) + numParams * sizeof(ParamType) +
           numArgs * sizeof(ArgumentInfo);
  }

  void recordTo(Recorder *recorder) const override;
};

}  // namespace hlog