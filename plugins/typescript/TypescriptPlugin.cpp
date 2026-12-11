// typescript：语言层插件，注册 TypeScript、tsc / SWC、类型检查、测试与 Source Map 调试。
#include "TypescriptSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"typescript"};
    const char* const syntaxHighlighters[] = {"typescript"};
    const char* const compilers[] = {"tsc", "swc", "ts-node", "eslint-ts", "prettier-ts-compiler"};
    const char* const buildSystems[] = {"tsc", "swc", "ts-node"};
    const char* const formatters[] = {"prettier-ts", "eslint-ts-fix"};
    const char* const diagnostics[] = {"typescript"};
    const char* const debuggers[] = {"ts-debug"};
    const char* const toolchain[] = {"node", "npm",   "pnpm", "yarn", "bun",    "tsc",
                                     "ts-node", "swc", "eslint", "prettier",
                                     "typescript-language-server", "vitest", "jest", "js-debug"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "projectBackends", "ts-project") != 0) {
        return 4;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "buildSystems", buildSystems) != 0) {
        return 5;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "formatters", formatters) != 0) {
        return 6;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", diagnostics) != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "typescript-language-server-ts") != 0) {
        return 8;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers",
                    "typescript-language-server-ts") != 0) {
        return 9;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testFramework", "vitest") != 0) {
        return 10;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testExplorer", "vitest") != 0) {
        return 11;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "debuggers", debuggers) != 0) {
        return 12;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
