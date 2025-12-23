// #include "Collector.h"
// #include "ProcReader.h"

// class MemInfoCollector : public Collector {
// public:
//     int interval_ms() const override {
//         return 2000;
//     }

//     const char* name() const override {
//         return "meminfo";
//     }

//     void collect() override {
//         std::string data;
//         if (read_file("/proc/meminfo", data)) {
//             std::cout << "[meminfo]\n" << data;
//         }
//     }
// };
