#include "IniSpec.h"

#include <set>
#include <string>
#include <utility>

#include "lightcpp/fs.h"

namespace lightcpp::ini {
namespace {

std::string trimLeft(const std::string& value) {
    std::size_t index = 0;
    while (index < value.size() &&
           (value[index] == ' ' || value[index] == '\t' || value[index] == '\r')) {
        ++index;
    }
    return value.substr(index);
}

std::string trimRight(const std::string& value) {
    std::size_t end = value.size();
    while (end > 0 && (value[end - 1] == ' ' || value[end - 1] == '\t' || value[end - 1] == '\r')) {
        --end;
    }
    return value.substr(0, end);
}

std::string trim(const std::string& value) {
    return trimRight(trimLeft(value));
}

bool isComment(const std::string& line) {
    return !line.empty() && (line[0] == ';' || line[0] == '#' || line[0] == '!');
}

std::pair<std::string, std::string> splitKeyValue(const std::string& line) {
    std::size_t position = std::string::npos;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '=' || line[i] == ':') {
            position = i;
            break;
        }
    }
    if (position == std::string::npos) {
        return {std::string(), std::string()};
    }
    return {trim(line.substr(0, position)), trim(line.substr(position + 1))};
}

std::vector<std::string> splitLines(const std::string& input) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < input.size()) {
        const std::size_t end = input.find('\n', start);
        if (end == std::string::npos) {
            lines.push_back(input.substr(start));
            break;
        }
        lines.push_back(input.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    const struct {
        const char* suffix;
        bool editorConfig;
    } candidates[] = {
        {".editorconfig", true},
        {".ini", false},
        {".cfg", false},
        {".conf", false},
        {".properties", false},
    };
    for (const auto& candidate : candidates) {
        const std::vector<std::string> files = fs::listFilesRecursive(directory, candidate.suffix, 3);
        if (!files.empty()) {
            info.file = fs::join(directory, files.front());
            info.isIniProject = true;
            info.isEditorConfig = candidate.editorConfig;
            return info;
        }
    }
    return info;
}

std::vector<std::string> lspArguments() {
    return {};
}

std::string formatContent(const std::string& input, const FormatOptions& options) {
    const std::vector<std::string> lines = splitLines(input);
    std::vector<std::string> output;
    bool lastBlank = false;
    for (const std::string& raw : lines) {
        const std::string line = options.trimTrailingWhitespace ? trimRight(raw) : raw;
        const std::string text = trim(line);
        if (text.empty()) {
            if (options.preserveBlankLines && !output.empty() && !lastBlank) {
                output.push_back(std::string());
                lastBlank = true;
            }
            continue;
        }
        lastBlank = false;
        if (isComment(text) || text.front() == '[') {
            output.push_back(text);
            continue;
        }
        const std::pair<std::string, std::string> keyValue = splitKeyValue(text);
        if (keyValue.first.empty()) {
            output.push_back(text);
            continue;
        }
        output.push_back(keyValue.first + options.separator + keyValue.second);
    }
    while (!output.empty() && output.back().empty()) {
        output.pop_back();
    }

    std::string result;
    for (std::size_t i = 0; i < output.size(); ++i) {
        if (i > 0) {
            result += "\n";
        }
        result += output[i];
    }
    if (!input.empty() && input.back() == '\n') {
        result += "\n";
    }
    return result;
}

std::vector<std::string> validateContent(const std::string& input) {
    std::vector<std::string> errors;
    const std::vector<std::string> lines = splitLines(input);
    std::string section = "<root>";
    std::set<std::string> keys;
    bool continuation = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string text = trim(lines[i]);
        const std::string location = "第 " + std::to_string(i + 1) + " 行";
        if (continuation) {
            continuation = !text.empty() && text.back() == '\\';
            continue;
        }
        if (text.empty() || isComment(text)) {
            continue;
        }
        if (text.front() == '[') {
            if (text.size() < 2 || text.back() != ']') {
                errors.push_back(location + "：节头缺少右方括号");
                continue;
            }
            const std::string name = trim(text.substr(1, text.size() - 2));
            if (name.empty()) {
                errors.push_back(location + "：节名为空");
                continue;
            }
            section = name;
            keys.clear();
            continue;
        }
        const std::pair<std::string, std::string> keyValue = splitKeyValue(text);
        if (keyValue.first.empty()) {
            errors.push_back(location + "：缺少 '=' 或 ':' 分隔符");
            continue;
        }
        if (!keys.insert(keyValue.first).second) {
            errors.push_back(location + "：节 [" + section + "] 中键 " + keyValue.first + " 重复");
        }
        if (!text.empty() && text.back() == '\\') {
            continuation = true;
        }
    }
    return errors;
}

}  // namespace lightcpp::ini
