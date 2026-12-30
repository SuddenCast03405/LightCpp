# LightCppProjectTests: GTest suite for the project/build/git models.

set(LIGHTCPP_PROJECT_TEST_SOURCES
    BuildConfigurationTests.cpp
    CMakeProjectTests.cpp
    CompilerDiagnosticsTests.cpp
    DevCppProjectTests.cpp
    DevCppExportTests.cpp
    MsvcMigrationTests.cpp
    BuildTaskDiscoveryTests.cpp
    CargoSupportTests.cpp
    PythonEnvironmentTests.cpp
    ZigBuildInfoTests.cpp
    QtSupportTests.cpp
    WxSupportTests.cpp
    LldbSupportTests.cpp
    CdbSupportTests.cpp
    BoostSupportTests.cpp
    PytestProviderTests.cpp
    Catch2SupportTests.cpp
    DspProjectTests.cpp
    FolderContentsTests.cpp
    GitRepositoryTests.cpp
    GitStatusTests.cpp
    MsvcProjectTests.cpp
)

# FolderContentsTests defines a Q_OBJECT stand-in backend, so AUTOMOC has to
# run for this target (the other suites are plain functions).
add_executable(LightCppProjectTests
    ${LIGHTCPP_PROJECT_TEST_SOURCES}
    ${CMAKE_SOURCE_DIR}/plugins/ide/DevCppPlugin/DevCppExport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/MsvcPlugin/MsvcMigration.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BuildSystemsPlugin/BuildTaskDiscovery.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/RustPlugin/CargoSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PythonPlugin/PythonEnvironment.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/ZigPlugin/ZigBuildInfo.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/QtCppPlugin/QtSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/WxWidgetsPlugin/WxSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/LldbPlugin/LldbSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CdbPlugin/CdbSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BoostTestPlugin/BoostSupport.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/PytestPlugin/PytestProvider.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/Catch2Plugin/Catch2Support.cpp
)
set_target_properties(LightCppProjectTests PROPERTIES AUTOMOC ON)

target_include_directories(LightCppProjectTests PRIVATE
    ${CMAKE_SOURCE_DIR}/plugins/ide/DevCppPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/MsvcPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/BuildSystemsPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/RustPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/PythonPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/ZigPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/QtCppPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/WxWidgetsPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/LldbPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/CdbPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/BoostTestPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/PytestPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/Catch2Plugin
)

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

gtest_discover_tests(LightCppProjectTests
    PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
)
