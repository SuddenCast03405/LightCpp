# CMakePluginTests — the CMake project backend through the real plugin DLL.
#
# Two link modes on purpose: the pure-string cases compile the plugin source
# directly (no loader, no event loop), and one case loads the built DLL through
# PluginManager to prove the interface table is wired up — a plugin that
# compiles but forgets Q_INTERFACES passes the first and fails the second.

add_executable(CMakePluginTests
    CMakeBackendTests.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CMakePlugin/CMakeProjectPlugin.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CMakePlugin/CMakeProjectPlugin.hpp
)

set_target_properties(CMakePluginTests PROPERTIES AUTOMOC ON)

# Multi-config generators (MSVC) append the configuration to
# RUNTIME_OUTPUT_DIRECTORY, so the plugins live in plugins/Debug there.
if(CMAKE_CONFIGURATION_TYPES)
    set(LIGHTCPP_TEST_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins/$<CONFIG>")
else()
    set(LIGHTCPP_TEST_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins")
endif()

target_compile_definitions(CMakePluginTests PRIVATE
    LIGHTCPP_BUILT_PLUGIN_DIR="${LIGHTCPP_TEST_PLUGIN_DIR}"
)

target_include_directories(CMakePluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CMakePlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Support
    ${CMAKE_SOURCE_DIR}/src/LightCppProject/Include
)

target_link_libraries(CMakePluginTests PRIVATE
    GTest::gtest_main
    LightCppPlugin
    LightCppProject
    Qt6::Core
    Qt6::Xml
    LightCppWarnings
)

if(TARGET CMakePlugin)
    add_dependencies(CMakePluginTests CMakePlugin)
endif()

add_test(NAME CMakePluginTests COMMAND CMakePluginTests)
