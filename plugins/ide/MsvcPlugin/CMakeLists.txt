# MsvcPlugin — Microsoft C/C++ project support as a shared-library plugin.
#
# This is the .vcxproj/.vcproj support behind the ProjectBackend extension
# point. The parsed project model lives in LightCppProject (unit-tested
# there); this plugin adds the backend shell and the toolchain location —
# msbuild via vswhere for the MSBuild format, vcbuild probing for
# VS2005-2008. Without this dll the formats simply are not offered.

add_library(MsvcPlugin MODULE
    MsvcBackend.cpp
    MsvcMigration.cpp
    metadata.json
)

set_target_properties(MsvcPlugin PROPERTIES
    AUTOMOC ON
    RUNTIME_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
    LIBRARY_OUTPUT_DIRECTORY ${LIGHTCPP_PLUGIN_OUTPUT_DIR}
)

target_include_directories(MsvcPlugin PRIVATE
    ${LIGHTCPP_PLUGIN_INCLUDE_DIR}
    ${LIGHTCPP_PROJECT_INCLUDE_DIR}
    ${LIGHTCPP_SUPPORT_DIR}
)

target_link_libraries(MsvcPlugin PRIVATE
    ${LIGHTCPP_PLUGIN_TARGET}
    ${LIGHTCPP_PROJECT_TARGET}
    Qt6::Core
    ${LIGHTCPP_WARNINGS_TARGET}
)

if(MINGW)
    # Same runtime model as the IDE executable: no toolchain DLLs needed.
    target_link_options(MsvcPlugin PRIVATE -static-libgcc -static-libstdc++)
endif()

# Stage the plugin next to the staged IDE, where PluginManager looks.
if(TARGET lightcpp)
    add_dependencies(lightcpp MsvcPlugin)
    add_custom_command(TARGET MsvcPlugin POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
                ${CMAKE_BINARY_DIR}/dist/plugins
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:MsvcPlugin>
                ${CMAKE_BINARY_DIR}/dist/plugins/
        COMMENT "Staging MsvcPlugin into dist/plugins"
    )
endif()
