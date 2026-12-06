// Javascript 插件里可独立验证的纯函数：项目/包管理器识别、脚本与构建命令、
// LSP / 格式化 / 测试 / 调试参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::javascript {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isNodeProject = false;
    bool hasPackageJson = false;
    std::string root;
    std::string packageManager;
    std::string lockfile;
};

/// 识别 package.json，并按 pnpm / Yarn / Bun / npm 锁文件推断包管理器。
ProjectInfo detectProject(const std::string& directory);

/// 生成 JavaScript 项目命令。
/// action: install / dev / build / preview / test / lint / format / clean / run / start
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& packageManager, const std::string& script,
                   const std::string& extraArgs);

/// typescript-language-server 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// 格式化参数：tool 为 prettier 或 eslint；file 为空时格式化当前目录。
std::vector<std::string> formatArguments(const std::string& file, bool check,
                                         const std::string& tool);

/// Jest / Vitest / Mocha / node:test 参数。
std::vector<std::string> testArguments(const std::string& runner, const std::string& filter,
                                       bool coverage, bool watch);

/// js-debug DAP 服务器启动参数：node <server> <port>。
Command debugLaunch(const std::string& node, const std::string& debugServer, int port);

/// 包管理器可执行文件；未知值回退 npm。
std::string packageManagerProgram(const std::string& packageManager);

}  // namespace lightcpp::javascript
