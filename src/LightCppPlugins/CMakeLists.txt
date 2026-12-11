# src/LightCppPlugins/ — implementation of the first-party IDE plugins.
#
# Shared-library plugins are QPluginLoader DLLs loaded once at start-up from
# <exe dir>/plugins. Lua scripts under lua/ are loaded by the app's sandboxed
# Lua host from <exe dir>/plugins/lua.
#
# The repository-level plugins/ directory is the *manifest* tree of the
# plugin-ecosystem kernel: one directory per component, each holding only
# plugin.json, which `lightcpp-pm validate` requires. C++/Lua implementation
# directories must therefore not live there — this file used to be
# plugins/CMakeLists.txt, mixed in with the manifests, and the validator
# reported every implementation directory as "missing plugin.json".

# The language/framework backends below are pure Qt Core code: they only
# parse a descriptor and locate the host tool on PATH. They build on every
# platform the IDE supports, unlike the Windows-only Dev-C++/MSVC backends.
# `metadata` defaults to the plugin's own metadata.json. Every argument after
# the target is a source: language plugins such as CxxLanguagePlugin list
# several, and dropping all but the first left their symbols undefined.
function(lightcpp_add_project_plugin target)
    set(metadata "${CMAKE_CURRENT_SOURCE_DIR}/metadata.json")
    add_library(${target} MODULE
        ${ARGN}
        ${metadata}
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
    )
    target_include_directories(${target} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugin/Include
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Support
    )
    target_link_libraries(${target} PRIVATE
        LightCppPlugin
        Qt6::Core
        LightCppWarnings
    )
    if(MINGW)
        # Same runtime model as the IDE executable: no toolchain DLLs needed.
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
    endif()
    if(TARGET lightcpp)
        add_dependencies(lightcpp ${target})
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    ${CMAKE_BINARY_DIR}/dist/plugins
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:${target}>
                    ${CMAKE_BINARY_DIR}/dist/plugins/
            COMMENT "Staging ${target} into dist/plugins"
        )
    endif()
endfunction()

# 语言插件多链接 Qt Gui：QSyntaxHighlighter / QTextDocument 属于 Gui，而不是
# Widgets —— 着色是文档能力，不需要整棵控件树。两种调用形式都接受：
#
#   lightcpp_add_language_plugin(Target a.cpp b.cpp)
#   lightcpp_add_language_plugin(Target SOURCES a.cpp b.cpp
#                                        [METADATA x.json] [PASSIVE])
#
# PASSIVE：产物不拷进 dist/plugins。PassivePlugins/ 里的测试专用插件用它，
# 否则开发机上装了 gdb 就会在插件面板里出现两个 gdb。
function(lightcpp_add_language_plugin target)
    cmake_parse_arguments(ARG "PASSIVE" "METADATA" "SOURCES" ${ARGN})
    if(ARG_SOURCES)
        set(sources ${ARG_SOURCES})
    else()
        set(sources ${ARG_UNPARSED_ARGUMENTS})
    endif()
    if(NOT sources)
        message(FATAL_ERROR
            "lightcpp_add_language_plugin(${target}) 缺少源文件")
    endif()
    if(ARG_METADATA)
        set(metadata ${ARG_METADATA})
    else()
        set(metadata "${CMAKE_CURRENT_SOURCE_DIR}/metadata.json")
    endif()
    add_library(${target} MODULE
        ${sources}
        ${metadata}
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins
    )
    target_include_directories(${target} PRIVATE
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugin/Include
        ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Support
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(${target} PRIVATE
        LightCppPlugin
        Qt6::Core
        Qt6::Gui
        LightCppWarnings
    )
    if(MINGW)
        # Same runtime model as the IDE executable: no toolchain DLLs needed.
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
    endif()
    if(TARGET lightcpp AND NOT ARG_PASSIVE)
        add_dependencies(lightcpp ${target})
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
                    ${CMAKE_BINARY_DIR}/dist/plugins
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:${target}>
                    ${CMAKE_BINARY_DIR}/dist/plugins/
            COMMENT "Staging ${target} into dist/plugins"
        )
    endif()
endfunction()

# --- C/C++ language plugins -------------------------------------------------
# CxxLanguagePlugin 只负责文件识别 / languageId / 语法着色，不含工程格式或
# 工具链知识；CppSupportPlugin 声明 cpp-base 能力并持有 C/C++ 设置；
# CppToolchainPlugin 提供编译器/调试器词汇与默认工具链预设。
add_subdirectory(CxxLanguagePlugin)
add_subdirectory(CppSupportPlugin)
add_subdirectory(CppToolchainPlugin)

# --- language servers / formatters -----------------------------------------
# Two engines, one interface: clangd and ccls coexist so the engine preference
# remains a real choice rather than a plugin swap. clang-core owns the
# clang-format command lines.
add_subdirectory(CclsPlugin)
add_subdirectory(ClangCorePlugin)

# --- debugger plugins -------------------------------------------------------
# One plugin per debugger engine, each contributing a DebuggerSupportProvider:
# the executable names that identify it and the arguments that make its output
# parseable. Built on every platform: a profile is data, and a debugger that
# is not installed is simply never resolved.
add_subdirectory(GdbPlugin)
add_subdirectory(LldbPlugin)
add_subdirectory(CdbPlugin)
# Passive copies of the same three plugins, marked so that only tests load
# them: they give DebuggerControllerTests a debugger whose plugin is really
# there, without shipping a second gdb plugin to users.
add_subdirectory(PassivePlugins)

# --- test domain ------------------------------------------------------------
# test-core is the runner's coverage reader; the four adapters below are the
# dialects: which command lists cases, which one runs a single case, how to
# read the output back.
add_subdirectory(TestCorePlugin)
add_subdirectory(GtestPlugin)
add_subdirectory(Catch2Plugin)
add_subdirectory(BoostTestPlugin)
add_subdirectory(CtestPlugin)

# --- project-format backends ------------------------------------------------
# Dev-C++ makefiles generated by this backend use cmd.exe, windres.exe
# and Windows resource/linker conventions. Do not advertise that backend on
# POSIX until it has a native makefile implementation.
if(WIN32)
    add_subdirectory(DevCppPlugin)
    # MSBuild, vswhere and the Windows SDK registry are Windows-specific.
    add_subdirectory(MsvcPlugin)
endif()

# CMake is a project backend like the rest — it just happens to be the one
# the IDE core used to implement itself.
add_subdirectory(CMakePlugin)

# --- pure descriptor backends -----------------------------------------------
add_subdirectory(GoPlugin)
add_subdirectory(RustPlugin)
add_subdirectory(PythonPlugin)
add_subdirectory(ZigPlugin)
add_subdirectory(QtCppPlugin)
add_subdirectory(WxWidgetsPlugin)
add_subdirectory(LanguageBasics)
