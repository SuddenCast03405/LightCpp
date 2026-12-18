# ini：语言层，注册 INI / Properties / EditorConfig、内置格式化与结构校验。
lightcpp_add_plugin(lightcpp_plugin_ini
    OUTPUT_OUT ini
    SOURCES IniPlugin.cpp IniSpec.cpp)
target_link_libraries(lightcpp_plugin_ini PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_ini PRIVATE
    LIGHTC_PLUGIN_ID="ini"
    LIGHTC_PLUGIN_VERSION="0.2.0")
