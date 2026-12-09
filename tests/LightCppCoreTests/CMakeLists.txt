# LightCppCoreTests: GTest suite for the core library.

add_executable(LightCppCoreTests
    EditorMarksTests.cpp
    FoldModelTests.cpp
    ReadyGateTests.cpp
    Utf8FileTests.cpp
    Utf8Tests.cpp
)

target_link_libraries(LightCppCoreTests PRIVATE
    LightCppCore
    GTest::gtest_main
    LightCppWarnings
)

# Statically link the GCC/Winpthread runtime on MinGW so the test binary runs
# without the toolchain DLLs on PATH (e.g. under CI runners and ctest).
if(MINGW)
    target_link_options(LightCppCoreTests PRIVATE -static-libgcc -static-libstdc++)
endif()

include(GoogleTest)

# MinGW-built test binaries need libstdc++/libgcc from the toolchain directory.
# Pass it explicitly so `ctest` works even when the toolchain is not on PATH.
get_filename_component(LIGHTCPP_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(LIGHTCPP_QT_BIN_DIR "${Qt6Core_DIR}/../../../bin" ABSOLUTE)

gtest_discover_tests(LightCppCoreTests
    PROPERTIES
        # ENVIRONMENT is a semicolon-separated list, so a Windows PATH would be
        # split into fragments and Qt/toolchain DLLs would go missing.
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${LIGHTCPP_QT_BIN_DIR}"
            "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
)
