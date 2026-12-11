// Html 插件里可独立验证的纯函数：项目识别、校验/格式化/预览命令与 LSP 参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::html {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isHtmlProject = false;
    std::string root;
    std::string entry;
};

/// 识别 index.html 或目录下任意 .html / .htm 文件。
ProjectInfo detectProject(const std::string& directory);

/// 生成 HTML 命令。
/// action: validate / format / preview
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& entry, int port, const std::string& extraArgs);

/// vscode-html-language-server 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// Prettier 格式化参数；file 为空时格式化整个目录。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// html-validate 参数；target 为空时校验当前目录。
std::vector<std::string> validateArguments(const std::string& target);

}  // namespace lightcpp::html
