// yaml：语言层插件，注册 YAML、yamllint / yq 与 yaml-language-server。
#include "YamlSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"yaml"};
    const char* const syntaxHighlighters[] = {"yaml"};
    const char* const compilers[] = {"yamllint", "yq", "prettier-yaml-compiler"};
    const char* const formatters[] = {"prettier-yaml"};
    const char* const diagnostics[] = {"yaml"};
    const char* const toolchain[] = {"node", "npx", "prettier", "yamllint", "yq",
                                     "yaml-language-server"};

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
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "yaml-language-server") != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "yaml-language-server") != 0) {
        return 7;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
