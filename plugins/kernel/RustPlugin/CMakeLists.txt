# rust：语言层，注册 Rust 语言、Cargo 项目/构建、rust-analyzer、rustfmt 与诊断解析。
lightcpp_add_plugin(lightcpp_plugin_rust
    OUTPUT_OUT rust
    SOURCES RustPlugin.cpp RustSpec.cpp)
target_link_libraries(lightcpp_plugin_rust PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_rust PRIVATE
    LIGHTC_PLUGIN_ID="rust"
    LIGHTC_PLUGIN_VERSION="0.2.0")
