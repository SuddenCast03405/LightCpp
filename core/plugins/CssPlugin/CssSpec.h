// Css 插件里可独立验证的纯函数：项目识别、编译/检查/格式化命令与 LSP 参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::css {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isCssProject = false;
    bool hasScss = false;
    bool hasLess = false;
    std::string root;
    std::string entry;
};

/// 识别目录下的 .css / .scss / .less 文件，优先 SCSS 作为默认入口。
ProjectInfo detectProject(const std::string& directory);

/// 生成 CSS 命令。
/// action: compile / watch / lint / format
/// entry 为空时使用默认入口；输出缺省为 dist/style.css。
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& entry, const std::string& output, bool sourceMap,
                   const std::string& extraArgs);

/// vscode-css-language-server 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// Prettier 格式化参数。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// Stylelint 参数。
std::vector<std::string> lintArguments(const std::string& target);

}  // namespace lightcpp::css
