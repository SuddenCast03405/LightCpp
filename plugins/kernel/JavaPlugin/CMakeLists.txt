# java：语言层，注册 Java 语言、Maven / Gradle / Ant 构建、jdtls、JUnit 与 JDI 调试。
lightcpp_add_plugin(lightcpp_plugin_java
    OUTPUT_OUT java
    SOURCES JavaPlugin.cpp JavaSpec.cpp)
target_link_libraries(lightcpp_plugin_java PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_java PRIVATE
    LIGHTC_PLUGIN_ID="java"
    LIGHTC_PLUGIN_VERSION="0.2.0")
