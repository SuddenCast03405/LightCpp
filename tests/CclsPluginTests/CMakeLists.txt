# CclsPluginTests — ccls' --init policy.
#
# No ccls binary and no event loop: the plugin's contract is the launch it
# returns, and the JSON in it is parsed back rather than string-compared.

add_executable(CclsPluginTests
    CclsLanguageServerTests.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CclsPlugin/CclsLanguageServer.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CclsPlugin/CclsLanguageServer.hpp
)

target_include_directories(CclsPluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CclsPlugin
)

target_link_libraries(CclsPluginTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME CclsPluginTests COMMAND CclsPluginTests)
