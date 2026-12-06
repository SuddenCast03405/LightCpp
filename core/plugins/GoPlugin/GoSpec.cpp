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
                       const std::string& goflags) {
    if (!goos.empty()) {
        command.environment.push_back("GOOS=" + goos);
    }
    if (!goarch.empty()) {
        command.environment.push_back("GOARCH=" + goarch);
    }
    if (!goflags.empty()) {
        command.environment.push_back("GOFLAGS=" + goflags);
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
                   const std::string& goflags, bool race, bool cover, int jobs,
                   const std::string& filter) {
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
        command.arguments.push_back(packages);
        if (step == "build" && !output.empty()) {
            command.arguments.insert(command.arguments.end(), {"-o", output});
        }
        if (!tags.empty() && (step == "build" || step == "run" || step == "test")) {
            command.arguments.insert(command.arguments.end(), {"-tags", tags});
        }
        if (jobs > 0 && (step == "build" || step == "install")) {
            command.arguments.insert(command.arguments.end(), {"-p", std::to_string(jobs)});
        }
    }

    appendEnvironment(command, goos, goarch, goflags);
    return command;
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
    std::vector<std::string> arguments{"test", pattern.empty() ? std::string("./...") : pattern};
    if (!filter.empty()) {
        arguments.insert(arguments.end(), {"-run", filter});
    }
    if (race) {
        arguments.push_back("-race");
    }
    if (cover) {
        arguments.push_back("-cover");
    }
    return arguments;
}

}  // namespace lightcpp::go
