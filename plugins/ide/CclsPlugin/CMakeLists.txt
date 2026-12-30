# CclsPlugin — the alternative C/C++ language server.
#
# Qt Core only: the plugin answers with a launch configuration, the host runs
# the process. Same shape as ClangCorePlugin's language-server half.

lightcpp_add_language_plugin(CclsPlugin
    SOURCES
        CclsIndexConfig.cpp
        CclsPlugin.cpp
        CclsLanguageServer.cpp
)
