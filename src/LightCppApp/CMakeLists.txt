# LightCppApp — IDE GUI application (Qt6 Widgets)

set(LIGHTCPP_APP_SOURCES
    main.cpp
    Include/LightCpp/App/BatchFormatter.hpp
    Include/LightCpp/App/CodeEditor.hpp
    Include/LightCpp/App/CodeFormatter.hpp
    Include/LightCpp/App/CompletionPopup.hpp
    Include/LightCpp/App/ConsoleDecoder.hpp
    Include/LightCpp/App/DefaultSettings.hpp
    Include/LightCpp/App/DebuggerController.hpp
    Include/LightCpp/App/AnalysisPanel.hpp
    Include/LightCpp/App/CommandPalette.hpp
    Include/LightCpp/App/Debug/DapProtocol.hpp
    Include/LightCpp/App/Debug/DebugBreakpoints.hpp
    Include/LightCpp/App/Debug/DebuggerSettings.hpp
    Include/LightCpp/App/Debug/DebugViews.hpp
    Include/LightCpp/App/Debug/DebugViewsModel.hpp
    Include/LightCpp/App/Debug/GdbMi.hpp
    Include/LightCpp/App/DebugViewsPanel.hpp
    Include/LightCpp/App/MarkdownPreviewDialog.hpp
    Include/LightCpp/App/TerminalWidget.hpp
    Include/LightCpp/App/TestExplorerPanel.hpp
    Include/LightCpp/App/AttachDialog.hpp
    Include/LightCpp/App/DebugInspector.hpp
    Include/LightCpp/App/DebugLogWindow.hpp
    Include/LightCpp/App/DebugView.hpp
    Include/LightCpp/App/TestController.hpp
    Include/LightCpp/App/TestExplorer.hpp
    Include/LightCpp/App/FileExplorer.hpp
    Include/LightCpp/App/FileOperations.hpp
    Include/LightCpp/App/ProjectManager.hpp
    Include/LightCpp/App/FindBar.hpp
    Include/LightCpp/App/FindScan.hpp
    Include/LightCpp/App/GitClient.hpp
    Include/LightCpp/App/GitInitWizard.hpp
    Include/LightCpp/App/GitBranchDialog.hpp
    Include/LightCpp/App/GitHistoryDialog.hpp
    Include/LightCpp/App/GitCommandPolicy.hpp
    Include/LightCpp/App/KitToolchainOptions.hpp
    Include/LightCpp/App/LspResponse.hpp
    Include/LightCpp/App/MsvcNames.hpp
    Include/LightCpp/App/LanguageServerClient.hpp
    Include/LightCpp/App/LibClangCompleter.hpp
    Include/LightCpp/App/LspLocationsDialog.hpp
    Include/LightCpp/App/MsvcToolchain.hpp
    Include/LightCpp/App/AboutInfo.hpp
    Include/LightCpp/App/CustomTitleBar.hpp
    Include/LightCpp/App/IconRail.hpp
    Include/LightCpp/App/SurfaceCompositor.hpp
    Include/LightCpp/App/OutputPanel.hpp
    Include/LightCpp/App/PluginSettingsPage.hpp
    Include/LightCpp/App/MainWindow.hpp
    Include/LightCpp/App/ProjectFileFilters.hpp
    Include/LightCpp/App/TabTitles.hpp
    Include/LightCpp/App/Theme.hpp
    Include/LightCpp/App/WindowTitle.hpp
    Include/LightCpp/App/Translation.hpp
    Include/LightCpp/App/ProcessShutdown.hpp
    Include/LightCpp/App/ProcessTree.hpp
    Include/LightCpp/App/ProjectSearchDialog.hpp
    Include/LightCpp/App/ProjectScaffolding.hpp
    Include/LightCpp/App/ProjectWizard.hpp
    Include/LightCpp/App/SettingsDialog.hpp
    Include/LightCpp/App/CompileCommandDialog.hpp
    Include/LightCpp/App/StartupPage.hpp
    Include/LightCpp/App/ToolchainHeaders.hpp
    Include/LightCpp/App/ToolchainPaths.hpp
    Source/BatchFormatter.cpp
    Source/CodeEditor.cpp
    Source/CodeFormatter.cpp
    Source/CompileCommandDialog.cpp
    Source/CompileDatabase.cpp
    Source/CompileDatabaseWatch.cpp
    Source/CompletionPopup.cpp
    Source/ConsoleDecoder.cpp
    Source/CustomTitleBar.cpp
    Source/SurfaceCompositor.cpp
    Source/DefaultSettings.cpp
    Source/DebuggerController.cpp
    Source/AnalysisPanel.cpp
    Source/CommandPalette.cpp
    Source/NotificationCenter.cpp
    Include/LightCpp/App/NotificationCenter.hpp
    Source/Debug/DapProtocol.cpp
    Source/Debug/DebugBreakpoints.cpp
    Source/Debug/DebuggerSettings.cpp
    Source/Debug/DebugViews.cpp
    Source/Debug/DebugViewsModel.cpp
    Source/Debug/GdbMi.cpp
    Source/DebugViewsPanel.cpp
    Source/MarkdownPreviewDialog.cpp
    Source/TerminalWidget.cpp
    Source/TestExplorerPanel.cpp
    Source/AttachDialog.cpp
    Source/DebugInspector.cpp
    Source/DebugLogWindow.cpp
    Source/DebugView.cpp
    Source/TestController.cpp
    Source/TestExplorer.cpp
    Source/FileExplorer.cpp
    Source/FileOperations.cpp
    Source/ProjectManager.cpp
    Source/FindBar.cpp
    Source/FindScan.cpp
    Source/GitClient.cpp
    Source/GitCommandPolicy.cpp
    Source/GitInitWizard.cpp
    Source/GitBranchDialog.cpp
    Source/GitHistoryDialog.cpp
    Source/KitToolchainOptions.cpp
    Source/LegacyLanguageService.cpp
    Source/LspResponse.cpp
    Source/MsvcNames.cpp
    Source/LanguageServerClient.cpp
    Source/LibClangCompleter.cpp
    Source/LspLocationsDialog.cpp
    Source/MsvcToolchain.cpp
    Source/AboutInfo.cpp
    Source/IconRail.cpp
    Source/OutputPanel.cpp
    Source/PluginSettingsPage.cpp
    Source/MainWindow.cpp
    Source/ProjectFileFilters.cpp
    Source/TabTitles.cpp
    Source/RunConfiguration.cpp
    Include/LightCpp/App/RunConfiguration.hpp
    Source/Theme.cpp
    Source/WindowTitle.cpp
    Source/Translation.cpp
    Source/ProcessShutdown.cpp
    Source/ProcessTree.cpp
    ${LIGHTCPP_PROCESS_TREE_PLATFORM_SOURCE}
    Source/ProjectSearchDialog.cpp
    Source/ProjectScaffolding.cpp
    Source/ProjectWizard.cpp
    Source/SettingsDialog.cpp
    Source/StartupPage.cpp
    Source/TerminalLaunch.cpp
    Source/TextColumns.cpp
    Source/ToolchainPaths.cpp
)

# LibClangCompleter uses the stable C API declarations but resolves the
# shared library at runtime. Headers may live under a versioned LLVM prefix
# (e.g. /usr/lib/llvm-XX/include), so discover them instead of assuming the
# compiler's default include path contains clang-c/Index.h.
find_path(LIGHTCPP_CLANG_C_INCLUDE_DIR clang-c/Index.h
    HINTS
        "${LLVM_ROOT}/include"
        "${CLANG_ROOT}/include"
        "$ENV{LLVM_ROOT}/include"
        "$ENV{CLANG_ROOT}/include"
)
if(NOT LIGHTCPP_CLANG_C_INCLUDE_DIR)
    find_program(LIGHTCPP_LLVM_CONFIG
        NAMES llvm-config llvm-config-22 llvm-config-21 llvm-config-20
              llvm-config-19 llvm-config-18 llvm-config-17 llvm-config-16
              llvm-config-15 llvm-config-14)
    if(LIGHTCPP_LLVM_CONFIG)
        execute_process(
            COMMAND "${LIGHTCPP_LLVM_CONFIG}" --includedir
            OUTPUT_VARIABLE LIGHTCPP_LLVM_INCLUDE_DIR
            OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE LIGHTCPP_LLVM_CONFIG_RESULT
        )
        if(LIGHTCPP_LLVM_CONFIG_RESULT EQUAL 0)
            find_path(LIGHTCPP_CLANG_C_INCLUDE_DIR clang-c/Index.h
                HINTS "${LIGHTCPP_LLVM_INCLUDE_DIR}")
        endif()
    endif()
endif()
if(NOT LIGHTCPP_CLANG_C_INCLUDE_DIR)
    message(FATAL_ERROR
        "clang-c/Index.h was not found. Install the Clang development headers "
        "or set LLVM_ROOT to the LLVM installation prefix.")
endif()

add_executable(lightcpp ${LIGHTCPP_APP_SOURCES})

# ---------------------------------------------------------------------------
# About box facts, captured at configure time.
#
# Help > About must not probe anything at runtime: the values below describe
# the toolchain and Qt build that produced this executable, so they are
# recorded once here and compiled into LightCppBuildInfo.hpp.
# ---------------------------------------------------------------------------
set(LIGHTCPP_ABOUT_COMPILER_ID "${CMAKE_CXX_COMPILER_ID}")
if(LIGHTCPP_ABOUT_COMPILER_ID STREQUAL "GNU")
    set(LIGHTCPP_ABOUT_COMPILER_NAME "GCC")
elseif(LIGHTCPP_ABOUT_COMPILER_ID STREQUAL "AppleClang")
    set(LIGHTCPP_ABOUT_COMPILER_NAME "Apple Clang")
else()
    set(LIGHTCPP_ABOUT_COMPILER_NAME "${LIGHTCPP_ABOUT_COMPILER_ID}")
endif()

set(LIGHTCPP_ABOUT_COMPILER_FRONTEND "${CMAKE_CXX_COMPILER_FRONTEND_VARIANT}")
if(LIGHTCPP_ABOUT_COMPILER_ID STREQUAL "MSVC"
   OR LIGHTCPP_ABOUT_COMPILER_FRONTEND STREQUAL "MSVC")
    set(LIGHTCPP_ABOUT_MSVC ON)
else()
    set(LIGHTCPP_ABOUT_MSVC OFF)
endif()

if(LIGHTCPP_ABOUT_MSVC)
    set(LIGHTCPP_ABOUT_PROBE_ARGS "")
    set(LIGHTCPP_ABOUT_PROBE_TITLE "Compiler output")
else()
    set(LIGHTCPP_ABOUT_PROBE_ARGS "-v")
    set(LIGHTCPP_ABOUT_PROBE_TITLE "Compiler -v output")
endif()

execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" ${LIGHTCPP_ABOUT_PROBE_ARGS}
    OUTPUT_VARIABLE LIGHTCPP_ABOUT_PROBE_STDOUT
    ERROR_VARIABLE LIGHTCPP_ABOUT_PROBE_STDERR
    RESULT_VARIABLE LIGHTCPP_ABOUT_PROBE_RESULT
    TIMEOUT 10
)
set(LIGHTCPP_ABOUT_COMPILER_PROBE
    "${LIGHTCPP_ABOUT_PROBE_STDOUT}${LIGHTCPP_ABOUT_PROBE_STDERR}")
string(REPLACE "\r\n" "\n" LIGHTCPP_ABOUT_COMPILER_PROBE
       "${LIGHTCPP_ABOUT_COMPILER_PROBE}")
string(STRIP "${LIGHTCPP_ABOUT_COMPILER_PROBE}"
       LIGHTCPP_ABOUT_COMPILER_PROBE)
if(LIGHTCPP_ABOUT_COMPILER_PROBE STREQUAL "")
    set(LIGHTCPP_ABOUT_COMPILER_PROBE "compiler produced no output")
endif()

if(LIGHTCPP_ABOUT_MSVC)
    set(LIGHTCPP_ABOUT_CXX_ABI "MSVC ABI (MSVC STL)")
elseif(MINGW)
    set(LIGHTCPP_ABOUT_CXX_ABI "Itanium C++ ABI (libstdc++)")
elseif(APPLE)
    set(LIGHTCPP_ABOUT_CXX_ABI "Itanium C++ ABI (libc++)")
elseif(LIGHTCPP_ABOUT_COMPILER_ID STREQUAL "GNU")
    set(LIGHTCPP_ABOUT_CXX_ABI "Itanium C++ ABI (libstdc++)")
elseif(LIGHTCPP_ABOUT_COMPILER_ID MATCHES "Clang")
    set(LIGHTCPP_ABOUT_CXX_ABI "Itanium C++ ABI (libstdc++)")
else()
    set(LIGHTCPP_ABOUT_CXX_ABI "unknown C++ ABI")
endif()
math(EXPR LIGHTCPP_ABOUT_BITS "${CMAKE_SIZEOF_VOID_P} * 8")
set(LIGHTCPP_ABOUT_QT_ABI "${LIGHTCPP_ABOUT_CXX_ABI} · ${LIGHTCPP_ABOUT_BITS}-bit")
set(LIGHTCPP_ABOUT_COMPILER_ABI "${LIGHTCPP_ABOUT_QT_ABI}")

set(LIGHTCPP_ABOUT_TARGET "${CMAKE_SYSTEM_PROCESSOR}")
if(NOT CMAKE_SYSTEM_NAME STREQUAL "")
    set(LIGHTCPP_ABOUT_TARGET "${LIGHTCPP_ABOUT_TARGET} (${CMAKE_SYSTEM_NAME})")
endif()
if(LIGHTCPP_ABOUT_TARGET STREQUAL "")
    set(LIGHTCPP_ABOUT_TARGET "unknown")
endif()

if(Qt6Core_VERSION)
    set(LIGHTCPP_ABOUT_QT_VERSION "${Qt6Core_VERSION}")
else()
    set(LIGHTCPP_ABOUT_QT_VERSION "${Qt6_VERSION}")
endif()

function(_lightcpp_append_about_define out_var macro_name raw_value)
    set(_escaped "${raw_value}")
    string(REPLACE "\\" "\\\\" _escaped "${_escaped}")
    string(REPLACE "\"" "\\\"" _escaped "${_escaped}")
    string(REPLACE "\r\n" "\\n" _escaped "${_escaped}")
    string(REPLACE "\r" "\\n" _escaped "${_escaped}")
    string(REPLACE "\n" "\\n" _escaped "${_escaped}")
    set(_content "${${out_var}}#define ${macro_name} \"${_escaped}\"\n")
    set(${out_var} "${_content}" PARENT_SCOPE)
endfunction()

set(LIGHTCPP_ABOUT_HEADER
    "#pragma once\n\n// Generated at configure time. Do not edit.\n")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_APP_VERSION "${PROJECT_VERSION}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_QT_VERSION "${LIGHTCPP_ABOUT_QT_VERSION}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_QT_ABI "${LIGHTCPP_ABOUT_QT_ABI}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_COMPILER_NAME "${LIGHTCPP_ABOUT_COMPILER_NAME}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_COMPILER_VERSION "${CMAKE_CXX_COMPILER_VERSION}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_COMPILER_ABI "${LIGHTCPP_ABOUT_COMPILER_ABI}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_COMPILER_TARGET "${LIGHTCPP_ABOUT_TARGET}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_COMPILER_PATH "${CMAKE_CXX_COMPILER}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_PROBE_TITLE "${LIGHTCPP_ABOUT_PROBE_TITLE}")
_lightcpp_append_about_define(LIGHTCPP_ABOUT_HEADER LIGHTCPP_ABOUT_COMPILER_PROBE "${LIGHTCPP_ABOUT_COMPILER_PROBE}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/LightCppBuildInfo.hpp"
     "${LIGHTCPP_ABOUT_HEADER}")

# Enable MOC for Q_OBJECT classes in headers.
set_target_properties(lightcpp PROPERTIES AUTOMOC ON)

target_include_directories(lightcpp PRIVATE
    ${LIGHTCPP_CLANG_C_INCLUDE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Include
    ${CMAKE_SOURCE_DIR}/src/LightCppCore/Include
    ${CMAKE_SOURCE_DIR}/src/LightCppLua/Include
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugin/Include
    ${CMAKE_SOURCE_DIR}/src/LightCppProject/Include
    ${CMAKE_SOURCE_DIR}/src/LightCppSettings/Include
    ${CMAKE_SOURCE_DIR}/src/LightCppText/Include
)

target_link_libraries(lightcpp PRIVATE
    LightCppCore
    LightCppLua
    LightCppPlugin
    LightCppProject
    LightCppSettings
    LightCppText
    LightCppTesting
    LightCppWorkbench
    Qt6::Widgets
    Qt6::Network
    $<$<PLATFORM_ID:Windows>:dwmapi>
    LightCppWarnings
)

# Translations: compile the .ts at build time with lrelease when Qt's
# Linguist tools are installed, so editing the .ts and rebuilding updates
# dist/translations even when the executable itself does not relink. Without
# lrelease, fall back to the checked-in .qm.
set(LIGHTCPP_TRANSLATION_TS
    ${CMAKE_CURRENT_SOURCE_DIR}/translations/lightcpp_zh_CN.ts)
set(LIGHTCPP_TRANSLATION_QM_SOURCE
    ${CMAKE_CURRENT_SOURCE_DIR}/translations/lightcpp_zh_CN.qm)
set(LIGHTCPP_TRANSLATION_QM_BUILT
    ${CMAKE_CURRENT_BINARY_DIR}/translations/lightcpp_zh_CN.qm)
find_program(LIGHTCPP_LRELEASE_EXECUTABLE
    NAMES lrelease lrelease6 lrelease-qt6
    HINTS "${QT6_INSTALL_PREFIX}/bin" "${CMAKE_PREFIX_PATH}/bin")
if(LIGHTCPP_LRELEASE_EXECUTABLE)
    add_custom_command(
        OUTPUT ${LIGHTCPP_TRANSLATION_QM_BUILT}
        COMMAND ${CMAKE_COMMAND} -E make_directory
                ${CMAKE_CURRENT_BINARY_DIR}/translations
        COMMAND ${LIGHTCPP_LRELEASE_EXECUTABLE} -silent
                ${LIGHTCPP_TRANSLATION_TS}
                -qm ${LIGHTCPP_TRANSLATION_QM_BUILT}
        COMMAND ${CMAKE_COMMAND} -E make_directory
                ${CMAKE_BINARY_DIR}/dist/translations
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${LIGHTCPP_TRANSLATION_QM_BUILT}
                ${CMAKE_BINARY_DIR}/dist/translations/
        DEPENDS ${LIGHTCPP_TRANSLATION_TS}
        COMMENT "Compiling lightcpp_zh_CN.ts"
        VERBATIM)
    add_custom_target(lightcpp_translations ALL
        DEPENDS ${LIGHTCPP_TRANSLATION_QM_BUILT})
    add_dependencies(lightcpp lightcpp_translations)
    set(LIGHTCPP_TRANSLATION_QM ${LIGHTCPP_TRANSLATION_QM_BUILT})
else()
    message(STATUS "lrelease not found: staging the prebuilt lightcpp_zh_CN.qm")
    set(LIGHTCPP_TRANSLATION_QM ${LIGHTCPP_TRANSLATION_QM_SOURCE})
endif()

find_program(LIGHTCPP_LUPDATE_EXECUTABLE
    NAMES lupdate lupdate6 lupdate-qt6
    HINTS "${QT6_INSTALL_PREFIX}/bin" "${CMAKE_PREFIX_PATH}/bin")
if(LIGHTCPP_LUPDATE_EXECUTABLE)
    add_custom_target(lightcpp_update_translations
        COMMAND ${LIGHTCPP_LUPDATE_EXECUTABLE} -locations relative
                ${CMAKE_CURRENT_SOURCE_DIR}/Source
                ${CMAKE_CURRENT_SOURCE_DIR}/Include
                ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin
                ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics
                ${CMAKE_SOURCE_DIR}/plugins/ide/MarkdownPlugin
                -ts ${LIGHTCPP_TRANSLATION_TS}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Updating translations/lightcpp_zh_CN.ts"
        VERBATIM)
endif()

# Staging: copy the exe to dist/ for easy running.
set(LIGHTCPP_DIST_DIR ${CMAKE_BINARY_DIR}/dist)
add_custom_command(TARGET lightcpp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${LIGHTCPP_DIST_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:lightcpp> ${LIGHTCPP_DIST_DIR}/
    COMMAND ${CMAKE_COMMAND} -E make_directory ${LIGHTCPP_DIST_DIR}/translations
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${LIGHTCPP_TRANSLATION_QM}
            ${LIGHTCPP_DIST_DIR}/translations/
)

# Lua plugins stage into dist/plugins/lua, where the sandboxed host scans.
# (Same directory scope as the lightcpp target — CMake requires it.)
file(GLOB LIGHTCPP_LUA_PLUGINS "${CMAKE_SOURCE_DIR}/plugins/ide/lua/*.lua")
foreach(script ${LIGHTCPP_LUA_PLUGINS})
    add_custom_command(TARGET lightcpp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
                ${LIGHTCPP_DIST_DIR}/plugins/lua
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${script} ${LIGHTCPP_DIST_DIR}/plugins/lua/
        COMMENT "Staging ${script} into dist/plugins/lua"
    )
endforeach()

# WinDeployQt: auto-deploy Qt DLLs next to the exe.
# LIGHTCPP_DEPLOY_QT=OFF skips it: the deployment step needs a working pipe and
# a writable Qt install, neither of which a CI runner should have to provide,
# and no test binary depends on the deployed copy.
if(WIN32 AND LIGHTCPP_DEPLOY_QT)
    find_program(WINDOWS_DEPLOY_QT NAMES windeployqt6 windeployqt
        HINTS ${CMAKE_PREFIX_PATH}/bin $ENV{PATH})
    if(WINDOWS_DEPLOY_QT)
        add_custom_command(TARGET lightcpp POST_BUILD
            COMMAND ${WINDOWS_DEPLOY_QT}
                    --no-translations
                    --no-system-d3d-compiler
                    --no-opengl-sw
                    --release
                    ${LIGHTCPP_DIST_DIR}/$<TARGET_FILE_NAME:lightcpp>
            COMMENT "Deploying Qt DLLs via windeployqt"
        )
    endif()
endif()

# Static-link the C++ runtime so the exe doesn't need UCRT DLLs in the sandbox.
if(MINGW)
    target_link_options(lightcpp PRIVATE -static-libgcc -static-libstdc++)
endif()

install(TARGETS lightcpp RUNTIME DESTINATION bin)
