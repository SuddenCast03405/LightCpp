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
    AboutInfoTests.cpp
    CodeEditorTests.cpp
    CodeFormatterTests.cpp
    GitInitWizardTests.cpp
    HeaderSourceSwitchTests.cpp
    DefaultSettingsTests.cpp
    FileExplorerTests.cpp
    FileOperationsTests.cpp
    ThemeTests.cpp
    WindowTitleTests.cpp
    CompileDatabaseTests.cpp
    CompileDatabaseWatchTests.cpp
    ConsoleDecoderTests.cpp
    DebuggerControllerTests.cpp
    DebugInspectEndToEndTests.cpp
    DebuggerDialectTests.cpp
    DebugLogWindowTests.cpp
    DebugViewTests.cpp
    DebugBreakpointsTests.cpp
    DebugMiTests.cpp
    DebugViewsModelTests.cpp
    DebugViewsTests.cpp
    LegacyLanguageServiceTests.cpp
    SemanticTokensFlowTests.cpp
    FindScanTests.cpp
    GitClientTests.cpp
    GitDialogsTests.cpp
    GitCommandPolicyTests.cpp
    KitToolchainOptionsTests.cpp
    LspResponseTests.cpp
    MsvcNamesTests.cpp
    MsvcRegistryTests.cpp
    ProcessShutdownTests.cpp
    ProcessTreeTests.cpp
    ProjectFileFiltersTests.cpp
    ProjectManagerTests.cpp
    ProjectScaffoldingTests.cpp
    ProjectSearchDialogTests.cpp
    ProjectWizardTests.cpp
    RunConfigurationTests.cpp
    SettingsDialogTests.cpp
    TerminalLaunchTests.cpp
    TranslationTests.cpp
    TestControllerTests.cpp
    TestExplorerPanelTests.cpp
    TestExplorerTests.cpp
    TabTitlesTests.cpp
    TestFrameworkTests.cpp
    TextColumnsTests.cpp
    ToolchainPathsTests.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/AboutInfo.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/DefaultSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/DefaultSettings.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CodeFormatter.cpp
    # CodeEditor's bracket input logic is widget code: compile the real class
    # so the pairing/dedent regressions run against it.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CodeEditor.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CodeEditor.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CompletionPopup.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CompletionPopup.hpp
    # The formatter's command line now comes from clang-core; the suite uses
    # the real implementation as its stand-in rather than duplicating flags.
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin/ClangFormatFormatter.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CompileDatabase.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CompileDatabaseWatch.cpp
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
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/Debug/DebugBreakpoints.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/Debug/DebugBreakpoints.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/Debug/DebugViews.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/Debug/DebugViews.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/Debug/DebugViewsModel.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/Debug/DebugViewsModel.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/Debug/GdbMi.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/Debug/GdbMi.cpp
    # One real dialect, compiled from the plugin's own source: the end-to-end
    # suite drives gdb through it, so a change in GdbDialect cannot pass here.
    ${CMAKE_SOURCE_DIR}/plugins/ide/GdbPlugin/GdbDialect.cpp
    # The other two dialects too: their command tables are checked here, and
    # neither debugger has to be installed for that.
    ${CMAKE_SOURCE_DIR}/plugins/ide/LldbPlugin/LldbDialect.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CdbPlugin/CdbDialect.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/FindScan.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitClient.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitCommandPolicy.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitInitWizard.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/GitInitWizard.hpp
    # The dialogs are real widgets; the suite reads a real repository through
    # them instead of re-implementing what they parse.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitBranchDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/GitBranchDialog.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitHistoryDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/GitHistoryDialog.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/GitCommitDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/GitCommitDialog.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/HeaderSourceSwitch.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/HeaderSourceSwitch.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/KitToolchainOptions.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/LspResponse.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/MsvcNames.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/MsvcToolchain.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProcessShutdown.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProcessTree.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ProjectManager.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProjectFileFilters.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProjectManager.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProjectSearchDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ProjectSearchDialog.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/FileOperations.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/FileOperations.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/FileExplorer.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/FileExplorer.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/WindowTitle.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/WindowTitle.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CustomTitleBar.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/SurfaceCompositor.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/Theme.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TabTitles.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TabTitles.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/CustomTitleBar.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/SurfaceCompositor.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/RunConfiguration.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/RunConfiguration.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/Theme.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ProjectScaffolding.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProjectScaffolding.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/ProjectWizard.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ProjectWizard.cpp
    ${LIGHTCPP_PROCESS_TREE_PLATFORM_SOURCE}
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TerminalLaunch.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TestController.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TestController.cpp
    # TestExplorer has signals, so moc must see its header here too.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TestExplorer.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TestExplorer.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/TestExplorerPanel.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TestExplorerPanel.cpp
    # The four adapters and the coverage reader, compiled from the plugins'
    # own sources: a change in any parser cannot pass this suite.
    ${CMAKE_SOURCE_DIR}/plugins/ide/GtestPlugin/GtestProvider.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/Catch2Plugin/Catch2Provider.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/BoostTestPlugin/BoostTestProvider.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/CtestPlugin/CtestProvider.cpp
    ${CMAKE_SOURCE_DIR}/plugins/ide/TestCorePlugin/GcovLcovProvider.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/TextColumns.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/ToolchainPaths.cpp
    # SettingsDialogTests builds the real dialog: it pulls in the settings
    # editor's helpers (theme page, language services, plugin pages) rather
    # than a second mock of the same layout rules.
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/SettingsDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/SettingsDialog.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/LegacyLanguageService.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/LegacyLanguageService.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/PluginSettingsPage.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/PluginSettingsPage.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Source/Translation.cpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/Translation.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CodeFormatter.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CompileDatabase.hpp
    ${CMAKE_SOURCE_DIR}/src/LightCppApp/Include/LightCpp/App/CompileDatabaseWatch.hpp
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
    # LightCppBuildInfo.hpp is generated by src/LightCppApp/CMakeLists.txt.
    ${CMAKE_BINARY_DIR}/src/LightCppApp
    # TestOutputSupport.hpp — the ANSI/line helpers the four adapters share.
    ${CMAKE_SOURCE_DIR}/plugins/ide/Support
    ${CMAKE_SOURCE_DIR}/plugins/ide/CppToolchainPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/ClangCorePlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/GdbPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/LldbPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/CdbPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/GtestPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/Catch2Plugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/BoostTestPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/CtestPlugin
    ${CMAKE_SOURCE_DIR}/plugins/ide/TestCorePlugin
)

target_compile_features(LightCppAppTests PRIVATE cxx_std_20)

# TranslationTests reads the checked-in .ts and .qm to catch catalog drift.
# LIGHTCPP_APP_TEST_BINARY lets the gtest adapter be driven against a real
# gtest binary — this suite — instead of a transcript, which is the only way
# to prove the report flag and the report parser agree with the real tool.
target_compile_definitions(LightCppAppTests PRIVATE
    LIGHTCPP_TRANSLATIONS_DIR="${CMAKE_SOURCE_DIR}/src/LightCppApp/translations"
    LIGHTCPP_APP_TEST_BINARY="$<TARGET_FILE:LightCppAppTests>"
)

# GTest::gtest rather than gtest_main: the suite provides main() so it can
# create the QCoreApplication the QProcess/QTimer machinery needs.
target_link_libraries(LightCppAppTests PRIVATE
    Qt6::Core
    # DebugView is the first widget in this suite: the debug panels are worth
    # testing without a debugger, and QtWidgets is what they are made of.
    Qt6::Widgets
    $<$<PLATFORM_ID:Windows>:dwmapi>
    # GitClient's own header includes the status type it reports.
    LightCppProject
    # SettingsStore, read by the Theme tests.
    LightCppSettings
    # DocumentFormatter lives in the plugin framework.
    LightCppPlugin
    LightCppCore
    # ProjectSearchDialog reads files through the shared text policy.
    LightCppText
    # The Git dialogs read through Workbench's parsers and command builders.
    LightCppWorkbench
    # TestExplorerPanel reads coverage through LightCppTesting's parsers.
    LightCppTesting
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

# DebugView builds real widgets, so the suite needs a Qt platform. Deploy the
# offscreen plugin next to the test binary: a build-tree executable has no
# qt.conf, and on Windows Qt otherwise stops in a modal "no platform plugin"
# dialog that ctest can only report as a 180 s timeout.
set(LIGHTCPP_TEST_QPA_PLUGIN_DIR "")
if(WIN32)
    get_target_property(LIGHTCPP_QMAKE Qt6::qmake IMPORTED_LOCATION)
    if(LIGHTCPP_QMAKE)
        execute_process(COMMAND "${LIGHTCPP_QMAKE}" -query QT_INSTALL_PLUGINS
                        OUTPUT_VARIABLE LIGHTCPP_QT_PLUGINS
                        OUTPUT_STRIP_TRAILING_WHITESPACE
                        ERROR_QUIET)
    endif()
    if(NOT LIGHTCPP_QT_PLUGINS OR NOT EXISTS "${LIGHTCPP_QT_PLUGINS}/platforms/qoffscreen.dll")
        get_target_property(LIGHTCPP_QT_CORE Qt6::Core IMPORTED_LOCATION)
        if(LIGHTCPP_QT_CORE)
            get_filename_component(LIGHTCPP_QT_BIN "${LIGHTCPP_QT_CORE}" DIRECTORY)
            set(LIGHTCPP_QT_PLUGINS "${LIGHTCPP_QT_BIN}/../share/qt6/plugins")
        endif()
    endif()
    if(LIGHTCPP_QT_PLUGINS AND EXISTS "${LIGHTCPP_QT_PLUGINS}/platforms/qoffscreen.dll")
        set(LIGHTCPP_TEST_QPA_PLUGIN_DIR "${CMAKE_CURRENT_BINARY_DIR}/platforms")
        add_custom_command(TARGET LightCppAppTests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${LIGHTCPP_TEST_QPA_PLUGIN_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${LIGHTCPP_QT_PLUGINS}/platforms/qoffscreen.dll"
                    "${LIGHTCPP_TEST_QPA_PLUGIN_DIR}/qoffscreen.dll")
    endif()
endif()

set(LIGHTCPP_TEST_ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
if(LIGHTCPP_TEST_QPA_PLUGIN_DIR)
    list(APPEND LIGHTCPP_TEST_ENVIRONMENT
         "QT_QPA_PLATFORM_PLUGIN_PATH=${LIGHTCPP_TEST_QPA_PLUGIN_DIR}")
endif()

# PRE_TEST: the test list is read at test time, with the environment below.
# The suite's main() skips QApplication for --gtest_list_tests, so discovery
# does not need a Qt platform plugin.
gtest_discover_tests(LightCppAppTests
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT 30
    PROPERTIES
        # The offscreen platform is the point: a CI machine has no X display,
        # and this is the same platform the headless smoke run of the IDE uses.
        ENVIRONMENT "${LIGHTCPP_TEST_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${LIGHTCPP_TOOLCHAIN_BIN}"
        RESOURCE_LOCK lightcpp_app_config
)
