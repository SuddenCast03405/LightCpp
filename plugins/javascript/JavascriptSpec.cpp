#include "JavascriptSpec.h"

#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::javascript {
namespace {

std::vector<std::string> splitExtra(const std::string& extraArgs) {
    std::vector<std::string> arguments;
    std::string current;
    for (char ch : extraArgs) {
        if (ch == ' ' || ch == '\t') {
            if (!current.empty()) {
                arguments.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        arguments.push_back(current);
    }
    return arguments;
}

std::string detectPackageManager(const std::string& directory, std::string* lockfile) {
    const struct {
        const char* file;
        const char* manager;
    } candidates[] = {
        {"pnpm-lock.yaml", "pnpm"},
        {"yarn.lock", "yarn"},
        {"bun.lockb", "bun"},
        {"bun.lock", "bun"},
        {"package-lock.json", "npm"},
    };
    for (const auto& candidate : candidates) {
        const std::string path = fs::join(directory, candidate.file);
        if (fs::isRegularFile(path)) {
            *lockfile = path;
            return candidate.manager;
        }
    }
    return "npm";
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    info.root = directory;
    info.hasPackageJson = fs::isRegularFile(fs::join(directory, "package.json"));
    info.isNodeProject = info.hasPackageJson;
    if (info.isNodeProject) {
        info.packageManager = detectPackageManager(directory, &info.lockfile);
    }
    return info;
}

std::string packageManagerProgram(const std::string& packageManager) {
    if (packageManager == "pnpm" || packageManager == "yarn" || packageManager == "bun") {
        return packageManager;
    }
    return "npm";
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& packageManager, const std::string& script,
                   const std::string& extraArgs) {
    const std::string step = action.empty() ? std::string("build") : action;
    const std::string manager = packageManagerProgram(packageManager);
    const std::vector<std::string> extra = splitExtra(extraArgs);
    (void)projectDir;

    if (step == "install") {
        Command command{manager, {"install"}};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "run") {
        Command command{"node", {script.empty() ? std::string("index.js") : script}};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "lint") {
        Command command{"npx", {"eslint", "."}};
        if (manager == "pnpm") {
            command = Command{"pnpm", {"exec", "eslint", "."}};
        } else if (manager == "yarn") {
            command = Command{"yarn", {"exec", "eslint", "."}};
        } else if (manager == "bun") {
            command = Command{"bunx", {"eslint", "."}};
        }
        return command;
    }
    if (step == "format") {
        Command command{"npx", {"prettier", "--write", "."}};
        if (manager == "pnpm") {
            command = Command{"pnpm", {"exec", "prettier", "--write", "."}};
        } else if (manager == "yarn") {
            command = Command{"yarn", {"exec", "prettier", "--write", "."}};
        } else if (manager == "bun") {
            command = Command{"bunx", {"prettier", "--write", "."}};
        }
        return command;
    }
    if (step == "clean") {
        Command command{"rm", {"-rf", "node_modules", "dist", "build", "coverage"}};
        return command;
    }

    std::string name = script;
    if (name.empty()) {
        if (step == "dev") {
            name = "dev";
        } else if (step == "preview") {
            name = "preview";
        } else if (step == "test") {
            name = "test";
        } else if (step == "start") {
            name = "start";
        } else {
            name = "build";
        }
    }
    Command command{manager, {"run", name}};
    command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
    return command;
}

std::vector<std::string> lspArguments() {
    return {"--stdio"};
}

std::vector<std::string> formatArguments(const std::string& file, bool check,
                                         const std::string& tool) {
    std::vector<std::string> arguments;
    if (tool == "eslint") {
        arguments.push_back("--fix");
    } else {
        arguments.push_back(check ? "--check" : "--write");
    }
    arguments.push_back(file.empty() ? std::string(".") : file);
    return arguments;
}

std::vector<std::string> testArguments(const std::string& runner, const std::string& filter,
                                       bool coverage, bool watch) {
    std::vector<std::string> arguments;
    std::string program = runner.empty() ? std::string("jest") : runner;
    if (program == "node-test" || program == "node:test") {
        program = "node";
        arguments.push_back("--test");
    } else if (program == "vitest" && !watch) {
        arguments.push_back("run");
    }
    if (program == "node") {
        // node --test 的过滤参数位置与测试框架不同，保持简单：只追加覆盖率参数。
    } else {
        if (!filter.empty()) {
            arguments.push_back("--testNamePattern");
            arguments.push_back(filter);
        }
        if (coverage) {
            arguments.push_back("--coverage");
        }
        if (watch) {
            arguments.push_back("--watch");
        }
    }
    return arguments;
}

Command debugLaunch(const std::string& node, const std::string& debugServer, int port) {
    Command command{node.empty() ? std::string("node") : node, {debugServer, std::to_string(port)}};
    return command;
}

}  // namespace lightcpp::javascript
