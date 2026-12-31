#include "AsmSpec.h"

#include <cctype>
#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::assembly {
namespace {

std::string normalize(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char ch : value) {
        if (ch == ' ' || ch == '\t') {
            continue;
        }
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

bool startsWith(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() &&
           value.compare(0, prefix.size(), prefix) == 0;
}

std::string firstWithSuffix(const std::string& directory,
                            const std::vector<std::string>& suffixes) {
    for (const std::string& suffix : suffixes) {
        const std::vector<std::string> files = fs::listFilesRecursive(directory, suffix, 3);
        if (!files.empty()) {
            return fs::join(directory, files.front());
        }
    }
    return {};
}

std::vector<std::string> splitExtra(const std::string& extraArgs) {
    std::vector<std::string> arguments;
    std::string current;
    for (char ch : extraArgs) {
        if (ch == ' ' || ch == '\t') {
            if (!current.empty()) {
                arguments.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        arguments.push_back(current);
    }
    return arguments;
}

}  // namespace

Architecture architectureFromName(const std::string& name) {
    const std::string key = normalize(name);
    if (key.empty()) {
        return Architecture::unknown;
    }
    // 先判 64 位：x86_64 / arm64 都以 32 位写法为前缀，顺序不能反过来。
    if (startsWith(key, "x86_64") || startsWith(key, "x86-64") || startsWith(key, "amd64") ||
        startsWith(key, "x64")) {
        return Architecture::x86_64;
    }
    if (startsWith(key, "aarch64") || startsWith(key, "arm64") || startsWith(key, "armv8")) {
        return Architecture::arm64;
    }
    if (startsWith(key, "x86") || startsWith(key, "i386") || startsWith(key, "i486") ||
        startsWith(key, "i586") || startsWith(key, "i686") || startsWith(key, "ia32")) {
        return Architecture::x86;
    }
    if (startsWith(key, "arm") || startsWith(key, "aarch32") || startsWith(key, "thumb")) {
        return Architecture::arm;
    }
    return Architecture::unknown;
}

Architecture architectureFromTriple(const std::string& triple) {
    std::string component;
    for (std::size_t i = 0; i <= triple.size(); ++i) {
        if (i == triple.size() || triple[i] == '-') {
            const Architecture architecture = architectureFromName(component);
            if (architecture != Architecture::unknown) {
                return architecture;
            }
            component.clear();
        } else {
            component.push_back(triple[i]);
        }
    }
    return Architecture::unknown;
}

std::string architectureName(Architecture architecture) {
    switch (architecture) {
        case Architecture::x86:
            return "x86";
        case Architecture::x86_64:
            return "x86_64";
        case Architecture::arm:
            return "arm";
        case Architecture::arm64:
            return "arm64";
        case Architecture::unknown:
            break;
    }
    return "unknown";
}

bool isSupported(Architecture architecture) {
    return architecture == Architecture::x86 || architecture == Architecture::x86_64 ||
           architecture == Architecture::arm || architecture == Architecture::arm64;
}

Architecture hostArchitecture() {
#if defined(__x86_64__) || defined(__amd64__) || defined(_M_X64) || defined(_M_AMD64)
    return Architecture::x86_64;
#elif defined(__aarch64__) || defined(_M_ARM64) || defined(__arm64__)
    return Architecture::arm64;
#elif defined(__i386__) || defined(__i686__) || defined(_M_IX86) || defined(__x86__)
    return Architecture::x86;
#elif defined(__arm__) || defined(_M_ARM) || defined(__thumb__)
    return Architecture::arm;
#else
    return Architecture::unknown;
#endif
}

bool isMasmFile(const std::string& file) {
    return normalize(fs::extension(file)) == ".asm";
}

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    info.root = directory;
    const std::string masm = firstWithSuffix(directory, {".asm"});
    const std::string gnu = firstWithSuffix(directory, {".s", ".S"});
    info.hasMasmSources = !masm.empty();
    info.hasGnuSources = !gnu.empty();
    info.file = !masm.empty() ? masm : gnu;
    info.isAsmProject = !info.file.empty();
    return info;
}

std::string objectFile(const std::string& file, bool msvcStyle) {
    const std::string suffix = msvcStyle ? ".obj" : ".o";
    const std::string directory = fs::parent(file);
    const std::string name = fs::stem(file) + suffix;
    return directory.empty() || directory == "." ? name : fs::join(directory, name);
}

std::string assemblerProgram(const std::string& toolchain, Architecture architecture) {
    if (!isSupported(architecture)) {
        return {};
    }
    const std::string tool = normalize(toolchain);
    if (tool == "msvc" || tool == "ml" || tool == "ml64" || tool == "armasm64") {
        switch (architecture) {
            case Architecture::x86:
                return "ml";
            case Architecture::x86_64:
                return "ml64";
            case Architecture::arm:
            case Architecture::arm64:
                return "armasm64";
            case Architecture::unknown:
                break;
        }
        return {};
    }
    if (tool == "nasm") {
        return architecture == Architecture::x86 || architecture == Architecture::x86_64
                   ? "nasm"
                   : std::string();
    }
    if (tool == "clang") {
        return "clang";
    }
    // gcc / auto / 未知值都走 GNU 驱动：它是 x86 与 Arm 上最通用的汇编入口。
    return "gcc";
}

AssemblePlan planCompile(const std::string& toolchain, Architecture architecture,
                         const std::string& file, const std::string& output,
                         const std::string& extraArgs) {
    AssemblePlan plan;
    if (!isSupported(architecture)) {
        plan.reason = "非 x86 / Arm 架构不提供汇编支持（" + architectureName(architecture) + "）";
        return plan;
    }

    const std::string program = assemblerProgram(toolchain, architecture);
    if (program.empty()) {
        plan.reason = "工具链 " + toolchain + " 不支持 " + architectureName(architecture) + " 架构";
        return plan;
    }

    const bool msvcStyle = program == "ml" || program == "ml64" || program == "armasm64";
    const std::string target = output.empty() ? objectFile(file, msvcStyle) : output;

    std::vector<std::string> arguments;
    if (program == "ml" || program == "ml64") {
        arguments = {"/c", "/Fo" + target, file};
    } else if (program == "armasm64") {
        arguments = {"-o", target, file};
    } else if (program == "nasm") {
        // 目标文件格式按 32 / 64 位选 ELF，保证 Linux / macOS 上产出可链接对象。
        arguments = {"-f", architecture == Architecture::x86 ? "elf32" : "elf64", file,
                     "-o", target};
    } else {
        if (architecture == Architecture::x86) {
            arguments.push_back("-m32");
        }
        arguments.insert(arguments.end(), {"-c", file, "-o", target});
    }

    const std::vector<std::string> extra = splitExtra(extraArgs);
    arguments.insert(arguments.end(), extra.begin(), extra.end());

    plan.supported = true;
    plan.command = Command{program, arguments};
    return plan;
}

}  // namespace lightcpp::assembly
