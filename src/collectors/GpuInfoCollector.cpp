// #include "Collector.h"
// #include "../utils/ProcReader.h"
// #include "hlog.h"

// class GpuInfoCollector : public Collector {
// public:
//     int interval_ms() const override {
//         return 5000;
//     }

//     const char* name() const override {
//         return "gpuinfo";
//     }

//     void collect() override {
//         std::string freq, busy;
//         read_file("/sys/class/kgsl/kgsl-3d0/gpuclk", freq);
//         read_file("/sys/class/kgsl/kgsl-3d0/gpubusy", busy);

//         std::cout << "[gpu] freq=" << freq << " busy=" << busy;
//     }
// };
