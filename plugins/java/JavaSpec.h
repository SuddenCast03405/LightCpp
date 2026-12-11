// Java 插件里可独立验证的纯函数：项目识别、Maven / Gradle / Ant / javac 命令、
// LSP / 格式化 / JDI 调试参数。
#pragma once

#include <string>
#include <vector>

namespace lightcpp::java {

struct Command {
    std::string program;
    std::vector<std::string> arguments;
    std::vector<std::string> environment;
};

struct ProjectInfo {
    bool isJavaProject = false;
    bool isMaven = false;
    bool isGradle = false;
    bool isAnt = false;
    bool hasGradleWrapper = false;
    std::string buildTool;
    std::string manifest;
};

/// 识别 pom.xml / build.gradle(.kts) / build.xml，并优先返回 Maven → Gradle → Ant。
ProjectInfo detectProject(const std::string& directory);

/// 生成 Java 项目命令。
/// action: build / compile / run / test / clean / package / install / format / javac
/// buildTool: maven / gradle / ant / javac
Command planAction(const std::string& action, const std::string& projectDir,
                   const std::string& buildTool, const std::string& mainClass,
                   const std::string& testFilter, const std::string& release,
                   const std::string& extraArgs, const std::string& source,
                   const std::string& output, bool checkOnly);

/// jdtls 由宿主传入 workspace / configuration，这里不需要额外参数。
std::vector<std::string> lspArguments();

/// google-java-format 参数：file 为空时格式化 stdin；check 只检查。
std::vector<std::string> formatArguments(const std::string& file, bool check);

/// jdb 附加到已监听的 JDI 端口。
Command debugAttach(const std::string& jdb, const std::string& host, int port);

/// 以 JDWP 启动 Java 程序，便于 JDI 调试器附加。
Command debugLaunch(const std::string& java, const std::string& classpath,
                    const std::string& mainClass, int port);

}  // namespace lightcpp::java
