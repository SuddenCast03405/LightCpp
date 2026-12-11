// Typescript 插件里可独立验证的纯函数：项目识别、tsc / SWC 构建、类型检查、
// LSP / 格式化 / 测试 / 调试参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::typescript {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isTypeScriptProject = false;
    bool hasTsconfig = false;
    bool hasPackageJson = false;
    std::string root;
    std::string tsconfig;
};

/// 识别 tsconfig.json / package.json。
ProjectInfo detectProject(const std::string& directory);

/// 生成 TypeScript 项目命令。
/// action: install / build / typecheck / watch / swc / lint / format / clean /
///         test / run / scripts
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& tsconfig, const std::string& packageManager,
                   const std::string& script, bool noEmit, const std::string& extraArgs);

/// typescript-language-server 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// 格式化参数：tool 为 prettier 或 eslint；file 为空时格式化当前目录。
std::vector<std::string> formatArguments(const std::string& file, bool check,
                                         const std::string& tool);

/// Vitest / Jest 参数。
std::vector<std::string> testArguments(const std::string& runner, const std::string& filter,
                                       bool coverage, bool watch);

/// js-debug DAP 服务器启动参数：node <server> <port>。
Command debugLaunch(const std::string& node, const std::string& debugServer, int port);

/// tsc 参数：-p <tsconfig> [--noEmit] [--watch] [extra...]。
std::vector<std::string> tscArguments(const std::string& tsconfig, bool noEmit, bool watch,
                                      const std::string& extraArgs);

/// 包管理器可执行文件；未知值回退 npm。
std::string packageManagerProgram(const std::string& packageManager);

}  // namespace lightcpp::typescript
