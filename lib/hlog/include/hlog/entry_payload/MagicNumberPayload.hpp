#pragma once

#include "BasePayload.hpp"

#define HLOG_VERSION 1

namespace hlog {

class MagicNumberPayload : public BaseEntryPayload {
 public:
  uint8_t version = HLOG_VERSION;
  uint8_t flag1 = 0;

  MagicNumberPayload() {}

  size_t getEntryDataSize() const override { return sizeof(version) + sizeof(flag1); }

  void recordTo(Recorder* recorder) const override;
};

}  // namespace hlog