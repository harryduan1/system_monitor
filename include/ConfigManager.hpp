#pragma once

#include "SystemMonitorConfig.hpp"
#include "json.hpp"
#include "HLog.hpp"

namespace system_monitor {

using json = nlohmann::json;

class ConfigManager {
public:
    static ConfigManager* GetInstance();

    bool init();

    bool is_valid() const { return config_loaded_; }

    const SystemMonitorConfig& get_config() const { return config_; }

private:
    ConfigManager()                                = default;
    ~ConfigManager()                               = default;
    ConfigManager(const ConfigManager&)            = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    bool load_config();
    bool write_default_config();
    bool parse_config(const json& root);
    bool check_and_fix_version(const json& root);

    void to_json(json& root, const SystemMonitorConfig& cfg);
    void from_json(const json& root, SystemMonitorConfig& cfg);

    SystemMonitorConfig config_;
    bool                config_loaded_ = false;
};

}  // namespace system_monitor
