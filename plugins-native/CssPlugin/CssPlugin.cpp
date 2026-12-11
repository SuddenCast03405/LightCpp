// css：语言层插件，注册 CSS / SCSS / Less、Sass / Less / PostCSS、Stylelint 与 CSS 语言服务。
#include "CssSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"css", "scss", "less"};
    const char* const syntaxHighlighters[] = {"css", "scss", "less"};
    const char* const compilers[] = {"sass", "lessc", "postcss", "stylelint"};
    const char* const formatters[] = {"prettier-css"};
    const char* const diagnostics[] = {"css"};
    const char* const toolchain[] = {"node", "sass", "lessc", "postcss", "stylelint",
                                     "prettier", "vscode-css-language-server"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "buildSystems", "css") != 0) {
        return 4;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "formatters", formatters) != 0) {
        return 5;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", diagnostics) != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "vscode-css-language-server") != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "vscode-css-language-server") != 0) {
        return 8;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
