#include "JavaSpec.h"

#include "lightcpp/fs.h"

namespace lightcpp::java {
namespace {

bool exists(const std::string& directory, const char* name) {
    return fs::isRegularFile(fs::join(directory, name));
}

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

void appendExtra(std::vector<std::string>& arguments, const std::string& extraArgs) {
    const std::vector<std::string> extra = splitFlags(extraArgs);
    arguments.insert(arguments.end(), extra.begin(), extra.end());
}

std::string gradleProgram(const ProjectInfo& info) {
    if (!info.hasGradleWrapper) {
        return "gradle";
    }
#if defined(_WIN32)
    return "gradlew.bat";
#else
    return "./gradlew";
#endif
}

}  // namespace

ProjectInfo detectProject(const std::string& directory) {
    ProjectInfo info;
    info.isMaven = exists(directory, "pom.xml");
    info.isGradle = exists(directory, "build.gradle") || exists(directory, "build.gradle.kts");
    info.isAnt = exists(directory, "build.xml");
    info.hasGradleWrapper = exists(directory, "gradlew") || exists(directory, "gradlew.bat");
    info.isJavaProject = info.isMaven || info.isGradle || info.isAnt;
    if (info.isMaven) {
        info.buildTool = "maven";
        info.manifest = fs::join(directory, "pom.xml");
    } else if (info.isGradle) {
        info.buildTool = "gradle";
        info.manifest = fs::join(directory, exists(directory, "build.gradle") ? "build.gradle"
                                                                             : "build.gradle.kts");
    } else if (info.isAnt) {
        info.buildTool = "ant";
        info.manifest = fs::join(directory, "build.xml");
    }
    return info;
}

Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& buildTool, const std::string& mainClass,
                   const std::string& testFilter, const std::string& release,
                   const std::string& extraArgs, const std::string& source,
                   const std::string& output, bool checkOnly) {
    const std::string step = action.empty() ? std::string("build") : action;

    if (step == "format") {
        return Command{"google-java-format", formatArguments(source, checkOnly), {}};
    }
    if (step == "compile" || step == "javac" || buildTool == "javac") {
        std::vector<std::string> arguments;
        if (!release.empty()) {
            arguments.insert(arguments.end(), {"--release", release});
        }
        arguments.insert(arguments.end(), {"-d", output.empty() ? std::string("build/classes") : output});
        if (!source.empty()) {
            arguments.push_back(source);
        }
        appendExtra(arguments, extraArgs);
        return Command{"javac", arguments, {}};
    }

    const std::string tool = buildTool.empty() ? std::string("maven") : buildTool;
    if (tool == "maven") {
        std::vector<std::string> arguments;
        if (step == "run") {
            arguments = {"exec:java"};
            if (!mainClass.empty()) {
                arguments.push_back("-Dexec.mainClass=" + mainClass);
            }
        } else if (step == "build") {
            arguments = {"compile"};
        } else if (step == "test") {
            arguments = {"test"};
            if (!testFilter.empty()) {
                arguments.push_back("-Dtest=" + testFilter);
            }
        } else if (step == "clean") {
            arguments = {"clean"};
        } else if (step == "package") {
            arguments = {"package"};
        } else if (step == "install") {
            arguments = {"install"};
        } else {
            arguments = {step};
        }
        appendExtra(arguments, extraArgs);
        return Command{"mvn", arguments, {}};
    }

    if (tool == "gradle") {
        ProjectInfo wrapper;
        wrapper.hasGradleWrapper = false;
        // 项目目录里存在 gradlew 时优先使用 wrapper（由宿主传入的 projectDir 判断）。
        wrapper.hasGradleWrapper = exists(projectDir, "gradlew") || exists(projectDir, "gradlew.bat");
        std::vector<std::string> arguments;
        if (step == "build") {
            arguments = {"build"};
        } else if (step == "test") {
            arguments = {"test"};
            if (!testFilter.empty()) {
                arguments.insert(arguments.end(), {"--tests", testFilter});
            }
        } else if (step == "clean") {
            arguments = {"clean"};
        } else if (step == "package") {
            arguments = {"assemble"};
        } else if (step == "run") {
            arguments = {"run"};
        } else {
            arguments = {step};
        }
        appendExtra(arguments, extraArgs);
        return Command{gradleProgram(wrapper), arguments, {}};
    }

    // Ant
    std::vector<std::string> arguments;
    if (step == "package") {
        arguments = {"dist"};
    } else {
        arguments = {step};
    }
    appendExtra(arguments, extraArgs);
    return Command{"ant", arguments, {}};
}

std::vector<std::string> lspArguments() {
    return {};
}

std::vector<std::string> formatArguments(const std::string& file, bool check) {
    std::vector<std::string> arguments;
    if (check) {
        arguments = {"--dry-run", "--set-exit-if-changed"};
    } else if (!file.empty()) {
        arguments = {"-i"};
    }
    arguments.push_back(file.empty() ? std::string("-") : file);
    return arguments;
}

Command debugAttach(const std::string& jdb, const std::string& host, int port) {
    Command command;
    command.program = jdb.empty() ? std::string("jdb") : jdb;
    command.arguments = {"-attach", (host.empty() ? std::string("localhost") : host) + ":" +
                                        std::to_string(port)};
    return command;
}

Command debugLaunch(const std::string& java, const std::string& classpath,
                    const std::string& mainClass, int port) {
    Command command;
    command.program = java.empty() ? std::string("java") : java;
    command.arguments = {"-agentlib:jdwp=transport=dt_socket,server=y,suspend=y,address=*:" +
                         std::to_string(port)};
    if (!classpath.empty()) {
        command.arguments.insert(command.arguments.end(), {"-cp", classpath});
    }
    if (!mainClass.empty()) {
        command.arguments.push_back(mainClass);
    }
    return command;
}

}  // namespace lightcpp::java
