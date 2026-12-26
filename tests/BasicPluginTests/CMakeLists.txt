# BasicPluginTests — the pure decisions behind the BASIC plugin: fbc
# diagnostics, the token scan, project parsing/build arguments and the
# fbformat command lines. No fbc/fbformat binary or event loop is needed.

add_executable(BasicPluginTests
    BasicPluginTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicDiagnosticsParser.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicDiagnosticsParser.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicFormatter.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicFormatter.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicProject.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicProject.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicTokenScan.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin/BasicTokenScan.hpp
)

target_include_directories(BasicPluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/BasicPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/Support
)

target_link_libraries(BasicPluginTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME BasicPluginTests COMMAND BasicPluginTests)
