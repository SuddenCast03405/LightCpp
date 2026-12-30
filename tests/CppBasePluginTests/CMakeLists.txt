# CppBasePluginTests — the two grammars `cpp-base` owns: the token scanner
# the highlighter is built on, and the build-log parser that turns compiler
# output into Problems entries.
#
# Both suites moved here with the code. The scanner test used to live in
# LightCppAppTests (the highlighter was part of the IDE) and the diagnostic
# test in LightCppProjectTests (the parser was part of the project library);
# once those grammars became `cpp-base`'s job, the tests that pin them belong
# to the plugin that owns them.
#
# The scanner is plain string walking over QString, so this target stays free
# of Qt Gui and needs no GUI application. That is deliberate: the decision it
# tests ("is this `//` inside a literal?") is the part that kept going wrong,
# and making it testable without a window is why it is a separate file at all.

add_executable(CppBasePluginTests
    CppTokenScanTests.cpp
    CppDiagnosticsParserTests.cpp
    CppAssistTests.cpp
    CppEditingTests.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppTokenScan.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppTokenScan.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppEditing.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppDiagnosticsParser.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppDiagnosticsParser.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppSemanticClassifier.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppSemanticClassifier.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppSourceSwitch.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppSourceSwitch.hpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppIncludeAssistant.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin/CppIncludeAssistant.hpp
)

target_include_directories(CppBasePluginTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppBasePlugin
)

# LightCppPlugin for the DiagnosticsParser interface the parser implements;
# Qt Gui is still not needed (the parser answers a QString, not a document).
target_link_libraries(CppBasePluginTests PRIVATE
    GTest::gtest_main
    LightCppPlugin
    Qt6::Core
    LightCppWarnings
)

add_test(NAME CppBasePluginTests COMMAND CppBasePluginTests)
