# javascript：语言层，注册 Node / 前端项目、包管理器、构建、ESLint、测试与 js-debug。
lightcpp_add_plugin(lightcpp_plugin_javascript
    OUTPUT_OUT javascript
    SOURCES JavascriptPlugin.cpp JavascriptSpec.cpp)
target_link_libraries(lightcpp_plugin_javascript PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_javascript PRIVATE
    LIGHTC_PLUGIN_ID="javascript"
    LIGHTC_PLUGIN_VERSION="0.2.0")
