// Go 插件里可独立验证的纯函数：项目识别、go 命令、LSP / 格式化参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::go {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
    /// 需要为进程额外设置的环境变量，例如 GOOS / GOARCH / GOFLAGS。
    std::vector<std::string> environment;
};

struct ProjectInfo {
    bool isModule = false;
    bool isWorkspace = false;
    std::string moduleFile;
    std::string workspaceFile;
};

/// 判断目录是否是 Go Modules 项目，并识别 go.work 工作区。
ProjectInfo detectProject(const std::string& directory);

/// 生成 go 命令。
/// action: build / run / test / bench / clean / install / vet / fmt / generate /
///         mod-tidy / mod-download / mod-vendor
/// pattern 为包匹配模式，空时按 build/run/test 的常用默认值填充。
Command planAction(const std::string& action, const std::string& sourceDir,
                   const std::string& pattern, const std::string& output,
                   const std::string& tags, const std::string& goos, const std::string& goarch,
                   const std::string& goflags, const std::string& gotoolchain, bool race,
                   bool cover, int jobs, const std::string& filter);

/// Delve 调试会话参数。
/// mode: dap（默认）/ exec / test / attach
/// target: exec/test 模式下的可执行文件或包；attach 模式使用 pid。
struct DebugLaunch {
    Command command;
    std::string mode;
};

DebugLaunch debugLaunch(const std::string& mode, const std::string& target,
                        const std::string& listen, int pid, const std::string& testFilter);

/// gopls 默认通过 stdio 提供 LSP，不需要额外命令行参数。
std::vector<std::string> lspArguments();

/// gofmt 参数：不传文件时读 stdin、写 stdout；check 只列出文件；传文件时 -w 原地格式化。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// go test 参数。
std::vector<std::string> testArguments(const std::string& pattern, const std::string& filter,
                                       bool race, bool cover);

}  // namespace lightcpp::go
