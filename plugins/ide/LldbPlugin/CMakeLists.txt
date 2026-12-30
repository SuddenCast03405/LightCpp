# LldbPlugin — LLDB as a debugger contribution.
#
# Core only, like the gdb plugin: a profile, not a process.

lightcpp_add_language_plugin(LldbPlugin
    SOURCES
        LldbPlugin.cpp
        LldbDialect.cpp
        LldbSupport.cpp
)
