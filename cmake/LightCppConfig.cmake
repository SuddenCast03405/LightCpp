# LightCpp SDK package config.
#
# Installed by the IDE build (`cmake --install <build> --prefix <prefix>`).
# Lets the plugins/ project be configured and compiled on its own:
#
#   cmake --install build/native --prefix /opt/lightcpp-sdk
#   cmake -S plugins -B build/plugins \
#         -DCMAKE_PREFIX_PATH="/path/to/Qt/6.8.3/gcc_64;/opt/lightcpp-sdk"
#
# Provided targets:
#   LightCpp::Plugin         IDE plugin interfaces / registry
#   LightCpp::Project        project model used by the project-backend plugins
#   LightCpp::Text           encoding helpers used by LightCpp::Project
#   LightCpp::Core           IDE core utilities
#   LightCpp::Settings       configuration model (settings documents)
#   LightCpp::Warnings       strict warning flags
#   LightCpp::KernelCore     plugin-ecosystem kernel core library
#   LightCpp::KernelWarnings kernel strict warning flags

include(CMakeFindDependencyMacro)
find_dependency(Qt6 6.5 COMPONENTS Core Xml)
if(NOT WIN32)
    find_dependency(Iconv)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/LightCppTargets.cmake")
