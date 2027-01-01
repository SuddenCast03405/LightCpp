# asm：语言层，注册 x86 / Arm 汇编、GNU as / NASM / MASM 汇编器与架构约束。
lightcpp_add_plugin(lightcpp_plugin_asm
    OUTPUT_OUT asm
    SOURCES AsmPlugin.cpp AsmSpec.cpp)
target_link_libraries(lightcpp_plugin_asm PRIVATE
    ${LIGHTC_KERNEL_CORE_TARGET} ${LIGHTC_KERNEL_WARNINGS_TARGET})
target_compile_definitions(lightcpp_plugin_asm PRIVATE
    LIGHTC_PLUGIN_ID="asm"
    LIGHTC_PLUGIN_VERSION="0.2.0")
