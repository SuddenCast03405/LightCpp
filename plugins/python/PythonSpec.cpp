#include "PythonSpec.h"

#include "lightcpp/fs.h"

namespace lightcpp::python {
namespace {

bool exists(const std::string& directory, const char* name) {
    return fs::isRegularFile(fs::join(directory, name));
}

std::vector<std::string> splitFlags(const std::string& text) {
    std::vector<std::string> out;
    std::string current;
    for (char ch : text) {
        if (ch == ' ' || ch == '\t') {
            if (!current.empty()) {
                out.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        out.push_back(current);
    }
    return out;
}

Command pipCommand(const std::string& interpreter, std::vector<std::string> args) {
    Command command{interpreter.empty() ? std::string("python3") : interpreter, {"-m", "pip"}, {}};
    command.arguments.insert(command.arguments.end(), args.begin(), args.end());
    return command;
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    info.hasPyproject = exists(directory, "pyproject.toml");
    info.hasSetup = exists(directory, "setup.py") || exists(directory, "setup.cfg");
    info.hasRequirements = exists(directory, "requirements.txt");
    info.isPythonProject = info.hasPyproject || info.hasSetup || info.hasRequirements ||
                           exists(directory, "Pipfile") || exists(directory, "poetry.lock") ||
                           exists(directory, "uv.lock");
    if (info.hasPyproject) {
        info.manifest = fs::join(directory, "pyproject.toml");
    } else if (info.hasSetup) {
        info.manifest = fs::join(directory, exists(directory, "setup.py") ? "setup.py" : "setup.cfg");
    } else if (info.hasRequirements) {
        info.manifest = fs::join(directory, "requirements.txt");
    }
    return info;
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& interpreter, const std::string& manager,
                   const std::string& venvDir, const std::string& target,
                   const std::string& testFilter, const std::string& extraArgs,
                   const std::string& requirementsFile) {
    const std::string step = action.empty() ? std::string("run") : action;
    const std::string python = interpreter.empty() ? std::string("python3") : interpreter;
    const std::string managerName = manager.empty() ? std::string("pip") : manager;
    const std::vector<std::string> extra = splitFlags(extraArgs);

    if (step == "install" || step == "install-editable") {
        if (managerName == "poetry") {
            return Command{"poetry", {"install"}, {}};
        }
        if (managerName == "uv") {
            return Command{"uv", step == "install-editable" ? std::vector<std::string>{"pip", "install", "-e", "."}
                                                             : std::vector<std::string>{"sync"},
                           {}};
        }
        if (step == "install-editable") {
            return pipCommand(python, {"install", "-e", "."});
        }
        if (!requirementsFile.empty()) {
            return pipCommand(python, {"install", "-r", requirementsFile});
        }
        return pipCommand(python, {"install", "-r", "requirements.txt"});
    }
    if (step == "venv") {
        if (managerName == "uv") {
            return Command{"uv", {"venv", venvDir.empty() ? std::string(".venv") : venvDir}, {}};
        }
        return Command{python, {"-m", "venv", venvDir.empty() ? std::string(".venv") : venvDir}, {}};
    }
    if (step == "build") {
        return Command{python, {"-m", "build"}, {}};
    }
    if (step == "lint") {
        return Command{"ruff", {"check", "."}, {}};
    }
    if (step == "format") {
        return Command{"ruff", {"format", "."}, {}};
    }
    if (step == "typecheck") {
        return Command{"mypy", {"."}, {}};
    }
    if (step == "freeze") {
        return pipCommand(python, {"freeze"});
    }
    if (step == "test" || step == "unittest") {
        std::vector<std::string> arguments =
            testArguments(python, target, testFilter, step == "unittest", false);
        // testArguments 为独立调用保留了解释器前缀；作为 Command 的 arguments 时
        // 解释器已经是 program，必须去掉，否则会变成 python3 python3 -m pytest。
        if (!arguments.empty() && arguments.front() == python) {
            arguments.erase(arguments.begin());
        }
        return Command{python, arguments, {}};
    }

    // run：脚本或模块，projectDir 只用于提示宿主工作目录。
    (void)projectDir;
    std::vector<std::string> arguments;
    if (!target.empty()) {
        arguments.push_back(target);
    }
    arguments.insert(arguments.end(), extra.begin(), extra.end());
    return Command{python, arguments, {}};
}

std::vector<std::string> lspArguments() {
    return {"--stdio"};
}

std::vector<std::string> formatArguments(const std::string& file, bool check,
                                         const std::string& tool) {
    const bool black = tool == "black";
    std::vector<std::string> arguments;
    if (!black) {
        arguments.push_back("format");
    }
    if (check) {
        arguments.push_back("--check");
    }
    arguments.push_back(file.empty() ? std::string("-") : file);
    return arguments;
}

std::vector<std::string> testArguments(const std::string& interpreter, const std::string& target,
                                       const std::string& filter, bool unittest,
                                       bool coverage) {
    const std::string python = interpreter.empty() ? std::string("python3") : interpreter;
    std::vector<std::string> arguments{python, "-m", unittest ? "unittest" : "pytest"};
    if (!target.empty()) {
        arguments.push_back(target);
    }
    if (!filter.empty()) {
        arguments.insert(arguments.end(), {"-k", filter});
    }
    if (coverage) {
        // unittest 没有 --cov；覆盖率只对 pytest 追加。
        if (!unittest) {
            arguments.push_back("--cov");
        }
    }
    return arguments;
}

Command debugLaunch(const std::string& interpreter, const std::string& moduleName,
                    const std::string& listen, const std::string& script) {
    Command command;
    command.program = interpreter.empty() ? std::string("python3") : interpreter;
    command.arguments = {"-m", moduleName.empty() ? std::string("debugpy") : moduleName,
                         "--listen", listen.empty() ? std::string("127.0.0.1:0") : listen,
                         "--wait-for-client"};
    if (!script.empty()) {
        command.arguments.push_back(script);
    }
    return command;
}

}  // namespace lightcpp::python
