// Zig 插件里可独立验证的纯函数：项目识别、zig build / zig cc 命令、LSP / 格式化 / 测试参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::zig {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
    std::vector<std::string> environment;
};

struct ProjectInfo {
    bool isZigProject = false;
    bool hasZon = false;
    std::string buildFile;
};

/// 识别 build.zig / build.zig.zon。
ProjectInfo detectProject(const std::string& directory);

/// 生成 zig 命令。
/// action: build / run / test / install / fmt / cc / test-file
/// optimize: Debug / ReleaseSafe / ReleaseFast / ReleaseSmall
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& optimize, const std::string& target, int jobs,
                   const std::string& extraArgs, const std::string& source,
                   const std::string& output, const std::string& testFilter);

/// zls 默认通过 stdio 提供 LSP，不需要额外命令行参数。
std::vector<std::string> lspArguments();

/// zig fmt 参数：file 为空时从 stdin 读取并输出；check 只检查。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// zig test 参数。
std::vector<std::string> testArguments(const std::string& file, const std::string& filter);

/// zig build install 产物路径：<installDir>/bin/<name>[.exe]。
std::string executablePath(const std::string& installDir, const std::string& name);

}  // namespace lightcpp::zig
