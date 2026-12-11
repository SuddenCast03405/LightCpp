// ini：语言层插件，注册 INI / Properties / EditorConfig、内置格式化与结构校验。
#include "IniSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"ini", "properties", "editorconfig"};
    const char* const syntaxHighlighters[] = {"ini", "properties", "editorconfig"};
    const char* const compilers[] = {"ini-parser", "editorconfig-checker"};
    const char* const formatters[] = {"ini-format"};
    const char* const diagnostics[] = {"ini"};
    const char* const toolchain[] = {"editorconfig-checker", "ini-language-server"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "formatters", formatters) != 0) {
        return 4;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", diagnostics) != 0) {
        return 5;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "ini-language-server") != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "ini-language-server") != 0) {
        return 7;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
