# PassivePlugins/ — the debugger plugins again, for tests only.
#
# Why they exist: DebuggerControllerTests wants to drive a real gdb with a real
# plugin behind it, but the gdb plugin must not be staged into dist/plugins on
# a developer machine that happens to have gdb installed (it would show up
# twice in the plugin panel). These are compiled with PASSIVE, which only skips
# the dist staging step.
#
# The source files are not copied: each target compiles the same .cpp the
# shipped plugin does, with a different output name. A drift between the two
# would break the tests, which is the point.
add_subdirectory(GdbPassive)
add_subdirectory(LldbPassive)
add_subdirectory(CdbPassive)
