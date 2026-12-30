# CppBasePlugin — the C/C++ base plugin.
#
# Links Qt Gui (QSyntaxHighlighter / QTextDocument) on top of the usual
# Core + framework link: highlighting is a document-level capability, not a
# widget one, so no Widgets dependency is needed.

lightcpp_add_language_plugin(CppBasePlugin
    SOURCES
        CppBasePlugin.cpp
        CppDiagnosticsParser.cpp
        CppEditing.cpp
        CppIncludeAssistant.cpp
        CppSemanticClassifier.cpp
        CppSourceSwitch.cpp
        CppSyntaxHighlighter.cpp
        CppTokenScan.cpp
)
