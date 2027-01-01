# LanguageToolsTests — the formatter command table and the diagnostic
# grammars the language plugins register. Header-only dependencies
# (plugins/ide/Support), so no plugin shared library has to be built or
# loaded; that is what makes the command lines testable without gofmt,
# rustfmt, prettier or a JDK on the machine.

add_executable(LanguageToolsTests
    LanguageToolsTests.cpp
)

target_include_directories(LanguageToolsTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/Support
)

target_link_libraries(LanguageToolsTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME LanguageToolsTests COMMAND LanguageToolsTests)
