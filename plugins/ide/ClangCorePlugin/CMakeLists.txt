# ClangCorePlugin — clang toolchain contributions.
#
# Qt Gui is not needed: the plugin answers with command lines, it does not
# create documents. Qt Core only, like the project backends.

lightcpp_add_language_plugin(ClangCorePlugin
    SOURCES
        ClangConfigDiscovery.cpp
        ClangCorePlugin.cpp
        ClangFormatConfig.cpp
        ClangFormatFormatter.cpp
        ClangTidyRunner.cpp
        ClangdLanguageServer.cpp
        CompileDatabase.cpp
)
