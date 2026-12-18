# css：语言层，注册 CSS / SCSS / Less、Sass / Less / PostCSS、Stylelint 与 CSS 语言服务。
lightcpp_add_plugin(lightcpp_plugin_css
    OUTPUT_OUT css
    SOURCES CssPlugin.cpp CssSpec.cpp)
target_link_libraries(lightcpp_plugin_css PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_css PRIVATE
    LIGHTC_PLUGIN_ID="css"
    LIGHTC_PLUGIN_VERSION="0.2.0")
