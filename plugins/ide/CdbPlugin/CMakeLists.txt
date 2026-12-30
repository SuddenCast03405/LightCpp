# CdbPlugin — cdb.exe as a debugger contribution.
#
# Core only. The plugin is built on every platform (the profile is data), but
# its executable only exists on Windows; on other systems isAvailable() is
# simply false and the host moves on to the next plugin.

lightcpp_add_language_plugin(CdbPlugin
    SOURCES
        CdbPlugin.cpp
        CdbDialect.cpp
        CdbSupport.cpp
)
