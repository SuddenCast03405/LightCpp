# ClangCorePluginTests — the two command lines the plugin owns: clang-format's
# and clangd's.
#
# Pure string assertions: no clang-format / clangd binary, no event loop, no
# GUI. The launch tests do write compile_flags.txt, but into a QTemporaryDir —
# that file is the plugin's output and its content is the assertion.

add_executable(ClangCorePluginTests
    ClangConfigDiscoveryTests.cpp
    ClangFormatFormatterTests.cpp
    ClangToolingTests.cpp
    ClangdLanguageServerTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangFormatConfig.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangFormatConfig.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangTidyRunner.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangTidyRunner.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/CompileDatabase.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/CompileDatabase.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangConfigDiscovery.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangConfigDiscovery.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangFormatFormatter.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangFormatFormatter.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangdLanguageServer.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangdLanguageServer.hpp
)

set_target_properties(ClangCorePluginTests PROPERTIES AUTOMOC ON)

target_include_directories(ClangCorePluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin
)

target_link_libraries(ClangCorePluginTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME ClangCorePluginTests COMMAND ClangCorePluginTests)
