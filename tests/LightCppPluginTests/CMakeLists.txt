# LightCppPluginTests — PluginManager behaviour, the plugins-directory
# resolution, and a real QPluginLoader round-trip against the built
# DevCppPlugin DLL.

add_executable(LightCppPluginTests
    PluginManagerTests.cpp
    PluginPathsTests.cpp
    ProjectPluginTests.cpp
    LanguageServerRoutingTests.cpp
    LanguageServerAvailabilityTests.cpp
    DebuggerSupportRoutingTests.cpp
)

# The availability tests register a fake engine, which needs Q_OBJECT to be
# castable across the plugin interface.
set_target_properties(LightCppPluginTests PROPERTIES AUTOMOC ON)

# Multi-config generators (MSVC) append the configuration to
# RUNTIME_OUTPUT_DIRECTORY, so the plugins live in plugins/Debug there.
if(CMAKE_CONFIGURATION_TYPES)
    set(LIGHTCPP_TEST_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins/$<CONFIG>")
else()
    set(LIGHTCPP_TEST_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins")
endif()

target_compile_definitions(LightCppPluginTests PRIVATE
    LIGHTCPP_BUILT_PLUGIN_DIR="${LIGHTCPP_TEST_PLUGIN_DIR}"
)

target_link_libraries(LightCppPluginTests PRIVATE
    LightCppPlugin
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
        QtCppPlugin
        WxWidgetsPlugin
        # The two engines the routing tests distinguish between.
        ClangCorePlugin
        CclsPlugin
        # The debugger plugins the routing test asserts on.
        GdbPlugin
        LldbPlugin
        CdbPlugin)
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
get_filename_component(LIGHTCPP_QT_BIN_DIR
    "${Qt6Core_DIR}/../../../bin" ABSOLUTE)

# Extend PATH with ENVIRONMENT_MODIFICATION, not ENVIRONMENT: the latter is a
# semicolon-separated list, so the semicolons inside a Windows PATH would split
# it apart and drop Qt's bin. Plugins that import Qt Gui/Xml (CppBasePlugin,
# MsvcPlugin) then fail to load during the test run.
gtest_discover_tests(LightCppPluginTests
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT 60
    PROPERTIES
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${LIGHTCPP_QT_BIN_DIR}"
            "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
)
