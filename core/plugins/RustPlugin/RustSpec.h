// Rust 插件里可独立验证的纯函数：项目识别、cargo 命令、LSP / 格式化参数。
//
// 与 CMakePlugin 使用 BuildSystemCore 的方式一致：插件入口只负责把贡献点登记到宿主，
// 具体命令行构造放在这里，便于宿主复用，也便于在没有 Rust 工具链的机器上做单元测试。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::rust {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isCargoProject = false;
    bool isWorkspace = false;
    std::string manifest;
};

/// 判断目录是否是 Cargo 项目，并识别 [workspace]。
ProjectInfo detectProject(const std::string& directory);

/// 生成 cargo 命令。
/// action: build / check / run / test / bench / clean / doc / clippy / fmt
/// profile: "release" 追加 --release；其余按 debug 处理。
Command planAction(const std::string& action, const std::string& sourceDir,
                   const std::string& profile, const std::string& package,
                   const std::vector<std::string>& features, bool noDefaultFeatures,
                   const std::string& target, int jobs, const std::string& filter);

/// cargo 产物路径：<targetDir>/<profile>/<name>[.exe]，供调试启动使用。
std::string executablePath(const std::string& targetDir, const std::string& profile,
                           const std::string& name);

/// rust-analyzer 默认通过 stdio 提供 LSP，不需要额外命令行参数。
std::vector<std::string> lspArguments();

/// rustfmt 参数：不传文件时读 stdin、写 stdout；check 只检查；传文件时原地格式化。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// cargo test / cargo bench 的参数尾部（过滤、文档测试、--nocapture）。
std::vector<std::string> testArguments(const std::string& filter, bool docTests, bool nocapture);

}  // namespace lightcpp::rust
