# html：语言层，注册 HTML 语言、静态站点、html-validate、Prettier 与 HTML 语言服务。
lightcpp_add_plugin(lightcpp_plugin_html
    OUTPUT_OUT html
    SOURCES HtmlPlugin.cpp HtmlSpec.cpp)
target_link_libraries(lightcpp_plugin_html PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_html PRIVATE
    LIGHTC_PLUGIN_ID="html"
    LIGHTC_PLUGIN_VERSION="0.2.0")
