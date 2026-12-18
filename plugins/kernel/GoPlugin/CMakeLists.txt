# go：语言层，注册 Go 语言、Go Modules 项目/构建、gopls、gofmt、go vet 与 Delve。
lightcpp_add_plugin(lightcpp_plugin_go
    OUTPUT_OUT go
    SOURCES GoPlugin.cpp GoSpec.cpp)
target_link_libraries(lightcpp_plugin_go PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_go PRIVATE
    LIGHTC_PLUGIN_ID="go"
    LIGHTC_PLUGIN_VERSION="0.2.0")
