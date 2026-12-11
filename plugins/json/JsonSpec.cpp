#include "JsonSpec.h"

#include <string>

#include "lightcpp/fs.h"

namespace lightcpp::json {
namespace {

bool endsWith(const std::string& value, const std::string& suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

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
    const std::string json = firstWithSuffix(directory, ".json");
    const std::string jsonc = firstWithSuffix(directory, ".jsonc");
    const std::string jsonl = firstWithSuffix(directory, ".jsonl");
    const std::string ndjson = firstWithSuffix(directory, ".ndjson");
    info.hasJson = !json.empty();
    info.hasJsonc = !jsonc.empty();
    info.hasJsonl = !jsonl.empty() || !ndjson.empty();
    info.isJsonProject = info.hasJson || info.hasJsonc || info.hasJsonl;
    info.file = !json.empty() ? json : (!jsonc.empty() ? jsonc : (!jsonl.empty() ? jsonl : ndjson));
    return info;
}

Command planAction(const std::string& action, const std::string& file,
                   const std::string& schema, const std::string& query,
                   const std::string& extraArgs) {
    const std::string step = action.empty() ? std::string("format") : action;
    const bool jsonl = endsWith(file, ".jsonl") || endsWith(file, ".ndjson");
    const std::vector<std::string> extra = splitExtra(extraArgs);

    if (step == "validate") {
        Command command{"ajv", validateArguments(file, schema)};
        if (schema.empty()) {
            command = Command{"jq", {"empty", file}};
        }
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "query") {
        Command command{"jq", queryArguments(query, file)};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    if (step == "convert") {
        Command command{"jq", convertArguments(file, !jsonl)};
        command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
        return command;
    }
    Command command{"prettier", formatArguments(file, jsonl)};
    if (jsonl) {
        command = Command{"jq", {"-c", ".", file}};
    }
    command.arguments.insert(command.arguments.end(), extra.begin(), extra.end());
    return command;
}

std::vector<std::string> lspArguments() {
    return {"--stdio"};
}

std::vector<std::string> formatArguments(const std::string& file, bool jsonl) {
    if (jsonl) {
        return {"-c", ".", file.empty() ? std::string("-") : file};
    }
    return {"--write", file.empty() ? std::string(".") : file};
}

std::vector<std::string> validateArguments(const std::string& file, const std::string& schema) {
    if (schema.empty()) {
        return {"empty", file};
    }
    return {"validate", "-s", schema, "-d", file};
}

std::vector<std::string> queryArguments(const std::string& filter, const std::string& file) {
    return {filter.empty() ? std::string(".") : filter, file};
}

std::vector<std::string> convertArguments(const std::string& file, bool toJsonl) {
    if (toJsonl) {
        return {"-c", ".[]", file};
    }
    return {"-s", ".", file};
}

}  // namespace lightcpp::json
