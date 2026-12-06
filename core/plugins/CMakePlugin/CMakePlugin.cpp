// cmake 插件入口：注册 buildSystems、cmake 语言与项目后端；
// 行为由 BuildSystemCore 提供的描述决定。
#include "BuildSystemFactory.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const systems[] = {LIGHTC_PLUGIN_ID};
    if (registerList(api, LIGHTC_PLUGIN_ID, "buildSystems", systems) != 0) {
        return 1;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languages", "cmake") != 0) {
        return 2;
    }
    return registerOne(api, LIGHTC_PLUGIN_ID, "projectBackends", "cmake");
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
