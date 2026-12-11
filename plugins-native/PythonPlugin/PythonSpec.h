// Python 插件里可独立验证的纯函数：项目识别、依赖/运行/测试命令、LSP / 格式化 / 调试参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::python {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
    std::vector<std::string> environment;
};

struct ProjectInfo {
    bool isPythonProject = false;
    bool hasPyproject = false;
    bool hasSetup = false;
    bool hasRequirements = false;
    std::string manifest;
};

/// 识别 pyproject.toml / setup.py / setup.cfg / requirements.txt / Pipfile / poetry.lock / uv.lock。
ProjectInfo detectProject(const std::string& directory);

/// 生成 Python 项目命令。
/// action: install / install-editable / venv / build / run / test / unittest / lint /
///         format / typecheck / freeze
/// manager: pip / poetry / uv
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& interpreter, const std::string& manager,
                   const std::string& venvDir, const std::string& target,
                   const std::string& testFilter, const std::string& extraArgs,
                   const std::string& requirementsFile);

/// pyright-langserver 通过 --stdio 提供 LSP。
std::vector<std::string> lspArguments();

/// 格式化参数：tool 为 ruff 或 black；check 只检查；file 为空时格式化 stdin。
std::vector<std::string> formatArguments(const std::string& file, bool check,
                                         const std::string& tool);

/// pytest / unittest 参数。
std::vector<std::string> testArguments(const std::string& interpreter, const std::string& target,
                                       const std::string& filter, bool unittest,
                                       bool coverage);

/// debugpy 启动参数：python -m debugpy --listen <addr> --wait-for-client <script>。
Command debugLaunch(const std::string& interpreter, const std::string& moduleName,
                    const std::string& listen, const std::string& script);

}  // namespace lightcpp::python
