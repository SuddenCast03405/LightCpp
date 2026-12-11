#include "HtmlSpec.h"

#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::html {
namespace {

std::string firstEntry(const std::string& directory) {
    const std::string index = fs::join(directory, "index.html");
    if (fs::isRegularFile(index)) {
        return index;
    }
    for (const char* suffix : {".html", ".htm"}) {
        const std::vector<std::string> files = fs::listFilesRecursive(directory, suffix, 2);
        if (!files.empty()) {
            return fs::join(directory, files.front());
        }
    }
    return {};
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
    info.root = directory;
    info.entry = firstEntry(directory);
    info.isHtmlProject = !info.entry.empty();
    return info;
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& entry, int port, const std::string& extraArgs) {
    const std::string step = action.empty() ? std::string("validate") : action;
    if (step == "format") {
        Command command{"prettier", formatArguments(entry, false)};
        return command;
    }
    if (step == "preview") {
        Command command{"npx", {"serve", projectDir.empty() ? std::string(".") : projectDir,
                                "-l", std::to_string(port)}};
        const std::vector<std::string> extra = splitExtra(extraArgs);
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    Command command{"html-validate", validateArguments(entry.empty() ? projectDir : entry)};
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

std::vector<std::string> validateArguments(const std::string& target) {
    return {target.empty() ? std::string(".") : target};
}

}  // namespace lightcpp::html
