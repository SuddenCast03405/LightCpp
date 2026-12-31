# VsDebuggerPlugin — vsdbg.exe as a DAP adapter.
#
# Core only. The plugin is built on every platform (the profile is data), but
# vsdbg only exists where the Visual Studio / VS Code extensions put it; on
# other systems resolveExecutable() answers empty and the host moves on.

lightcpp_add_language_plugin(VsDebuggerPlugin
    SOURCES
        VsDebuggerPlugin.cpp
)
