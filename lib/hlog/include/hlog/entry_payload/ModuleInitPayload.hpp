#pragma once

#include <string>

#include "BasePayload.hpp"

namespace hlog {

class ModuleInitPayload : public BaseEntryPayload {
 public:
  ModuleInitPayload(const char* module_name) : module_name_(module_name) {}

  size_t getEntryDataSize() const override { return module_name_.size(); }

  void recordTo(Recorder* recorder) const override;

 private:
  std::string module_name_;
};

}  // namespace hlog