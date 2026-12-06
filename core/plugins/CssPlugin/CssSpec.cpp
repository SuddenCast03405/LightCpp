#include "CssSpec.h"

#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::css {
namespace {

std::string firstWithSuffix(const std::string& directory, const std::string& suffix) {
    const std::vector<std::string> files = fs::listFilesRecursive(directory, suffix, 2);
    if (files.empty()) {
        return {};
    }
    return fs::join(directory, files.front());
}

std::string defaultOutput(const std::string& projectDir) {
    return fs::join(projectDir.empty() ? std::string(".") : projectDir, "dist/style.css");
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
    const std::string scss = firstWithSuffix(directory, ".scss");
    const std::string less = firstWithSuffix(directory, ".less");
    const std::string plain = firstWithSuffix(directory, ".css");
    info.hasScss = !scss.empty();
    info.hasLess = !less.empty();
    info.entry = !scss.empty() ? scss : (!less.empty() ? less : plain);
    info.isCssProject = !info.entry.empty();
    return info;
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& entry, const std::string& output, bool sourceMap,
                   const std::string& extraArgs) {
    const std::string step = action.empty() ? std::string("compile") : action;
    const std::string input = entry.empty() ? "src/style.scss" : entry;
    const std::string target = output.empty() ? defaultOutput(projectDir) : output;

    if (step == "lint") {
        Command command{"stylelint", lintArguments("**/*.{css,scss,less}")};
        return command;
    }
    if (step == "format") {
        Command command{"prettier", formatArguments("**/*.{css,scss,less}", false)};
        return command;
    }
    if (step == "watch") {
        Command command{"sass", {"--watch", input + ":" + target}};
        if (sourceMap) {
            command.arguments.push_back("--source-map");
        }
        return command;
    }

    const std::string extension = fs::extension(input);
    Command command{"sass", {input, target}};
    if (extension == ".less") {
        command = Command{"lessc", {input, target}};
        if (sourceMap) {
            command.arguments.push_back("--source-map");
        }
    } else if (extension == ".css") {
        command = Command{"postcss", {input, "--output", target}};
    } else if (sourceMap) {
        command.arguments.push_back("--source-map");
    }
    const std::vector<std::string> extra = splitExtra(extraArgs);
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

std::vector<std::string> lintArguments(const std::string& target) {
    return {target.empty() ? std::string("**/*.css") : target};
}

}  // namespace lightcpp::css
