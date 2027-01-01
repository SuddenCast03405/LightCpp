// asm：语言层插件，注册 x86 / Arm 汇编、GNU as / NASM / MASM 汇编器与架构约束。
#include "AsmSpec.h"
#include "plugin_helpers.h"

namespace {

int activate(const LightCppApi* api) {
    using lightcpp::plugin::registerList;
    using lightcpp::plugin::registerOne;

    const char* const languages[] = {"asm"};
    const char* const syntaxHighlighters[] = {"asm"};
    const char* const compilers[] = {"gas", "clang-asm", "nasm", "msvc-ml"};
    const char* const diagnostics[] = {"asm"};
    const char* const toolchain[] = {"gcc", "clang", "nasm", "ml", "ml64", "armasm64"};

    if (registerList(api, LIGHTC_PLUGIN_ID, "languages", languages) != 0) {
        return 1;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "syntaxHighlighters", syntaxHighlighters) != 0) {
        return 2;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "compilers", compilers) != 0) {
        return 3;
    }
    if (registerOne(api, LIGHTC_PLUGIN_ID, "buildSystems", "asm") != 0) {
        return 4;
    }
    if (registerList(api, LIGHTC_PLUGIN_ID, "diagnosticsParsers", diagnostics) != 0) {
        return 5;
    }
    return registerList(api, LIGHTC_PLUGIN_ID, "toolchain", toolchain);
}

}  // namespace

LIGHTC_PLUGIN_DEFINE(activate, nullptr)
