// Ini 插件里可独立验证的纯函数：配置文件识别、内容校验、规范化格式化与 LSP 参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::ini {

struct ProjectInfo {
    bool isIniProject = false;
    bool isEditorConfig = false;
    std::string file;
};

struct FormatOptions {
    std::string separator = " = ";
    bool trimTrailingWhitespace = true;
    bool preserveBlankLines = true;
};

/// 识别目录下的 .ini / .cfg / .conf / .properties / .editorconfig 文件。
ProjectInfo detectProject(const std::string& directory);

/// ini-language-server 通过 stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// 规范化格式化：统一键值分隔符、去除行尾空白、保留注释与节。
std::string formatContent(const std::string& input, const FormatOptions& options);

/// 结构校验：返回空表示通过；否则每行是一条带行号的错误说明。
std::vector<std::string> validateContent(const std::string& input);

}  // namespace lightcpp::ini
