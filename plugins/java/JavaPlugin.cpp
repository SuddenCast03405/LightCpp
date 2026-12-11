// java：语言层插件，注册 Java 语言、Maven / Gradle / Ant 构建、jdtls、JUnit 与 JDI 调试。
//
// 与 cpp-base / clang-core 的做法一致：语法高亮、格式化、诊断解析等细节由宿主
// 根据清单里的 contributes 读取；运行时只登记宿主需要按 id 查找的提供者。
// 命令行构造与项目识别的纯函数在 JavaSpec.h。
#include "JavaSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"java"};
    const char* const syntaxHighlighters[] = {"java"};
    const char* const compilers[] = {"javac", "ecj"};
    const char* const systems[] = {"maven", "gradle", "ant"};
    const char* const toolchain[] = {"java",   "javac", "mvn",  "gradle",
                                     "ant",    "jdtls", "google-java-format", "jdb"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "projectBackends", "java") != 0) {
        return 4;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "buildSystems", systems) != 0) {
        return 5;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "lsp", "jdtls") != 0) {
        return 6;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "languageServers", "jdtls") != 0) {
        return 7;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "formatters", "google-java-format") != 0) {
        return 8;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", "java") != 0) {
        return 9;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testFramework", "junit") != 0) {
        return 10;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "testExplorer", "junit") != 0) {
        return 11;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "debuggers", "jdi") != 0) {
        return 12;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
