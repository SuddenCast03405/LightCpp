# GdbPlugin — GDB as a debugger contribution.
#
# Qt Core only: the plugin answers with a profile (names + arguments), it does
# not own a process. The session stays in the host, which is why this needs no
# Widgets and no Gui.

lightcpp_add_language_plugin(GdbPlugin
    SOURCES
        GdbPlugin.cpp
        GdbDialect.cpp
)
