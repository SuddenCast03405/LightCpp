# plugins/ide/ — first-party IDE plugin *implementations*.
#
# The manifest for each plugin stays under `manifests/<id>/plugin.json`; this
# directory holds the code that makes the manifest true. Keeping the two
# apart is what lets `lightcpp-pm validate --strict` treat every entry under
# `manifests/` as a manifest.
#
# Shared-library plugins are QPluginLoader modules loaded once at start-up
# from <exe dir>/plugins. Lua scripts under lua/ are loaded by the app's
# sandboxed Lua host from <exe dir>/plugins/lua.

set(LIGHTCPP_IDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(LIGHTCPP_SUPPORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Support")

# A language plugin also needs Qt Gui: QSyntaxHighlighter and QTextDocument
# live there, and highlighting is a document capability rather than a widget
# one, so Widgets stays out of the dependency list.
function(lightcpp_add_language_plugin target)
    # PASSIVE: the plugin must never be staged into dist/plugins, even when a
    # debugger happens to be installed on the build machine. Used for the
    # reference plugins in PassivePlugins/ whose only job is to let the test
    # suite exercise the debugger dialect against a real debugger binary.
    cmake_parse_arguments(ARG "PASSIVE" "METADATA" "SOURCES" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "lightcpp_add_language_plugin(${target}) needs SOURCES")
    endif()
    if(ARG_METADATA)
        set(_metadata ${ARG_METADATA})
    else()
        set(_metadata ${CMAKE_CURRENT_SOURCE_DIR}/metadata.json)
    endif()
    add_library(${target} MODULE
        ${ARG_SOURCES}
        ${_metadata}
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        RUNTIME_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
        LIBRARY_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
    )
    target_include_directories(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_INCLUDE_DIR}
        ${LIGHTCPP_PROJECT_INCLUDE_DIR}
        ${LIGHTCPP_SUPPORT_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_TARGET}
        Qt6::Core
        Qt6::Gui
        ${LIGHTCPP_WARNINGS_TARGET}
    )
    if(MINGW)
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

# A widget plugin owns real QWidgets: the editor-top bar, status-bar
# contributions, menu-bar buttons and side panels all return them. Those
# interfaces live in the same SDK headers, but the plugin needs Qt Widgets
# (and, for the judge-style plugins this variant is for, Qt Network) linked.
function(lightcpp_add_widget_plugin target)
    cmake_parse_arguments(ARG "" "METADATA" "SOURCES" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "lightcpp_add_widget_plugin(${target}) needs SOURCES")
    endif()
    if(ARG_METADATA)
        set(_metadata ${ARG_METADATA})
    else()
        set(_metadata ${CMAKE_CURRENT_SOURCE_DIR}/metadata.json)
    endif()
    add_library(${target} MODULE
        ${ARG_SOURCES}
        ${_metadata}
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        RUNTIME_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
        LIBRARY_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
    )
    target_include_directories(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_INCLUDE_DIR}
        ${LIGHTCPP_PROJECT_INCLUDE_DIR}
        ${LIGHTCPP_SUPPORT_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_TARGET}
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        ${LIGHTCPP_WARNINGS_TARGET}
    )
    if(MINGW)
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

# The language/framework backends below are pure Qt Core code: they only
# parse a descriptor and locate the host tool on PATH. They build on every
# platform the IDE supports, unlike the Windows-only Dev-C++/MSVC backends.
function(lightcpp_add_project_plugin target source)
    add_library(${target} MODULE
        ${source}
        metadata.json
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        RUNTIME_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
        LIBRARY_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
    )
    target_include_directories(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_INCLUDE_DIR}
        ${LIGHTCPP_PROJECT_INCLUDE_DIR}
        ${LIGHTCPP_SUPPORT_DIR}
    )
    target_link_libraries(${target} PRIVATE
        ${LIGHTCPP_PLUGIN_TARGET}
        Qt6::Core
        Qt6::Gui
        ${LIGHTCPP_WARNINGS_TARGET}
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

# --- C/C++ language plugins -------------------------------------------------
# cpp-base owns the keyword table, the token scanner and the highlighter.
# Disabling it leaves the editor in plain text, which is the intended
# degradation now that the IDE core no longer carries a C++ grammar.
add_subdirectory(CppBasePlugin)
# The small language plugins (JSON, YAML, CSS, HTML, JavaScript, TypeScript,
# Java) share one implementation: a descriptor with extensions, a
# highlighter and the LSP server to launch. They used to sit in this tree
# without an add_subdirectory() call, so their DLLs were never produced.
add_subdirectory(LanguageBasics)

# Dedicated Markdown C++ plugin (replaces the minimal LanguageBasics stub).
add_subdirectory(MarkdownPlugin)
# cpp-toolchain owns the tool vocabulary, the default GCC/Clang presets and
# the VS Code style C/C++ settings page (compiler path, ABI, standards, flags,
# clangd, clang-format, clang-tidy). The core reads it through
# ToolchainProvider, so disabling it removes the C/C++ settings page and the
# compiler description without touching any other language.
add_subdirectory(CppToolchainPlugin)
# Two engines, one interface: clangd and ccls coexist so the engine preference
# remains a real choice rather than a plugin swap.
add_subdirectory(CclsPlugin)
# clang-core owns the clang-format command lines. Disabling it leaves the
# Format actions reporting "no formatter installed", which is accurate: the
# IDE no longer knows how to invoke clang-format by itself.
add_subdirectory(ClangCorePlugin)

# --- debugger plugins -------------------------------------------------------
# One plugin per debugger engine, each contributing a DebuggerSupportProvider:
# the executable names that identify it and the arguments that make its output
# parseable. The session (process, MI commands, breakpoint bookkeeping) stays
# in the host, which is why these plugins need nothing but Qt Core. Built on
# every platform: a profile is data, and a debugger that is not installed is
# simply never resolved.
add_subdirectory(GdbPlugin)
add_subdirectory(LldbPlugin)
add_subdirectory(CdbPlugin)
# DAP adapters: the plugin supplies the profile; the host owns the protocol.
add_subdirectory(JsDebugPlugin)
# vsdbg speaks DAP on stdio, unlike the three TCP adapters above.
add_subdirectory(VsDebuggerPlugin)
# Passive copies of the same three plugins, marked so that only tests load
# them: they give DebuggerControllerTests a debugger whose plugin is really
# there, without shipping a second gdb plugin to users.
add_subdirectory(PassivePlugins)

# --- test domain ------------------------------------------------------------
# test-core is the runner's coverage reader (the explorer itself is host code,
# like build-core and docs-core). The four adapters below are the dialects:
# which command lists cases, which one runs a single case, how to read the
# output back. Disabling all of them leaves "Run All" working on a plain
# executable and nothing to pick from the tree, which is the honest
# degradation — the IDE does not know any framework by itself.
add_subdirectory(TestCorePlugin)
add_subdirectory(GtestPlugin)
add_subdirectory(Catch2Plugin)
add_subdirectory(BoostTestPlugin)
add_subdirectory(CtestPlugin)

# --- project-format backends ------------------------------------------------
# Dev-C++ makefiles generated by this backend use cmd.exe, windres.exe and
# Windows resource/linker conventions. Do not advertise that backend on
# POSIX until it has a native makefile implementation.
if(WIN32)
    add_subdirectory(DevCppPlugin)
    # MSBuild, vswhere and the Windows SDK registry are Windows-specific.
    add_subdirectory(MsvcPlugin)
endif()

# CMake is a project backend like the rest — it just happens to be the one
# the IDE core used to implement itself. Its absence now means "CMake folders
# are ordinary folders", which is the same degradation as any other format.
add_subdirectory(CMakePlugin)
# compile_commands.json import and generation, and the user-defined build
# command: both are build backends without a project format of their own.
add_subdirectory(CompileCommandsPlugin)
add_subdirectory(CustomCommandPlugin)

# The declarative build systems whose project file is just a descriptor:
# Maven/Gradle/Ant, npm/pnpm/Yarn/Bun, Vite, Webpack, TypeScript, SWC, Make,
# Meson, Ninja, Bazel and Xcode. Keeping them in one table-backed plugin is
# what lets the manifests' buildSystems entries open without one DLL per
# command line.
add_subdirectory(BuildSystemsPlugin)
add_subdirectory(GoPlugin)
add_subdirectory(RustPlugin)
add_subdirectory(PythonPlugin)
add_subdirectory(ZigPlugin)
# BASIC/FreeBASIC and Pascal/Object Pascal are full language plugins: a
# project backend, highlighting, language server, formatter and diagnostic
# grammar, matching the shape of the C/C++ and Rust/Zig plugins.
add_subdirectory(BasicPlugin)
add_subdirectory(PascalPlugin)
add_subdirectory(QtCppPlugin)
add_subdirectory(WxWidgetsPlugin)
