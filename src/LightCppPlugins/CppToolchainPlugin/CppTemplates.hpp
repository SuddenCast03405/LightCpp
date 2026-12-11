// C++ "新建项目"模板 —— 由 CppToolchainPlugin 提供给 File > New Project。
//
// 核心不再写死 "新建 C++ 项目"：没有 C++ 工具链插件，就没有这几个条目。
// 模板本身是纯文本（CMakeLists.txt + main.cpp），写出与打开都由宿主完成。

#pragma once

#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"
#include "ProjectTemplates.hpp"

namespace LightCpp::Plugins::CppToolchain {

inline QVector<LightCpp::Plugin::ProjectTemplateDefinition> cppTemplates()
{
    using LightCpp::Plugins::Support::file;
    using LightCpp::Plugins::Support::makeTemplate;
    using LightCpp::Plugin::ProjectTemplateDefinition;

    ProjectTemplateDefinition console = makeTemplate(
        QStringLiteral("C++: 控制台程序 (CMake)"),
        QStringLiteral("CMakeLists.txt + main.cpp, built through the active kit."),
        QStringLiteral("cpp-app"), QStringLiteral("main.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(cpp-app LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_executable(cpp-app main.cpp)\n")),
         file(QStringLiteral("main.cpp"),
              QStringLiteral("#include <iostream>\n\n"
                             "int main()\n{\n"
                             "    std::cout << \"Hello from cpp-app!\\n\";\n"
                             "    return 0;\n"
                             "}\n"))});

    ProjectTemplateDefinition library = makeTemplate(
        QStringLiteral("C++: 静态库 (CMake)"),
        QStringLiteral("CMakeLists.txt + library.cpp/hpp, built as a static library."),
        QStringLiteral("cpp-lib"), QStringLiteral("library.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(cpp-lib LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_library(cpp-lib STATIC library.cpp)\n"
                             "target_include_directories(cpp-lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})\n")),
         file(QStringLiteral("library.hpp"),
              QStringLiteral("#pragma once\n\n"
                             "namespace cpp_lib {\n\n"
                             "int add(int left, int right);\n\n"
                             "}  // namespace cpp_lib\n")),
         file(QStringLiteral("library.cpp"),
              QStringLiteral("#include \"library.hpp\"\n\n"
                             "namespace cpp_lib {\n\n"
                             "int add(int left, int right)\n{\n"
                             "    return left + right;\n"
                             "}\n\n"
                             "}  // namespace cpp_lib\n"))});

    return {console, library};
}

}  // namespace LightCpp::Plugins::CppToolchain
