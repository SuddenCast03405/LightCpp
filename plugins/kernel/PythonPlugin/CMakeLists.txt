# python：语言层，注册 Python 语言、项目构建、pyright、pytest 与 debugpy。
lightcpp_add_plugin(lightcpp_plugin_python
    OUTPUT_OUT python
    SOURCES PythonPlugin.cpp PythonSpec.cpp)
target_link_libraries(lightcpp_plugin_python PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_python PRIVATE
    LIGHTC_PLUGIN_ID="python"
    LIGHTC_PLUGIN_VERSION="0.2.0")
