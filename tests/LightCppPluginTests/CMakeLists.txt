# LightCppPluginTests — PluginManager behaviour, the plugins-directory
# resolution, and a real QPluginLoader round-trip against the built
# DevCppPlugin DLL.

add_executable(LightCppPluginTests
    PluginManagerTests.cpp
    PluginPathsTests.cpp
    PluginDependencyTests.cpp
    ProjectPluginTests.cpp
    LanguageServerRoutingTests.cpp
    LanguageServerAvailabilityTests.cpp
    ShellExtensionTests.cpp
    DebuggerSupportRoutingTests.cpp
    ToolchainProviderTests.cpp
    PluginShellContributionTests.cpp
    PluginStorageTests.cpp
)

# The availability tests register a fake engine, which needs Q_OBJECT to be
# castable across the plugin interface.
set_target_properties(LightCppPluginTests PROPERTIES AUTOMOC ON)

target_compile_definitions(LightCppPluginTests PRIVATE
    LIGHTCPP_BUILT_PLUGIN_DIR="${CMAKE_BINARY_DIR}/plugins"
)

target_link_libraries(LightCppPluginTests PRIVATE
    LightCppPlugin
    Qt6::Gui
    GTest::gtest_main
    LightCppWarnings
)

# ProjectPluginTests loads the real plugin DLLs out of LIGHTCPP_BUILT_PLUGIN_DIR.
# Depend on them so `cmake --build . --target LightCppPluginTests` stages them
# too; a test run without the DLLs would skip instead of exercising them.
foreach(plugin_target IN ITEMS
        DevCppPlugin
        MsvcPlugin
        GoPlugin
        RustPlugin
        PythonPlugin
        ZigPlugin
        BasicPlugin
        PascalPlugin
        QtCppPlugin
        WxWidgetsPlugin
        # The two engines the routing tests distinguish between.
        ClangCorePlugin
        CclsPlugin
        # ShellExtensionTests asserts the C++ highlighter and CMake creator.
        CppBasePlugin
        # The document languages the shell must open and highlight.
        AsmLanguagePlugin
        JsonLanguagePlugin
        YamlLanguagePlugin
        CssLanguagePlugin
        HtmlLanguagePlugin
        JavaScriptLanguagePlugin
        TypeScriptLanguagePlugin
        JavaLanguagePlugin
        IniLanguagePlugin
        # ToolchainProviderTests loads the toolchain provider for real.
        CppToolchainPlugin
        # The debugger plugins the routing test asserts on.
        GdbPlugin
        LldbPlugin
        CdbPlugin
        VsDebuggerPlugin)
    if(TARGET ${plugin_target})
        add_dependencies(LightCppPluginTests ${plugin_target})
    endif()
endforeach()

if(MINGW)
    target_link_options(LightCppPluginTests PRIVATE -static-libgcc -static-libstdc++)
endif()

if(WIN32)
    add_custom_command(TARGET LightCppPluginTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:LightCppPluginTests>
                $<TARGET_FILE_DIR:LightCppPluginTests>
        COMMAND_EXPAND_LISTS)
endif()

include(GoogleTest)

get_filename_component(LIGHTCPP_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)

gtest_discover_tests(LightCppPluginTests
    PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
)
