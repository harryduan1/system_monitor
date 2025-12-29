#pragma once

#include <cstddef>
#include <cstdint>

namespace hlog {

class Recorder;

struct BaseEntryPayload {
 private:
  virtual size_t getEntryDataSize() const = 0;
  virtual void recordTo(Recorder* recorder) const = 0;
};

}  // namespace hlog