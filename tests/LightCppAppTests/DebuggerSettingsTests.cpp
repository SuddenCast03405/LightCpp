// DebuggerSettingsTests — the mapping from the Debugger settings page to a
// session.
//
// The rules that deserve a test are the ones a user would notice only by not
// getting what they configured: an environment line with no '=' silently
// disappearing, gdb's arguments landing in lldb's block, or a Python adapter
// inheriting a gdb symbol directory.

#include "LightCpp/App/Debug/DebuggerSettings.hpp"

#include <gtest/gtest.h>

using LightCpp::App::DebuggerController;
using LightCpp::App::Debug::applyDebuggerSettings;
using LightCpp::App::Debug::parseEnvironment;
using LightCpp::App::Debug::splitEnvironmentAssignment;
using LightCpp::App::Debug::symbolSettingsFor;
using LightCpp::Settings::DebuggerBackendSettings;
using LightCpp::Settings::DebuggerService;
using LightCpp::Workbench::Debug::Backend;

TEST(DebuggerSettings, EnvironmentSplitsAtTheFirstEquals)
{
    EXPECT_EQ(splitEnvironmentAssignment(QStringLiteral("FOO=bar")),
              qMakePair(QStringLiteral("FOO"), QStringLiteral("bar")));
    // A value may contain '=' (connection strings, query parameters).
    EXPECT_EQ(splitEnvironmentAssignment(QStringLiteral("URL=a=b=c")),
              qMakePair(QStringLiteral("URL"), QStringLiteral("a=b=c")));
    EXPECT_EQ(splitEnvironmentAssignment(QStringLiteral("  PATH = /x  ")),
              qMakePair(QStringLiteral("PATH"), QStringLiteral("/x")));
    // No '=' or no name: not an assignment.
    EXPECT_TRUE(splitEnvironmentAssignment(QStringLiteral("JUSTANAME")).first.isEmpty());
    EXPECT_TRUE(splitEnvironmentAssignment(QStringLiteral("=value")).first.isEmpty());
    EXPECT_TRUE(splitEnvironmentAssignment(QString()).first.isEmpty());
}

TEST(DebuggerSettings, MalformedEnvironmentLinesAreDropped)
{
    const auto parsed = parseEnvironment({QStringLiteral("A=1"),
                                          QStringLiteral("   "),
                                          QStringLiteral("BROKEN"),
                                          QStringLiteral("=no-name"),
                                          QStringLiteral("B=2")});
    ASSERT_EQ(parsed.size(), 2);
    EXPECT_EQ(parsed.at(0).first, QStringLiteral("A"));
    EXPECT_EQ(parsed.at(0).second, QStringLiteral("1"));
    EXPECT_EQ(parsed.at(1).first, QStringLiteral("B"));
    EXPECT_EQ(parsed.at(1).second, QStringLiteral("2"));
}

TEST(DebuggerSettings, SymbolPathsAreTrimmedDeduplicatedAndKeepOrder)
{
    DebuggerBackendSettings block;
    block.prettyPrinting = true;
    block.symbolSearchPaths = {QStringLiteral(" /usr/lib/debug "),
                               QString(),
                               QStringLiteral("/usr/lib/debug"),
                               QStringLiteral("D:/symbols")};

    const auto gdb = symbolSettingsFor(Backend::Gdb, block);
    EXPECT_EQ(gdb.symbolSearchPaths,
              (QStringList{QStringLiteral("/usr/lib/debug"),
                           QStringLiteral("D:/symbols")}));
    EXPECT_TRUE(gdb.prettyPrinting);
    // The switches the page does not expose keep the layer's defaults.
    EXPECT_TRUE(gdb.showEnumerators);
    EXPECT_TRUE(gdb.dynamicType);
}

TEST(DebuggerSettings, CdbStoresTheFlagButHasNoPrettyPrinting)
{
    DebuggerBackendSettings block;
    block.prettyPrinting = true;
    block.symbolSearchPaths = {QStringLiteral("D:/symbols")};

    const auto cdb = symbolSettingsFor(Backend::Cdb, block);
    EXPECT_FALSE(cdb.prettyPrinting);
    // Symbol directories still mean the same thing to cdb.
    EXPECT_EQ(cdb.symbolSearchPaths, QStringList{QStringLiteral("D:/symbols")});
}

TEST(DebuggerSettings, ApplyReadsTheBlockForTheControllersBackend)
{
    DebuggerController controller;
    controller.setDebuggerPath(QStringLiteral("/usr/bin/gdb"));
    ASSERT_EQ(controller.backendKey(), QStringLiteral("gdb"));

    DebuggerService service;
    service.gdb.extraArguments = {QStringLiteral("--readnow")};
    service.gdb.symbolSearchPaths = {QStringLiteral("/usr/lib/debug")};
    service.gdb.environment = {QStringLiteral("A=1"),
                               QStringLiteral("BROKEN"),
                               QStringLiteral("B=2=3")};
    service.lldb.extraArguments = {QStringLiteral("--lldb-only")};

    applyDebuggerSettings(service, controller);

    EXPECT_EQ(controller.extraLaunchArguments(),
              QStringList{QStringLiteral("--readnow")});
    ASSERT_EQ(controller.environment().size(), 2);
    EXPECT_EQ(controller.environment().at(0).first, QStringLiteral("A"));
    EXPECT_EQ(controller.environment().at(1).second, QStringLiteral("2=3"));
    EXPECT_EQ(controller.symbolSettings().symbolSearchPaths,
              QStringList{QStringLiteral("/usr/lib/debug")});
    EXPECT_TRUE(controller.symbolSettings().prettyPrinting);
}

TEST(DebuggerSettings, SwitchingBackendSwapsTheWholeBlock)
{
    DebuggerController controller;
    controller.setDebuggerPath(QStringLiteral("lldb"));
    ASSERT_EQ(controller.backendKey(), QStringLiteral("lldb"));

    DebuggerService service;
    service.gdb.extraArguments = {QStringLiteral("--gdb-only")};
    service.gdb.environment = {QStringLiteral("A=1")};
    service.gdb.symbolSearchPaths = {QStringLiteral("/gdb/symbols")};
    service.lldb.extraArguments = {QStringLiteral("--lldb-only")};
    service.lldb.prettyPrinting = false;

    applyDebuggerSettings(service, controller);
    EXPECT_EQ(controller.extraLaunchArguments(),
              QStringList{QStringLiteral("--lldb-only")});
    EXPECT_TRUE(controller.environment().isEmpty());
    EXPECT_TRUE(controller.symbolSettings().symbolSearchPaths.isEmpty());
    EXPECT_FALSE(controller.symbolSettings().prettyPrinting);
}

TEST(DebuggerSettings, ADapSessionInheritsNothingFromTheConsoleBackends)
{
    DebuggerController controller;
    controller.setDebuggerPath(QStringLiteral("/usr/bin/gdb"));
    DebuggerService service;
    service.gdb.extraArguments = {QStringLiteral("--readnow")};
    service.gdb.environment = {QStringLiteral("A=1")};
    applyDebuggerSettings(service, controller);
    ASSERT_FALSE(controller.extraLaunchArguments().isEmpty());

    controller.setProtocolKind(LightCpp::Plugin::DebugProtocolKind::Dap);
    ASSERT_EQ(controller.backendKey(), QStringLiteral("dap"));
    applyDebuggerSettings(service, controller);

    EXPECT_TRUE(controller.extraLaunchArguments().isEmpty());
    EXPECT_TRUE(controller.environment().isEmpty());
    // No console batch is generated for DAP at all.
    EXPECT_EQ(LightCpp::Workbench::Debug::startupCommands(
                  LightCpp::App::symbolBackend(controller.backend()),
                  controller.symbolSettings()),
              QStringList{});
}
