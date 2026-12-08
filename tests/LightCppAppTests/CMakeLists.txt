# LightCppAppTests — the App layer's first suite.
#
# The App layer is Qt widgets and has no suite for that reason. CodeFormatter
# is not a widget: it is a state machine over QProcess, which is exactly the
# kind of thing that breaks silently (R2-07). Its source is compiled straight
# from the application instead of pulling in the whole app target.
#
# ProcessShutdown is not a widget either: it is the policy behind stopping the
# children a window owns (R2-26). It is compiled from the application for the
# same reason, and it deliberately knows nothing about QProcess — the machine
# this was written on cannot create a process' pipes, so a policy that needed
# a real child could not be tested here at all.
#
# FindScan (R2-30) is the resume position the three find/replace scans share,
# and DebuggerController (R2-45) is the state machine around one QProcess:
# both are Qt6::Core only, which is why they can be compiled here and the
# widgets that use them cannot.
#
# TerminalLaunch (R2-20) is the line typed into an embedded terminal to start
# a run, and GitClient (R2-18) is the queue that must refuse to run git with
# no working directory. GitClient pulls in LightCppProject for its status
# parser; both stay Qt6::Core only.
#
# The C/C++ token scanner used to be tested here, because the highlighter was
# part of the IDE. Highlighting is now `cpp-base`'s job, so the scanner and
# its suite live in tests/CppBasePluginTests.

# The header is listed next to the source on purpose: AUTOMOC only generates
# moc_CodeFormatter.cpp for headers that belong to the target, and without it
# the link fails on CodeFormatter::staticMetaObject and its two signals.
add_executable(LightCppAppTests
    CodeFormatterTests.cpp
    CompileDatabaseTests.cpp
    ConsoleDecoderTests.cpp
    DebuggerControllerTests.cpp
    DebugInspectEndToEndTests.cpp
    DebuggerDialectTests.cpp
    DebugLogWindowTests.cpp
    DebugViewTests.cpp
    FindScanTests.cpp
    GitClientTests.cpp
    GitCommandPolicyTests.cpp
    KitToolchainOptionsTests.cpp
    LspResponseTests.cpp
    MsvcNamesTests.cpp
    MsvcRegistryTests.cpp
    PluginUiRegistryTests.cpp
    ProcessShutdownTests.cpp
    SideBarHostTests.cpp
    ProcessTreeTests.cpp
    TerminalLaunchTests.cpp
    TestControllerTests.cpp
    TestExplorerTests.cpp
    TestFrameworkTests.cpp
    TextColumnsTests.cpp
    ToolchainPathsTests.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CodeFormatter.cpp
    # The formatter's command line now comes from clang-core; the suite uses
    # the real implementation as its stand-in rather than duplicating flags.
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/ClangCorePlugin/ClangFormatFormatter.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CompileDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ConsoleDecoder.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/DebuggerController.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/DebugInspector.cpp
    # Listed as a header of this target as well: AUTOMOC only generates moc_*
    # for headers that belong to the target, and DebugView has signals.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/DebugView.hpp
    # Same reason as DebugView.hpp: it has signals, so moc has to see it.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/DebugLogWindow.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/DebugLogWindow.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/DebugView.cpp
    # One real dialect, compiled from the plugin's own source: the end-to-end
    # suite drives gdb through it, so a change in GdbDialect cannot pass here.
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin/GdbDialect.cpp
    # The other two dialects too: their command tables are checked here, and
    # neither debugger has to be installed for that.
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin/LldbDialect.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin/CdbDialect.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/FindScan.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitClient.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitCommandPolicy.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/KitToolchainOptions.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/LspResponse.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/MsvcNames.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/MsvcToolchain.cpp
    # The provider registry and the compact activity bar are plain Qt
    # Widgets/Core logic, so their selection rules are testable without a
    # MainWindow.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/PluginUiRegistry.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/PluginUiRegistry.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/SideBarHost.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/SideBarHost.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProcessShutdown.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProcessTree.cpp
    ${LIGHTCPP_PROCESS_TREE_PLATFORM_SOURCE}
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TerminalLaunch.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TestController.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TestController.cpp
    # TestExplorer has signals, so moc must see its header here too.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TestExplorer.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TestExplorer.cpp
    # The four adapters and the coverage reader, compiled from the plugins'
    # own sources: a change in any parser cannot pass this suite.
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GtestPlugin/GtestProvider.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Catch2Plugin/Catch2Provider.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/BoostTestPlugin/BoostTestProvider.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CtestPlugin/CtestProvider.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/TestCorePlugin/GcovLcovProvider.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TextColumns.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ToolchainPaths.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CodeFormatter.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CompileDatabase.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ConsoleDecoder.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/DebuggerController.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/DebugInspector.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/FindScan.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/GitClient.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/GitCommandPolicy.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/KitToolchainOptions.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/LspResponse.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/MsvcNames.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/MsvcToolchain.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ProcessShutdown.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ProcessTree.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TerminalLaunch.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TextColumns.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ToolchainPaths.hpp
)

# The app target sets this on itself; CodeFormatter declares Q_OBJECT, so the
# suite needs its own moc pass for the header it includes.
set_target_properties(LightCppAppTests PROPERTIES AUTOMOC ON)

target_include_directories(LightCppAppTests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include
    # TestOutputSupport.hpp — the ANSI/line helpers the four adapters share.
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Support
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/ClangCorePlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GdbPlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/LldbPlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CdbPlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/GtestPlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/Catch2Plugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/BoostTestPlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/CtestPlugin
    ${CMAKE_SOURCE_DIR}/src/LightCppPlugins/TestCorePlugin
)

target_compile_features(LightCppAppTests PRIVATE cxx_std_20)

# GTest::gtest rather than gtest_main: the suite provides main() so it can
# create the QCoreApplication the QProcess/QTimer machinery needs.
target_link_libraries(LightCppAppTests PRIVATE
    Qt6::Core
    # DebugView is the first widget in this suite: the debug panels are worth
    # testing without a debugger, and QtWidgets is what they are made of.
    Qt6::Widgets
    # GitClient's own header includes the status type it reports.
    LightCppProject
    # DocumentFormatter lives in the plugin framework.
    LightCppPlugin
    GTest::gtest
    LightCppWarnings
)

if(MINGW)
    target_link_options(LightCppAppTests PRIVATE -static-libgcc -static-libstdc++)
endif()

if(WIN32)
    add_custom_command(TARGET LightCppAppTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:LightCppAppTests>
                $<TARGET_FILE_DIR:LightCppAppTests>
        COMMAND_EXPAND_LISTS)
endif()

include(GoogleTest)

# The toolchain directory on PATH as well: the formatter looks for
# clang-format there, and the tests that need it skip rather than fail when it
# is missing.
get_filename_component(LIGHTCPP_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)

# PRE_TEST: the test list is read at test time, in the environment below. With
# the default POST_BUILD the executable is run at build time, where
# QT_QPA_PLATFORM is not set yet and a widget-constructing test aborts during
# discovery.
#
# PATH is extended with ENVIRONMENT_MODIFICATION rather than ENVIRONMENT: the
# latter is a semicolon-separated list, so a Windows PATH (which is itself
# semicolon-separated) would be split into fragments and Qt's bin would be
# dropped. Without Qt's bin the platform plugin and plugins that import Qt
# Gui/Xml cannot be found, and the first launch hangs on a Windows runner.
get_filename_component(LIGHTCPP_QT_BIN_DIR
    "${Qt6Core_DIR}/../../../bin" ABSOLUTE)
gtest_discover_tests(LightCppAppTests
    DISCOVERY_MODE PRE_TEST
    # The first launch of the widget suite on a Windows runner can exceed the
    # default five seconds while DLLs are loaded and scanned.
    DISCOVERY_TIMEOUT 60
    PROPERTIES
        # DebugView builds real widgets, so the suite needs a Qt platform. The
        # offscreen one is the point: a CI machine has no X display, and this
        # is the same platform the headless smoke run of the IDE uses.
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${LIGHTCPP_QT_BIN_DIR}"
            "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
)
