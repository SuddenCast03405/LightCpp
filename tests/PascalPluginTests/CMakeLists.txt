# PascalPluginTests — the pure decisions behind the Pascal plugin: fpc
# diagnostics, both comment spellings, .lpi/.lpr/.pas project parsing, fpc
# build arguments and the ptop/JCF/pasfmt command lines.

add_executable(PascalPluginTests
    PascalPluginTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalDiagnosticsParser.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalDiagnosticsParser.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalFormatter.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalFormatter.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalProject.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalProject.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalTokenScan.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin/PascalTokenScan.hpp
)

target_include_directories(PascalPluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/PascalPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/Support
)

target_link_libraries(PascalPluginTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME PascalPluginTests COMMAND PascalPluginTests)
