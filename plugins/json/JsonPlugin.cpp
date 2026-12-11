// json：语言层插件，注册 JSON / JSONC / JSONL、AJV / jq 与 JSON 语言服务。
#include "JsonSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"json", "jsonc", "jsonl"};
    const char* const syntaxHighlighters[] = {"json", "jsonc", "jsonl"};
    const char* const compilers[] = {"ajv", "jq", "prettier-json-compiler"};
    const char* const formatters[] = {"prettier-json", "jq-jsonl"};
    const char* const diagnostics[] = {"json"};
    const char* const toolchain[] = {"node", "npx", "prettier", "ajv", "jq",
                                     "vscode-json-language-server"};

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
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "vscode-json-language-server") != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers",
                    "vscode-json-language-server") != 0) {
        return 7;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
