# 内核插件构建辅助：把 plugins/kernel/ 下的插件统一编译成 MODULE 动态库，
# 输出到内核宿主查找实现库的目录（默认 <build>/bin/plugins）。
#
# 宿主按统一约定拼实现库路径：
#   <build>/bin/plugins/lib<id 中的 - 换成 _>.so
# 内核独立构建与顶层统一构建使用同一约定，新增插件不需要改宿主代码。

# 顶层构建里内核核心目标叫 lightcpp_core；独立/仅插件构建里由 SDK 提供
# LightCpp::KernelCore。
if(TARGET lightcpp_core)
    set(LIGHTC_KERNEL_CORE_TARGET lightcpp_core)
else()
    set(LIGHTC_KERNEL_CORE_TARGET LightCpp::KernelCore)
endif()

if(TARGET lightcpp_warnings)
    set(LIGHTC_KERNEL_WARNINGS_TARGET lightcpp_warnings)
elseif(TARGET LightCpp::KernelWarnings)
    set(LIGHTC_KERNEL_WARNINGS_TARGET LightCpp::KernelWarnings)
else()
    set(LIGHTC_KERNEL_WARNINGS_TARGET "")
endif()

function(lightcpp_add_plugin target)
    cmake_parse_arguments(ARG "" "OUTPUT_OUT" "SOURCES" ${ARGN})
    if(NOT ARG_OUTPUT_OUT)
        message(FATAL_ERROR "lightcpp_add_plugin(${target}) 缺少 OUTPUT_OUT")
    endif()
    add_library(${target} MODULE ${ARG_SOURCES})
    target_link_libraries(${target} PRIVATE ${LIGHTC_KERNEL_CORE_TARGET})
    if(LIGHTC_KERNEL_WARNINGS_TARGET)
        target_link_libraries(${target} PRIVATE ${LIGHTC_KERNEL_WARNINGS_TARGET})
    endif()
    # 插件公共头（plugins/kernel/plugin_helpers.h）对所有内核插件可见。
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
    if(NOT DEFINED LIGHTC_OUTPUT_DIR OR LIGHTC_OUTPUT_DIR STREQUAL "")
        set(LIGHTC_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")
    endif()
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME "${ARG_OUTPUT_OUT}"
        LIBRARY_OUTPUT_DIRECTORY "${LIGHTC_OUTPUT_DIR}/plugins"
        RUNTIME_OUTPUT_DIRECTORY "${LIGHTC_OUTPUT_DIR}/plugins"
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        LABELS "plugin")
    if(WIN32)
        # 宿主的 Windows 约定是 <id>.dll（无 lib 前缀）。MSVC 本来就没有前缀，
        # 但 MinGW/MSYS2 的 MODULE 库默认带 lib，会变成 lib<id>.dll，宿主按
        # <id>.dll 找不到实现库；这里统一去掉前缀。
        set_target_properties(${target} PROPERTIES PREFIX "")
    endif()
endfunction()
