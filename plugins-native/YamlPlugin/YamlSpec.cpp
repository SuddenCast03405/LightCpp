#include "YamlSpec.h"

#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::yaml {
namespace {

std::string firstWithSuffix(const std::string& directory, const std::string& suffix) {
    const std::vector<std::string> files = fs::listFilesRecursive(directory, suffix, 3);
    if (files.empty()) {
        return {};
    }
    return fs::join(directory, files.front());
}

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
    const std::string yaml = firstWithSuffix(directory, ".yaml");
    const std::string yml = firstWithSuffix(directory, ".yml");
    info.file = !yaml.empty() ? yaml : yml;
    info.isYamlProject = !info.file.empty();
    return info;
}

Command planAction(const std::string& action, const std::string& file, const std::string& query,
                   const std::string& extraArgs) {
    const std::string step = action.empty() ? std::string("format") : action;
    const std::vector<std::string> extra = splitExtra(extraArgs);
    Command command{"prettier", formatArguments(file, false)};
    if (step == "lint") {
        command = Command{"yamllint", lintArguments(file)};
    } else if (step == "query") {
        command = Command{"yq", queryArguments(query, file)};
    } else if (step == "convert") {
        command = Command{"yq", {"-o=json", "."}};
        if (!file.empty()) {
            command.arguments.push_back(file);
        }
    }
    command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
    return command;
}

std::vector<std::string> lspArguments() {
    return {"--stdio"};
}

std::vector<std::string> formatArguments(const std::string& file, bool check) {
    std::vector<std::string> arguments{check ? "--check" : "--write"};
    arguments.push_back(file.empty() ? std::string(".") : file);
    return arguments;
}

std::vector<std::string> lintArguments(const std::string& file) {
    return {file.empty() ? std::string(".") : file};
}

std::vector<std::string> queryArguments(const std::string& filter, const std::string& file) {
    return {filter.empty() ? std::string(".") : filter, file};
}

}  // namespace lightcpp::yaml
