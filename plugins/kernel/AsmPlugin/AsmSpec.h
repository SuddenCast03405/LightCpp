// Asm 插件里可独立验证的纯函数：项目识别、架构归一与运行期探测、
// 汇编器选择与目标文件产出命令。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::assembly {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

/// 只支持 x86 系与 Arm 系；unknown 表示无法识别，同样按“不提供汇编支持”处理。
enum class Architecture { unknown, x86, x86_64, arm, arm64 };

struct ProjectInfo {
    bool isAsmProject = false;
    bool hasGnuSources = false;   // .s / .S：GNU as 语法
    bool hasMasmSources = false;  // .asm：MASM 语法
    std::string root;
    std::string file;
};

struct AssemblePlan {
    bool supported = false;
    Command command;
    /// supported 为 false 时说明原因（非 x86/Arm，或该工具链不支持该架构）。
    std::string reason;
};

/// 把 "x86_64" / "amd64" / "aarch64" / "armv7-a" 等写法归一。
Architecture architectureFromName(const std::string& name);

/// 从目标三元组（如 x86_64-w64-mingw32、aarch64-linux-gnu）里取架构。
Architecture architectureFromTriple(const std::string& triple);

std::string architectureName(Architecture architecture);

/// 非 x86 / Arm 架构不提供汇编高亮与编译。
bool isSupported(Architecture architecture);

/// 运行期探测宿主架构（编译器预定义宏），用于落实“非 x86/Arm 不提供汇编支持”。
Architecture hostArchitecture();

/// .asm 走 MASM 语法，.s / .S 走 GNU as 语法。
bool isMasmFile(const std::string& file);

/// 识别目录下的 .asm / .s / .S 文件，优先返回 .asm。
ProjectInfo detectProject(const std::string& directory);

/// 默认目标文件名：<stem>.o；MSVC 风格为 <stem>.obj。
std::string objectFile(const std::string& file, bool msvcStyle);

/// 汇编器可执行文件；toolchain: gcc / clang / msvc / nasm / auto（默认）。
/// 该工具链不支持目标架构时返回空字符串。
std::string assemblerProgram(const std::string& toolchain, Architecture architecture);

/// 汇编单个源文件并产出目标文件。output 为空时按源文件名推导。
AssemblePlan planCompile(const std::string& toolchain, Architecture architecture,
                         const std::string& file, const std::string& output,
                         const std::string& extraArgs);

}  // namespace lightcpp::assembly
