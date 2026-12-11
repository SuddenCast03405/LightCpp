// zig：语言层插件，注册 Zig 语言、项目构建、zls 与 zig test。
//
// 与 cpp-base / clang-core 的做法一致：语法高亮、格式化、诊断解析等细节由宿主
// 根据清单里的 contributes 读取；运行时只登记宿主需要按 id 查找的提供者。
// 命令行构造与项目识别的纯函数在 ZigSpec.h。
#include "ZigSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"zig"};
    const char* const syntaxHighlighters[] = {"zig"};
    const char* const compilers[] = {"zig"};
    const char* const toolchain[] = {"zig", "zls"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "projectBackends", "zig") != 0) {
        return 4;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "buildSystems", "zig") != 0) {
        return 5;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "zls") != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "zls") != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "formatters", "zig-fmt") != 0) {
        return 8;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", "zig") != 0) {
        return 9;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testFramework", "zig-test") != 0) {
        return 10;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testExplorer", "zig-test") != 0) {
        return 11;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
