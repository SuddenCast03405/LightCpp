# LightCpp 原生插件：清单（plugin.json）与实现（*.cpp / CMakeLists.txt）同树。
#
# 支持两种构建方式：
#   * 随主工程构建：根 CMakeLists.txt 或 `cmake -S core` 会 add_subdirectory 本目录；
#   * 完全独立构建：
#       cmake -S plugins -B build && cmake --build build && ctest --test-dir build
#     此时本目录自行添加 ../core（清单 / 校验 / 宿主内核），不依赖 IDE 的 Qt 主工程。
#
# 每个插件目录同时包含清单与实现；宿主既可以在 plugins/<id>/ 里找实现库，
# 也可以在构建产物目录（<build>/bin/plugins）里找，两种布局都支持。

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.16)

    project(LightCppPlugins
        VERSION 0.2.0
        DESCRIPTION "LightCpp 原生插件"
        LANGUAGES CXX)

    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "构建类型" FORCE)
    endif()
endif()

set(LIGHTC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(LIGHTC_PLUGINS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(LIGHTC_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${LIGHTC_OUTPUT_DIR}")

# 独立构建时把内核测试也纳入 ctest；作为子目录时顶层已经 enable_testing()。
enable_testing()

# 独立构建时内核还不在构建树里，先添加它；内核只在自己是顶层项目时才反过来
# 添加本目录（见 core/CMakeLists.txt），因此不会递归。
if(NOT TARGET LightCpp::Core)
    add_subdirectory("${LIGHTC_ROOT}/core" "${CMAKE_BINARY_DIR}/core")
endif()

list(APPEND CMAKE_MODULE_PATH "${LIGHTC_ROOT}/core/cmake")
include(LightCppPlugins)

# 构建系统适配器的公共实现（静态库，被四个构建系统插件链接，不单独成库）。
add_subdirectory(build-core)

# 有独立实现的插件。
foreach(_plugin IN ITEMS cpp-base clang-core gdb test-core
                          cmake make meson ninja
                          rust go python zig java html css
                          javascript typescript json yaml ini)
    add_subdirectory(${_plugin})
endforeach()

# 只登记贡献点的插件（共用 RegistrationPlugin.cpp）。
include("${CMAKE_CURRENT_SOURCE_DIR}/RegistrationPlugins.cmake")
