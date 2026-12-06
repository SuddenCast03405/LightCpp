#include "RustSpec.h"

#include <fstream>
#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::rust {
namespace {

bool manifestDeclaresWorkspace(const std::string& manifest) {
    std::ifstream input(manifest);
    std::string line;
    while (std::getline(input, line)) {
        if (line.find("[workspace]") != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool isBuildAction(const std::string& action) {
    return action == "build" || action == "check" || action == "run" || action == "test" ||
           action == "bench" || action == "clippy";
}

void appendManifestPath(std::vector<std::string>& arguments, const std::string& sourceDir) {
    if (!sourceDir.empty()) {
        arguments.push_back("--manifest-path");
        arguments.push_back(fs::join(sourceDir, "Cargo.toml"));
    }
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    const std::string manifest = fs::join(directory, "Cargo.toml");
    info.isCargoProject = fs::isRegularFile(manifest);
    if (!info.isCargoProject) {
        return info;
    }
    info.manifest = manifest;
    info.isWorkspace = manifestDeclaresWorkspace(manifest);
    return info;
}

Command planAction(const std::string& action, const std::string& sourceDir,
                   const std::string& profile, const std::string& package,
                   const std::vector<std::string>& features, bool noDefaultFeatures,
                   const std::string& target, int jobs, const std::string& filter) {
    Command command{"cargo", {}};
    const std::string step = action.empty() ? std::string("build") : action;

    // cargo fmt 与 cargo doc 不参与 profile / target 参数，单独处理。
    if (step == "fmt") {
        command.arguments = {"fmt", "--all"};
        appendManifestPath(command.arguments, sourceDir);
        return command;
    }
    if (step == "clean") {
        command.arguments = {"clean"};
        appendManifestPath(command.arguments, sourceDir);
        if (!package.empty()) {
            command.arguments.push_back("--package");
            command.arguments.push_back(package);
        }
        return command;
    }

    command.arguments.push_back(step);
    appendManifestPath(command.arguments, sourceDir);

    if (step == "doc") {
        command.arguments.push_back("--no-deps");
    }
    if (step == "clippy") {
        command.arguments.push_back("--all-targets");
    }
    if (profile == "release" && isBuildAction(step)) {
        command.arguments.push_back("--release");
    }
    if (!package.empty() && step != "fmt") {
        command.arguments.push_back("--package");
        command.arguments.push_back(package);
    }
    if (!target.empty() && isBuildAction(step)) {
        command.arguments.push_back("--target");
        command.arguments.push_back(target);
    }
    if (noDefaultFeatures) {
        command.arguments.push_back("--no-default-features");
    }
    if (!features.empty()) {
        command.arguments.push_back("--features");
        std::string joined;
        for (std::size_t i = 0; i < features.size(); ++i) {
            if (i != 0) {
                joined.push_back(',');
            }
            joined += features[i];
        }
        command.arguments.push_back(joined);
    }
    if (jobs > 0 && (step == "build" || step == "check" || step == "clippy")) {
        command.arguments.push_back("--jobs");
        command.arguments.push_back(std::to_string(jobs));
    }

    if (step == "test" || step == "bench") {
        const std::vector<std::string> tail = testArguments(filter, false, false);
        // testArguments 已包含 "test"/过滤参数；这里只取命令行尾部的过滤部分。
        for (std::size_t i = 0; i < tail.size(); ++i) {
            if (tail[i] == "--") {
                command.arguments.insert(command.arguments.end(), tail.begin() + i, tail.end());
                break;
            }
        }
    }
    return command;
}

std::string executablePath(const std::string& targetDir, const std::string& profile,
                           const std::string& name) {
    const std::string layout = profile.empty() ? std::string("debug") : profile;
    std::string fileName = name;
#if defined(_WIN32)
    fileName += ".exe";
#endif
    return fs::join(fs::join(targetDir, layout), fileName);
}

std::vector<std::string> lspArguments() {
    return {};
}

std::vector<std::string> formatArguments(const std::string& file, bool check) {
    std::vector<std::string> arguments{"--edition", "2021"};
    if (check) {
        arguments.push_back("--check");
    }
    if (!file.empty()) {
        arguments.push_back(file);
    }
    return arguments;
}

std::vector<std::string> testArguments(const std::string& filter, bool docTests, bool nocapture) {
    std::vector<std::string> arguments{"test"};
    if (docTests) {
        arguments.push_back("--doc");
    }
    if (!filter.empty() || nocapture) {
        arguments.push_back("--");
        if (!filter.empty()) {
            arguments.push_back(filter);
        }
        if (nocapture) {
            arguments.push_back("--nocapture");
        }
    }
    return arguments;
}

}  // namespace lightcpp::rust
