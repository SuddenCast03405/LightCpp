// html：语言层插件，注册 HTML 语言、静态站点后端、html-validate 与 HTML 语言服务。
//
// 语法高亮、格式化、诊断解析等细节由宿主根据清单里的 contributes 读取；
// 运行时只登记宿主需要按 id 查找的提供者。命令行构造在 HtmlSpec.h。
#include "HtmlSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"html"};
    const char* const syntaxHighlighters[] = {"html"};
    const char* const compilers[] = {"html-validate", "prettier-html-compiler"};
    const char* const formatters[] = {"prettier-html"};
    const char* const diagnostics[] = {"html"};
    const char* const toolchain[] = {"node", "npx", "prettier", "html-validate",
                                     "vscode-html-language-server"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "projectBackends", "static-html") != 0) {
        return 4;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "buildSystems", "html") != 0) {
        return 5;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "formatters", formatters) != 0) {
        return 6;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", diagnostics) != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "vscode-html-language-server") != 0) {
        return 8;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "vscode-html-language-server") != 0) {
        return 9;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
