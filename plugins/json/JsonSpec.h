// Json 插件里可独立验证的纯函数：配置文件识别、格式化/校验/查询/转换命令与 LSP 参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::json {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isJsonProject = false;
    bool hasJson = false;
    bool hasJsonc = false;
    bool hasJsonl = false;
    std::string file;
};

/// 识别目录下的 .json / .jsonc / .jsonl / .ndjson 文件。
ProjectInfo detectProject(const std::string& directory);

/// 生成 JSON 命令。
/// action: format / validate / query / convert
/// convert 会把 JSONL 转成 JSON 数组，或把 JSON 转成 JSONL。
Command planAction(const std::string& action, const std::string& file,
                   const std::string& schema, const std::string& query,
                   const std::string& extraArgs);

/// vscode-json-language-server 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// Prettier / jq 格式化参数；jsonl 为 true 时走逐行压缩。
std::vector<std::string> formatArguments(const std::string& file, bool jsonl);

/// AJV Schema 校验参数；schema 为空时退化为 jq 语法检查。
std::vector<std::string> validateArguments(const std::string& file, const std::string& schema);

/// jq 查询参数。
std::vector<std::string> queryArguments(const std::string& filter, const std::string& file);

/// JSON / JSONL 转换参数。
std::vector<std::string> convertArguments(const std::string& file, bool toJsonl);

}  // namespace lightcpp::json
