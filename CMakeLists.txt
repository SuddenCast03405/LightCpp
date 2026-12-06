cmake_minimum_required(VERSION 3.16)

# 插件分支的便捷构建入口：把插件实现（core/plugins）编成 MODULE 动态库，
# 直接链接内核分支的 lightcpp_core。内核不复制一份，避免两处实现漂移。
#
# 用法：
#   cmake -S . -B build -DLIGHTC_KERNEL_DIR=/path/to/LightCpp-kernel
#   cmake --build build
#
# 未显式指定时，自动在同级目录里找 LightCpp-kernel / kernel / LightCpp。
project(LightCppPlugins LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(LIGHTC_KERNEL_DIR "" CACHE PATH "内核分支（kernel）的检出目录")

if(NOT LIGHTC_KERNEL_DIR)
    foreach(_candidate IN ITEMS ../LightCpp-kernel ../kernel ../LightCpp)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_candidate}/core/CMakeLists.txt")
            set(LIGHTC_KERNEL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/${_candidate}")
            break()
        endif()
    endforeach()
endif()

if(NOT EXISTS "${LIGHTC_KERNEL_DIR}/core/CMakeLists.txt")
    message(FATAL_ERROR
        "找不到内核分支。请用 -DLIGHTC_KERNEL_DIR=<kernel 检出目录> 指定，"
        "或把 kernel 分支检出到本仓库同级目录（如 ../LightCpp-kernel）。")
endif()

message(STATUS "插件分支：内核来自 ${LIGHTC_KERNEL_DIR}")

# 本分支只产插件；内核的测试与内置插件由各自分支负责。
set(LIGHTC_BUILD_TESTS OFF CACHE BOOL "内核测试（本分支关闭）" FORCE)
set(LIGHTC_BUILD_PLUGINS OFF CACHE BOOL "内核内置插件（本分支关闭，改用 core/plugins）" FORCE)
set(LIGHTC_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin" CACHE PATH "产物目录")

add_subdirectory("${LIGHTC_KERNEL_DIR}/core" "${CMAKE_BINARY_DIR}/lightcpp-core")

# core/plugins 通过 lightcpp_add_plugin() 输出到 ${LIGHTC_OUTPUT_DIR}/plugins，
# 文件名遵循宿主约定 lib<id 的 - 换成 _>.so。
add_subdirectory(core/plugins)

message(STATUS "插件产物目录：${LIGHTC_OUTPUT_DIR}/plugins")
