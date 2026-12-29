# MarkdownPluginTests — headless unit tests for MarkdownPlugin's pure core:
# block/inline scanning, YAML front-matter, fenced code blocks, heading outline,
# document statistics, HTML escaping / safe URL rendering, and markdownlint
# diagnostic parsing.

add_executable(MarkdownPluginTests
    MarkdownPluginTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/MarkdownPlugin/MarkdownCore.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/MarkdownPlugin/MarkdownCore.hpp)

target_include_directories(MarkdownPluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/MarkdownPlugin)

target_link_libraries(MarkdownPluginTests PRIVATE
    GTest::gtest_main
    LightCppPlugin
    Qt6::Core
    LightCppWarnings)

add_test(NAME MarkdownPluginTests COMMAND MarkdownPluginTests)
