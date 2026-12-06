// go：语言层插件，注册 Go 语言、Go 构建、gopls、go test 与 Delve。
//
// 与 cpp-base / clang-core 的做法一致：语法高亮、格式化、诊断解析等细节由宿主
// 根据清单里的 contributes 读取；运行时只登记宿主需要按 id 查找的提供者。
// 命令行构造与项目识别的纯函数在 GoSpec.h。
#include "GoSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"go"};
    const char* const syntaxHighlighters[] = {"go"};
    const char* const compilers[] = {"gc", "go"};
    const char* const toolchain[] = {"go", "gofmt", "gopls", "dlv", "goimports"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "projectBackends", "go-modules") != 0) {
        return 4;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "buildSystems", "go") != 0) {
        return 5;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "gopls") != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "gopls") != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "formatters", "gofmt") != 0) {
        return 8;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", "go") != 0) {
        return 9;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testFramework", "go-test") != 0) {
        return 10;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testExplorer", "go-test") != 0) {
        return 11;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "debuggers", "delve") != 0) {
        return 12;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
