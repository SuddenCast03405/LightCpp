#include "TypescriptSpec.h"

#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::typescript {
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

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    info.root = directory;
    info.hasPackageJson = fs::isRegularFile(fs::join(directory, "package.json"));
    const std::string tsconfig = fs::join(directory, "tsconfig.json");
    info.hasTsconfig = fs::isRegularFile(tsconfig);
    if (info.hasTsconfig) {
        info.tsconfig = tsconfig;
    }
    info.isTypeScriptProject = info.hasTsconfig || info.hasPackageJson;
    return info;
}

std::string packageManagerProgram(const std::string& packageManager) {
    if (packageManager == "pnpm" || packageManager == "yarn" || packageManager == "bun") {
        return packageManager;
    }
    return "npm";
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& tsconfig, const std::string& packageManager,
                   const std::string& script, bool noEmit, const std::string& extraArgs) {
    const std::string step = action.empty() ? std::string("build") : action;
    const std::string manager = packageManagerProgram(packageManager);
    const std::string config = tsconfig.empty() ? "tsconfig.json" : tsconfig;
    const std::string project = projectDir.empty() ? std::string(".") : projectDir;
    const std::vector<std::string> extra = splitExtra(extraArgs);

    if (step == "install") {
        Command command{manager, {"install"}};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "typecheck") {
        Command command{"tsc", tscArguments(config, true, false, extraArgs)};
        return command;
    }
    if (step == "watch") {
        Command command{"tsc", tscArguments(config, noEmit, true, extraArgs)};
        return command;
    }
    if (step == "swc") {
        Command command{"swc", {fs::join(project, "src"), "-d", fs::join(project, "dist"),
                                "--source-maps"}};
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
        Command command{"rm", {"-rf", "dist", "build", "coverage", "*.tsbuildinfo"}};
        return command;
    }
    if (step == "run") {
        Command command{"node", {script.empty() ? std::string("dist/index.js") : script}};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "scripts") {
        Command command{manager, {"run", script.empty() ? std::string("build") : script}};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "test") {
        Command command{manager, {"run", script.empty() ? std::string("test") : script}};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }

    Command command{"tsc", tscArguments(config, noEmit, false, extraArgs)};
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
    const std::string program = runner.empty() ? std::string("vitest") : runner;
    if (program == "vitest" && !watch) {
        arguments.push_back("run");
    }
    if (!filter.empty()) {
        arguments.push_back(program == "vitest" ? "-t" : "--testNamePattern");
        arguments.push_back(filter);
    }
    if (coverage) {
        arguments.push_back("--coverage");
    }
    if (watch) {
        arguments.push_back("--watch");
    }
    return arguments;
}

Command debugLaunch(const std::string& node, const std::string& debugServer, int port) {
    Command command{node.empty() ? std::string("node") : node, {debugServer, std::to_string(port)}};
    return command;
}

std::vector<std::string> tscArguments(const std::string& tsconfig, bool noEmit, bool watch,
                                      const std::string& extraArgs) {
    std::vector<std::string> arguments{"-p", tsconfig.empty() ? std::string("tsconfig.json")
                                                              : tsconfig};
    if (noEmit) {
        arguments.push_back("--noEmit");
    }
    if (watch) {
        arguments.push_back("--watch");
    }
    const std::vector<std::string> extra = splitExtra(extraArgs);
    arguments.insert(arguments.end(), extra.begin(), extra.end());
    return arguments;
}

}  // namespace lightcpp::typescript
