# CMakePluginTests — the CMake project backend through the real plugin DLL.
#
# Two link modes on purpose: the pure-string cases compile the plugin source
# directly (no loader, no event loop), and one case loads the built DLL through
# PluginManager to prove the interface table is wired up — a plugin that
# compiles but forgets Q_INTERFACES passes the first and fails the second.

add_executable(CMakePluginTests
    CMakeBackendTests.cpp
    CMakeExtrasTests.cpp
    CMakeCacheTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin/CMakeCache.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin/CMakeCache.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin/CMakeExtras.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin/CMakeExtras.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin/CMakeProjectPlugin.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin/CMakeProjectPlugin.hpp
)

set_target_properties(CMakePluginTests PROPERTIES AUTOMOC ON)

target_compile_definitions(CMakePluginTests PRIVATE
    LIGHTCPP_BUILT_PLUGIN_DIR="${CMAKE_BINARY_DIR}/plugins"
)

target_include_directories(CMakePluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/CMakePlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/Support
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
