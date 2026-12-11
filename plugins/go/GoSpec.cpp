#include "GoSpec.h"

#include "lightcpp/fs.h"

namespace lightcpp::go {
namespace {

std::string defaultPattern(const std::string& action) {
    if (action == "run") {
        return ".";
    }
    return "./...";
}

void appendEnvironment(Command& command, const std::string& goos, const std::string& goarch,
                       const std::string& goflags, const std::string& gotoolchain) {
    if (!goos.empty()) {
        command.environment.push_back("GOOS=" + goos);
    }
    if (!goarch.empty()) {
        command.environment.push_back("GOARCH=" + goarch);
    }
    if (!goflags.empty()) {
        command.environment.push_back("GOFLAGS=" + goflags);
    }
    if (!gotoolchain.empty()) {
        command.environment.push_back("GOTOOLCHAIN=" + gotoolchain);
    }
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    const std::string moduleFile = fs::join(directory, "go.mod");
    const std::string workspaceFile = fs::join(directory, "go.work");
    info.isModule = fs::isRegularFile(moduleFile);
    info.isWorkspace = fs::isRegularFile(workspaceFile);
    if (info.isModule) {
        info.moduleFile = moduleFile;
    }
    if (info.isWorkspace) {
        info.workspaceFile = workspaceFile;
    }
    return info;
}

Command planAction(const std::string& action, const std::string& sourceDir,
                   const std::string& pattern, const std::string& output,
                   const std::string& tags, const std::string& goos, const std::string& goarch,
                   const std::string& goflags, const std::string& gotoolchain, bool race,
                   bool cover, int jobs, const std::string& filter) {
    Command command{"go", {}, {}};
    const std::string step = action.empty() ? std::string("build") : action;
    const std::string packages = pattern.empty() ? defaultPattern(step) : pattern;
    (void)sourceDir;  // go 命令以当前工作目录为项目根，无需显式 --manifest-path。

    if (step == "mod-tidy") {
        command.arguments = {"mod", "tidy"};
    } else if (step == "mod-download") {
        command.arguments = {"mod", "download"};
    } else if (step == "mod-vendor") {
        command.arguments = {"mod", "vendor"};
    } else if (step == "clean") {
        command.arguments = {"clean"};
        if (!packages.empty()) {
            command.arguments.push_back(packages);
        }
    } else if (step == "bench") {
        command.arguments = {"test", "-bench", filter.empty() ? "." : filter, "-run", "^$",
                             packages};
        if (!tags.empty()) {
            command.arguments.insert(command.arguments.begin() + 1, {"-tags", tags});
        }
    } else if (step == "test") {
        command.arguments = testArguments(packages, filter, race, cover);
        if (!tags.empty()) {
            command.arguments.insert(command.arguments.begin() + 1, {"-tags", tags});
        }
    } else {
        command.arguments.push_back(step);
        // go 的 flag 解析在第一个非 flag 参数处停止；-o / -tags / -p 必须排在包路径之前。
        if (step == "build" && !output.empty()) {
            command.arguments.insert(command.arguments.end(), {"-o", output});
        }
        if (!tags.empty() && (step == "build" || step == "run" || step == "test")) {
            command.arguments.insert(command.arguments.end(), {"-tags", tags});
        }
        if (jobs > 0 && (step == "build" || step == "install")) {
            command.arguments.insert(command.arguments.end(), {"-p", std::to_string(jobs)});
        }
        command.arguments.push_back(packages);
    }

    appendEnvironment(command, goos, goarch, goflags, gotoolchain);
    return command;
}

DebugLaunch debugLaunch(const std::string& mode, const std::string& target,
                        const std::string& listen, int pid, const std::string& testFilter) {
    DebugLaunch launch;
    launch.mode = mode.empty() ? std::string("dap") : mode;
    launch.command.program = "dlv";
    launch.command.arguments = {launch.mode};
    if (launch.mode == "attach") {
        launch.command.arguments.push_back(std::to_string(pid));
    } else if (!target.empty() && launch.mode != "dap") {
        launch.command.arguments.push_back(target);
    }
    launch.command.arguments.push_back("--listen=" +
                                       (listen.empty() ? std::string("127.0.0.1:0") : listen));
    if (launch.mode == "dap") {
        return launch;
    }
    launch.command.arguments.push_back("--headless");
    launch.command.arguments.push_back("--api-version=2");
    if (launch.mode == "test" && !testFilter.empty()) {
        launch.command.arguments.insert(launch.command.arguments.end(),
                                        {"--", "-test.run", testFilter});
    }
    return launch;
}

std::vector<std::string> lspArguments() {
    return {};
}

std::vector<std::string> formatArguments(const std::string& file, bool check) {
    if (file.empty()) {
        return {};
    }
    return {check ? "-l" : "-w", file};
}

std::vector<std::string> testArguments(const std::string& pattern, const std::string& filter,
                                       bool race, bool cover) {
    std::vector<std::string> arguments{"test"};
    if (!filter.empty()) {
        arguments.insert(arguments.end(), {"-run", filter});
    }
    if (race) {
        arguments.push_back("-race");
    }
    if (cover) {
        arguments.push_back("-cover");
    }
    arguments.push_back(pattern.empty() ? std::string("./...") : pattern);
    return arguments;
}

}  // namespace lightcpp::go
