#include "ZigSpec.h"

#include "lightcpp/fs.h"

namespace lightcpp::zig {
namespace {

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

void appendBuildOptions(std::vector<std::string>& arguments, const std::string& optimize,
                        const std::string& target, int jobs, const std::string& extraArgs) {
    if (!optimize.empty()) {
        arguments.push_back("-Doptimize=" + optimize);
    }
    if (!target.empty()) {
        arguments.push_back("-Dtarget=" + target);
    }
    if (jobs > 0) {
        arguments.push_back("-j" + std::to_string(jobs));
    }
    const std::vector<std::string> extra = splitFlags(extraArgs);
    arguments.insert(arguments.end(), extra.begin(), extra.end());
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    info.buildFile = fs::join(directory, "build.zig");
    info.isZigProject = fs::isRegularFile(info.buildFile);
    info.hasZon = fs::isRegularFile(fs::join(directory, "build.zig.zon"));
    if (!info.isZigProject) {
        info.buildFile.clear();
    }
    return info;
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& optimize, const std::string& target, int jobs,
                   const std::string& extraArgs, const std::string& source,
                   const std::string& output, const std::string& testFilter) {
    (void)projectDir;
    const std::string step = action.empty() ? std::string("build") : action;
    Command command{"zig", {}, {}};

    if (step == "fmt") {
        command.arguments = {"fmt"};
        return command;
    }
    if (step == "cc") {
        command.arguments = {"cc"};
        if (!target.empty()) {
            command.arguments.insert(command.arguments.end(), {"-target", target});
        }
        if (!source.empty()) {
            command.arguments.push_back(source);
        }
        if (!output.empty()) {
            command.arguments.insert(command.arguments.end(), {"-o", output});
        }
        return command;
    }
    if (step == "test-file") {
        command.arguments = testArguments(source, testFilter);
        return command;
    }

    command.arguments = {"build"};
    if (step == "run") {
        command.arguments.push_back("run");
    } else if (step == "test") {
        command.arguments.push_back("test");
    } else if (step == "install") {
        command.arguments.push_back("install");
    }
    appendBuildOptions(command.arguments, optimize, target, jobs, extraArgs);
    return command;
}

std::vector<std::string> lspArguments() {
    return {};
}

std::vector<std::string> formatArguments(const std::string& file, bool check) {
    std::vector<std::string> arguments{"fmt"};
    if (check) {
        arguments.push_back("--check");
    }
    if (file.empty()) {
        arguments.push_back("--stdin");
    } else {
        arguments.push_back(file);
    }
    return arguments;
}

std::vector<std::string> testArguments(const std::string& file, const std::string& filter) {
    std::vector<std::string> arguments{"test", file};
    if (!filter.empty()) {
        arguments.insert(arguments.end(), {"--test-filter", filter});
    }
    return arguments;
}

std::string executablePath(const std::string& installDir, const std::string& name) {
    std::string fileName = name;
#if defined(_WIN32)
    fileName += ".exe";
#endif
    return fs::join(fs::join(installDir, "bin"), fileName);
}

}  // namespace lightcpp::zig
