# CompileCommandsPlugin — compile_commands.json import and generation.
# The format helpers are header-only so the tests can compile them without
# loading the plugin DLL.

lightcpp_add_project_plugin(CompileCommandsPlugin CompileCommandsPlugin.cpp)
target_include_directories(CompileCommandsPlugin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
