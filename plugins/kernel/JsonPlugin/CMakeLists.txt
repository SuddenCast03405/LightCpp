# json：语言层，注册 JSON / JSONC / JSONL、AJV、jq 与 JSON 语言服务。
lightcpp_add_plugin(lightcpp_plugin_json
    OUTPUT_OUT json
    SOURCES JsonPlugin.cpp JsonSpec.cpp)
target_link_libraries(lightcpp_plugin_json PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_json PRIVATE
    LIGHTC_PLUGIN_ID="json"
    LIGHTC_PLUGIN_VERSION="0.2.0")
