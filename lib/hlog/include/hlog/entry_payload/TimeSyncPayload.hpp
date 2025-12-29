#pragma once

#include "hlog/entry_payload/BasePayload.hpp"

namespace hlog {

struct TimeSyncPayload : public BaseEntryPayload {
  uint32_t sync_source_id;
  int32_t new_timezone_offset_s;
  uint64_t new_utc_walltime_timestamp_ms;

  TimeSyncPayload(uint32_t source_id);
  size_t getEntryDataSize() const override;
  void recordTo(Recorder* recorder) const override;
};

}  // namespace hlog