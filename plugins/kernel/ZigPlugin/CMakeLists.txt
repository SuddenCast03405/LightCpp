# zig：语言层，注册 Zig 语言、项目构建、zls 与 zig test。
lightcpp_add_plugin(lightcpp_plugin_zig
    OUTPUT_OUT zig
    SOURCES ZigPlugin.cpp ZigSpec.cpp)
target_link_libraries(lightcpp_plugin_zig PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_zig PRIVATE
    LIGHTC_PLUGIN_ID="zig"
    LIGHTC_PLUGIN_VERSION="0.2.0")
