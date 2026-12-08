# LightCppProjectTests: GTest suite for the project/build/git models.

set(LIGHTCPP_PROJECT_TEST_SOURCES
    BuildConfigurationTests.cpp
    CMakeProjectTests.cpp
    DevCppProjectTests.cpp
    DspProjectTests.cpp
    FolderContentsTests.cpp
    GitStatusTests.cpp
    MsvcProjectTests.cpp
)

# FolderContentsTests defines a Q_OBJECT stand-in backend, so AUTOMOC has to
# run for this target (the other suites are plain functions).
add_executable(LightCppProjectTests ${LIGHTCPP_PROJECT_TEST_SOURCES})
set_target_properties(LightCppProjectTests PROPERTIES AUTOMOC ON)

target_link_libraries(LightCppProjectTests PRIVATE
    LightCppProject
    # FolderContentsTests registers stand-in backends through PluginManager:
    # "is this folder a project" is a question the plugins answer now.
    LightCppPlugin
    # DevCppProjectTests reads LightCpp/Text/Encoding.hpp directly (the GBK
    # fixture only makes sense where the local ANSI page is GBK).
    LightCppText
    GTest::gtest_main
    LightCppWarnings
)

# Statically link the GCC runtime on MinGW so the binary runs without the
# toolchain DLLs on PATH (see the core tests; required for reliable ctest).
if(MINGW)
    target_link_options(LightCppProjectTests PRIVATE -static-libgcc -static-libstdc++)
endif()

# Qt is a shared library: copy its runtime DLLs next to the test executable
# so ctest-spawned processes can load them without PATH setup.
if(WIN32)
    add_custom_command(TARGET LightCppProjectTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:LightCppProjectTests>
                $<TARGET_FILE_DIR:LightCppProjectTests>
        COMMAND_EXPAND_LISTS)
endif()

include(GoogleTest)

get_filename_component(LIGHTCPP_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(LIGHTCPP_QT_BIN_DIR "${Qt6Core_DIR}/../../../bin" ABSOLUTE)

gtest_discover_tests(LightCppProjectTests
    PROPERTIES
        # ENVIRONMENT is a semicolon-separated list, so a Windows PATH would be
        # split into fragments and Qt/toolchain DLLs would go missing.
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${LIGHTCPP_QT_BIN_DIR}"
            "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
)
