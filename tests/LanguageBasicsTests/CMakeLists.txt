# LanguageBasicsTests — schema binding and formatter command lines.

add_executable(LanguageBasicsTests
    LanguageBasicsTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics/LanguageSchemaSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics/LanguageSchemaSupport.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics/SimpleLanguage.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics/SimpleLanguage.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics/SimpleHighlighter.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics/SimpleHighlighter.hpp
)

set_target_properties(LanguageBasicsTests PROPERTIES AUTOMOC ON)

target_include_directories(LanguageBasicsTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/LanguageBasics
    ${CMAKE_SOURCE_DIR}/plugins/ide/Support
)

target_link_libraries(LanguageBasicsTests PRIVATE
    GTest::gtest_main
    Qt6::Core
    Qt6::Gui
    LightCppPlugin
    LightCppWarnings
)

add_test(NAME LanguageBasicsTests COMMAND LanguageBasicsTests)
