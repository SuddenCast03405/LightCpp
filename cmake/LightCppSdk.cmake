# ---------------------------------------------------------------------------
# LightCpp SDK install
# ---------------------------------------------------------------------------
# Installs the public headers and static libraries that the standalone
# plugins/ project links against, plus a LightCppConfig.cmake package file.
# The SDK is only a compile-time dependency: plugin modules are loaded by the
# IDE at runtime through QPluginLoader / dlopen, so they do not link the IDE
# executable.
include(GNUInstallDirs)

set_target_properties(LightCppCore   PROPERTIES EXPORT_NAME Core)
set_target_properties(LightCppText   PROPERTIES EXPORT_NAME Text)
set_target_properties(LightCppProject PROPERTIES EXPORT_NAME Project)
set_target_properties(LightCppPlugin PROPERTIES EXPORT_NAME Plugin)
set_target_properties(LightCppSettings PROPERTIES EXPORT_NAME Settings)
set_target_properties(LightCppWarnings PROPERTIES EXPORT_NAME Warnings)

set(_lightcpp_sdk_targets
    LightCppCore
    LightCppText
    LightCppProject
    LightCppPlugin
    LightCppSettings
    LightCppWarnings)

if(TARGET lightcpp_core)
    set_target_properties(lightcpp_core PROPERTIES EXPORT_NAME KernelCore)
    set_target_properties(lightcpp_warnings PROPERTIES EXPORT_NAME KernelWarnings)
    list(APPEND _lightcpp_sdk_targets lightcpp_core lightcpp_warnings)
endif()

install(TARGETS ${_lightcpp_sdk_targets}
        EXPORT LightCppSdkTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

foreach(_inc_dir
        src/LightCppCore/Include
        src/LightCppText/Include
        src/LightCppProject/Include
        src/LightCppPlugin/Include
        src/LightCppSettings/Include
        core/include)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_inc_dir}")
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${_inc_dir}/"
                DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    endif()
endforeach()

install(EXPORT LightCppSdkTargets
        NAMESPACE LightCpp::
        FILE LightCppTargets.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/LightCpp)

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/LightCppConfig.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/LightCpp)
