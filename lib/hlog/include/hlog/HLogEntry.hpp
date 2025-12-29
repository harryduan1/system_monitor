#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace hlog {

#define HLOG_MAGIC 0x676f4c68  // "hLog"

enum EntryTypeId {
  ENTRY_TYPE_ID_MODULE_INIT = 0,
  ENTRY_TYPE_ID_TIME_SYNCHRONIZATION = 1,
  ENTRY_TYPE_ID_META = 2,

  ENTRY_TYPE_ID_RESERVED = 16,
  ENTRY_TYPE_ID_MAGIC_NUMBER = 0x676f4c68,  // "hLog"
  ENTRY_TYPE_ID_UNASSIGNED = UINT32_MAX
};

struct EntryHeader {
  uint32_t type_id;
  uint32_t size;
  uint64_t monotonic_raw_timestamp_ms;
};

}  // namespace hlog

#include "entry_payload/EntryMetaPayload.hpp"
#include "entry_payload/MagicNumberPayload.hpp"
#include "entry_payload/ModuleInitPayload.hpp"
#include "entry_payload/TimeSyncPayload.hpp"