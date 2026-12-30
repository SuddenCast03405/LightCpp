# CppToolchainPluginTests — compiler discovery and health checks.

add_executable(CppToolchainPluginTests
    CppToolchainScanTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppToolchainPlugin/CppToolchainScan.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppToolchainPlugin/CppToolchainScan.hpp
)

target_include_directories(CppToolchainPluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppToolchainPlugin
)

target_link_libraries(CppToolchainPluginTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME CppToolchainPluginTests COMMAND CppToolchainPluginTests)
