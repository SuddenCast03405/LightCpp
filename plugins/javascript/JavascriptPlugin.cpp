// javascript：语言层插件，注册 JavaScript、Node 包管理与构建、ESLint、测试与 js-debug。
#include "JavascriptSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"javascript"};
    const char* const syntaxHighlighters[] = {"javascript"};
    const char* const projectBackends[] = {"npm", "pnpm", "yarn", "bun"};
    const char* const buildSystems[] = {"npm", "pnpm", "yarn", "bun", "vite", "webpack", "esbuild"};
    const char* const compilers[] = {"node", "npm", "eslint", "prettier-js-compiler"};
    const char* const formatters[] = {"prettier-js", "eslint-js-fix"};
    const char* const diagnostics[] = {"javascript"};
    const char* const debuggers[] = {"js-debug"};
    const char* const toolchain[] = {"node", "npm",   "pnpm", "yarn", "bun", "npx",
                                     "eslint", "prettier", "typescript-language-server",
                                     "jest", "vitest", "mocha", "js-debug"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "projectBackends", projectBackends) != 0) {
        return 3;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "buildSystems", buildSystems) != 0) {
        return 4;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 5;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "formatters", formatters) != 0) {
        return 6;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", diagnostics) != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "typescript-language-server-js") != 0) {
        return 8;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers",
                    "typescript-language-server-js") != 0) {
        return 9;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testFramework", "jest") != 0) {
        return 10;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testExplorer", "jest") != 0) {
        return 11;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "debuggers", debuggers) != 0) {
        return 12;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
