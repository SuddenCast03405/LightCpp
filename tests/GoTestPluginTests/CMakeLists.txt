# GoTestPluginTests — go test output parsing.

add_executable(GoTestPluginTests
    GoTestProviderTests.cpp
    CargoTestProviderTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/GoTestPlugin/GoTestProvider.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/RustTestPlugin/CargoTestProvider.cpp
)

target_include_directories(GoTestPluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/GoTestPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/RustTestPlugin
)

target_link_libraries(GoTestPluginTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME GoTestPluginTests COMMAND GoTestPluginTests)
