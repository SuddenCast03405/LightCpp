cmake_minimum_required(VERSION 3.24)

# 与顶层/内核共享同一份产品版本（仓库根 VERSION）。
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../VERSION" LIGHTC_VERSION LIMIT_COUNT 1)
string(STRIP "${LIGHTC_VERSION}" LIGHTC_VERSION)

project(LightCppPlugins
    VERSION ${LIGHTC_VERSION}
    DESCRIPTION "LightCpp first-party plugins (IDE project backends, Lua pack, kernel plugins)"
    LANGUAGES C CXX)

# 两种使用方式：
#   1. 作为顶层 LightCpp 项目的子目录（add_subdirectory(plugins)）—— 直接链接同一
#      构建树内的 IDE / 内核目标，无需安装 SDK；
#   2. 独立构建：先安装 IDE → SDK（cmake --install <ide-build> --prefix <prefix>），
#      再执行 cmake -S plugins -B <build> -DCMAKE_PREFIX_PATH="<Qt6>;<prefix>"。
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(LIGHTCPP_PLUGINS_STANDALONE ON)
else()
    set(LIGHTCPP_PLUGINS_STANDALONE OFF)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(LIGHTCPP_PLUGINS_STANDALONE)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    find_package(Qt6 6.5 COMPONENTS Core Gui Xml REQUIRED)
    find_package(LightCpp CONFIG REQUIRED)
    set(LIGHTCPP_PLUGIN_TARGET LightCpp::Plugin)
    set(LIGHTCPP_PROJECT_TARGET LightCpp::Project)
    set(LIGHTCPP_WARNINGS_TARGET LightCpp::Warnings)
    set(LIGHTC_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")
else()
    # 顶层构建：这些目标已由 src/ 与 core/ 定义。
    set(LIGHTCPP_PLUGIN_TARGET LightCppPlugin)
    set(LIGHTCPP_PROJECT_TARGET LightCppProject)
    set(LIGHTCPP_WARNINGS_TARGET LightCppWarnings)
    if(NOT DEFINED LIGHTC_OUTPUT_DIR)
        set(LIGHTC_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")
    endif()
endif()

# IDE 插件（.so/.dll）统一输出目录；顶层构建时 app 会从这里暂存到 dist/plugins。
set(LIGHTCPP_PLUGIN_OUTPUT_DIR "${CMAKE_BINARY_DIR}/plugins" CACHE PATH
    "Output directory for IDE plugin modules")

if(LIGHTCPP_PLUGINS_STANDALONE)
    # SDK 导出的目标已经带有公共头目录；独立构建时源码树里的 src/ 不存在。
    set(LIGHTCPP_PLUGIN_INCLUDE_DIR "")
    set(LIGHTCPP_PROJECT_INCLUDE_DIR "")
else()
    set(LIGHTCPP_PLUGIN_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/src/LightCppPlugin/Include")
    set(LIGHTCPP_PROJECT_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/src/LightCppProject/Include")
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ide/CMakeLists.txt")
    add_subdirectory(ide)
endif()

if(TARGET lightcpp_core OR TARGET LightCpp::KernelCore)
    add_subdirectory(kernel)
endif()
