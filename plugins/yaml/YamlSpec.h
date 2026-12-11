// Yaml 插件里可独立验证的纯函数：配置识别、格式化/检查/查询/转换命令与 LSP 参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::yaml {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
};

struct ProjectInfo {
    bool isYamlProject = false;
    std::string file;
};

/// 识别目录下的 .yaml / .yml 文件。
ProjectInfo detectProject(const std::string& directory);

/// 生成 YAML 命令。
/// action: format / lint / query / convert
Command planAction(const std::string& action, const std::string& file, const std::string& query,
                   const std::string& extraArgs);

/// yaml-language-server 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// Prettier 格式化参数。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// yamllint 参数。
std::vector<std::string> lintArguments(const std::string& file);

/// yq 查询 / 转换参数。
std::vector<std::string> queryArguments(const std::string& filter, const std::string& file);

}  // namespace lightcpp::yaml
