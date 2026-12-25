// C++ "新建项目"模板 —— 由 CppToolchainPlugin 提供给 File > New Project。
//
// 核心不再写死 "新建 C++ 项目"：没有 C++ 工具链插件，就没有这些条目。
// 模板本身是纯文本（CMakeLists.txt + 源文件），写出与打开都由宿主完成。
// 内容里的 ${PROJECT_NAME} 由宿主替换成用户输入的项目名。

#pragma once

#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"
#include "ProjectTemplates.hpp"

namespace LightCpp::Plugins::CppToolchain {

inline QVector<LightCpp::Plugin::ProjectTemplateDefinition> cppTemplates()
{
    using LightCpp::Plugins::Support::describe;
    using LightCpp::Plugins::Support::file;
    using LightCpp::Plugins::Support::makeTemplate;
    using LightCpp::Plugin::ProjectTemplateDefinition;

    ProjectTemplateDefinition empty = makeTemplate(
        QStringLiteral("空项目"),
        QStringLiteral("使用 C++ 从头开始操作。只生成 CMakeLists.txt，不提供源文件。"),
        QStringLiteral("cpp-empty"), QString(),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"))});
    describe(empty, QStringLiteral("C++"),
             {QStringLiteral("Windows"), QStringLiteral("Linux"),
              QStringLiteral("macOS")},
             {QStringLiteral("控制台")}, QStringLiteral("empty"));

    ProjectTemplateDefinition console = makeTemplate(
        QStringLiteral("控制台应用"),
        QStringLiteral("在终端运行代码。默认打印 \"Hello World\"。"),
        QStringLiteral("cpp-app"), QStringLiteral("main.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_executable(${PROJECT_NAME} main.cpp)\n")),
         file(QStringLiteral("main.cpp"),
              QStringLiteral("#include <iostream>\n\n"
                             "int main()\n{\n"
                             "    std::cout << \"Hello from ${PROJECT_NAME}!\\n\";\n"
                             "    return 0;\n"
                             "}\n"))});
    describe(console, QStringLiteral("C++"),
             {QStringLiteral("Windows"), QStringLiteral("Linux"),
              QStringLiteral("macOS")},
             {QStringLiteral("控制台")}, QStringLiteral("console"));

    ProjectTemplateDefinition cmake = makeTemplate(
        QStringLiteral("CMake 项目"),
        QStringLiteral("生成不依赖于 .sln 或 .vcxproj 文件的新式跨平台 C++ 应用。"),
        QStringLiteral("cmake-app"), QStringLiteral("src/main.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_executable(${PROJECT_NAME} src/main.cpp)\n"
                             "target_include_directories(${PROJECT_NAME} PRIVATE include)\n")),
         file(QStringLiteral("src/main.cpp"),
              QStringLiteral("#include <iostream>\n\n"
                             "int main()\n{\n"
                             "    std::cout << \"${PROJECT_NAME}\\n\";\n"
                             "    return 0;\n"
                             "}\n")),
         file(QStringLiteral("include/.gitkeep"), QString())});
    describe(cmake, QStringLiteral("C++"),
             {QStringLiteral("Windows"), QStringLiteral("Linux"),
              QStringLiteral("macOS")},
             {QStringLiteral("控制台")}, QStringLiteral("cmake"));

    ProjectTemplateDefinition desktop = makeTemplate(
        QStringLiteral("Windows 桌面应用程序"),
        QStringLiteral("具有在 Windows 上运行的图形用户界面的应用程序的项目。"),
        QStringLiteral("win-desktop"), QStringLiteral("main.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_executable(${PROJECT_NAME} WIN32 main.cpp)\n")),
         file(QStringLiteral("main.cpp"),
              QStringLiteral("#include <windows.h>\n\n"
                             "int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)\n{\n"
                             "    MessageBoxW(nullptr, L\"Hello from ${PROJECT_NAME}!\",\n"
                             "                L\"${PROJECT_NAME}\", MB_OK | MB_ICONINFORMATION);\n"
                             "    return 0;\n"
                             "}\n"))});
    describe(desktop, QStringLiteral("C++"), {QStringLiteral("Windows")},
             {QStringLiteral("桌面")}, QStringLiteral("desktop"));

    ProjectTemplateDefinition library = makeTemplate(
        QStringLiteral("静态库"),
        QStringLiteral("CMakeLists.txt + library.cpp/hpp，编译为静态库。"),
        QStringLiteral("cpp-lib"), QStringLiteral("library.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_library(${PROJECT_NAME} STATIC library.cpp)\n"
                             "target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})\n")),
         file(QStringLiteral("library.hpp"),
              QStringLiteral("#pragma once\n\n"
                             "namespace ${PROJECT_NAME}_ns {\n\n"
                             "int add(int left, int right);\n\n"
                             "}  // namespace ${PROJECT_NAME}_ns\n")),
         file(QStringLiteral("library.cpp"),
              QStringLiteral("#include \"library.hpp\"\n\n"
                             "namespace ${PROJECT_NAME}_ns {\n\n"
                             "int add(int left, int right)\n{\n"
                             "    return left + right;\n"
                             "}\n\n"
                             "}  // namespace ${PROJECT_NAME}_ns\n"))});
    describe(library, QStringLiteral("C++"),
             {QStringLiteral("Windows"), QStringLiteral("Linux"),
              QStringLiteral("macOS")},
             {QStringLiteral("库")}, QStringLiteral("library"));

    ProjectTemplateDefinition shared = makeTemplate(
        QStringLiteral("动态链接库 (DLL)"),
        QStringLiteral("CMakeLists.txt + 导出符号，编译为共享库。"),
        QStringLiteral("cpp-dll"), QStringLiteral("library.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 20)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                             "add_library(${PROJECT_NAME} SHARED library.cpp)\n"
                             "target_compile_definitions(${PROJECT_NAME} PRIVATE LIBRARY_EXPORTS)\n"
                             "target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})\n")),
         file(QStringLiteral("library.hpp"),
              QStringLiteral("#pragma once\n\n"
                             "#if defined(_WIN32)\n"
                             "#  if defined(LIBRARY_EXPORTS)\n"
                             "#    define LIGHTCPP_LIB_API __declspec(dllexport)\n"
                             "#  else\n"
                             "#    define LIGHTCPP_LIB_API __declspec(dllimport)\n"
                             "#  endif\n"
                             "#else\n"
                             "#  define LIGHTCPP_LIB_API\n"
                             "#endif\n\n"
                             "extern \"C\" LIGHTCPP_LIB_API int add(int left, int right);\n")),
         file(QStringLiteral("library.cpp"),
              QStringLiteral("#include \"library.hpp\"\n\n"
                             "extern \"C\" LIGHTCPP_LIB_API int add(int left, int right)\n{\n"
                             "    return left + right;\n"
                             "}\n"))});
    describe(shared, QStringLiteral("C++"),
             {QStringLiteral("Windows"), QStringLiteral("Linux"),
              QStringLiteral("macOS")},
             {QStringLiteral("库")}, QStringLiteral("library"));

    ProjectTemplateDefinition qt = makeTemplate(
        QStringLiteral("Qt Widgets 应用程序 (CMake)"),
        QStringLiteral("使用 Qt 6 Widgets 的 CMake 应用程序，包含类向导。"),
        QStringLiteral("qt-app"), QStringLiteral("main.cpp"),
        QStringLiteral("CMakeLists.txt"),
        {file(QStringLiteral("CMakeLists.txt"),
              QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                             "project(${PROJECT_NAME} LANGUAGES CXX)\n\n"
                             "set(CMAKE_CXX_STANDARD 17)\n"
                             "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
                             "set(CMAKE_AUTOMOC ON)\n"
                             "set(CMAKE_AUTOUIC ON)\n"
                             "set(CMAKE_AUTORCC ON)\n\n"
                             "find_package(Qt6 REQUIRED COMPONENTS Widgets)\n\n"
                             "file(GLOB PROJECT_SOURCES CONFIGURE_DEPENDS \"*.cpp\")\n"
                             "qt_add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})\n"
                             "target_link_libraries(${PROJECT_NAME} PRIVATE Qt6::Widgets)\n"))});
    describe(qt, QStringLiteral("C++"),
             {QStringLiteral("Windows"), QStringLiteral("Linux"),
              QStringLiteral("macOS")},
             {QStringLiteral("桌面"), QStringLiteral("图形界面"),
              QStringLiteral("Qt")},
             QStringLiteral("qt"));
    qt.requiresQt = true;
    qt.classWizard = true;
    qt.baseClasses = {QStringLiteral("QMainWindow"), QStringLiteral("QWidget"),
                      QStringLiteral("QDialog")};

    return {empty, console, cmake, desktop, library, shared, qt};
}

}  // namespace LightCpp::Plugins::CppToolchain
