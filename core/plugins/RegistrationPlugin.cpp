// 通用注册插件：用于只声明运行时贡献点、不携带额外逻辑的插件。
//
// 每个目标通过编译定义提供：
//   LIGHTC_PLUGIN_ID       清单 id
//   LIGHTC_REGISTER_TYPE   贡献点类型，例如 buildSystems / debuggers
//   LIGHTC_REGISTER_ID     贡献点 id
// 可选的第二组：
//   LIGHTC_REGISTER_TYPE2 / LIGHTC_REGISTER_ID2
//
// 这样 19 个原本缺失实现库的插件不必各自复制入口样板；需要真实行为的插件
// 仍然在自己的目录里实现 activate()。
#include "plugin_helpers.h"

#ifndef LIGHTC_REGISTER_TYPE
#error "缺少 LIGHTC_REGISTER_TYPE 编译定义"
#endif
#ifndef LIGHTC_REGISTER_ID
#error "缺少 LIGHTC_REGISTER_ID 编译定义"
#endif

namespace {

int activate(const LightCppApi* api) {
    if (lightcpp::plugin::registerOne(api, LIGHTC_PLUGIN_ID, LIGHTC_REGISTER_TYPE,
                                      LIGHTC_REGISTER_ID) != 0) {
        return 1;
    }
#ifdef LIGHTC_REGISTER_TYPE2
    if (lightcpp::plugin::registerOne(api, LIGHTC_PLUGIN_ID, LIGHTC_REGISTER_TYPE2,
                                      LIGHTC_REGISTER_ID2) != 0) {
        return 2;
    }
#endif
    return 0;
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
