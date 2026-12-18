# typescript：语言层，注册 TypeScript、tsc / SWC、ESLint、测试与 ts-debug。
lightcpp_add_plugin(lightcpp_plugin_typescript
    OUTPUT_OUT typescript
    SOURCES TypescriptPlugin.cpp TypescriptSpec.cpp)
target_link_libraries(lightcpp_plugin_typescript PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_typescript PRIVATE
    LIGHTC_PLUGIN_ID="typescript"
    LIGHTC_PLUGIN_VERSION="0.2.0")
