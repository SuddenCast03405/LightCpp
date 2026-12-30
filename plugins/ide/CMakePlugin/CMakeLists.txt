# CMakePlugin — CMake through the ProjectBackend extension point.
#
# This is the first project backend that has to parse something the IDE used
# to own: it links LightCppProject for the argument shapes and the
# build-tree layout, which are worth testing without running a build. The
# direction of that dependency is the point — the library is a leaf the plugin
# uses, and the IDE executable no longer includes CMakeProject.hpp at all.

lightcpp_add_project_plugin(CMakePlugin
    CMakeExtras.cpp
    CMakeProjectPlugin.cpp
)

target_link_libraries(CMakePlugin PRIVATE ${LIGHTCPP_PROJECT_TARGET})
