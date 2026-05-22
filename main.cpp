#include "ConfigManager.hpp"
#include "HLog.hpp"
#include "framework/Engine.h"
#include "libets.hpp"

using namespace system_monitor;

#undef LOG_TAG
#define LOG_TAG "system_monitor"

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    hlog::init(LOG_TAG, hlog::INFO);

    ConfigManager::GetInstance()->init();

    zz::ets::ETSConfig ets_cfg;
    if (zz::ets::ETS::Instance().Init(ets_cfg) == 0) {
        zz::ets::ETS::Instance().RegisterModule("system_monitor");
    }

    Engine::Instance()->init();
    Engine::Instance()->run();
    return 0;
}
