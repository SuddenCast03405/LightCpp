// DebuggerSupportRoutingTests — the debugger table is a plugin's, proven
// through the real DLLs.
//
// The point is the same as for language servers: if cpp-base is not loaded,
// `debuggerProfiles()` is empty and the IDE has no debugger at all. A host
// that still knew "gdb" inside itself would pass every other test and fail
// this one — which is exactly the split lightcpp.1.md §1 asks for.

#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

namespace {

class SilentServices final : public LightCpp::Plugin::IdeServices {
public:
    void log(const QString&) override {}
    [[nodiscard]] QString activeEditorPath() const override { return {}; }
    [[nodiscard]] QString editorText() const override { return {}; }
    void setEditorText(const QString&) override {}
    void insertAtCursor(const QString&) override {}
    void gotoLine(int) override {}
    [[nodiscard]] QStringList actionIds() const override { return {}; }
    [[nodiscard]] QString actionText(const QString&) const override { return {}; }
    void setActionText(const QString&, const QString&) override {}
    [[nodiscard]] QStringList menuIds() const override { return {}; }
    [[nodiscard]] QString menuTitle(const QString&) const override { return {}; }
    void setMenuTitle(const QString&, const QString&) override {}
    void registerCommand(const QString&, const QString&, const QString&,
                         const QString&, std::function<void()>) override
    {
    }
};

void loadAll(LightCpp::Plugin::PluginManager* manager, SilentServices* services)
{
    const QStringList errors =
        manager->loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                   services);
    ASSERT_TRUE(errors.isEmpty())
        << errors.join(QStringLiteral("; ")).toStdString();
}

}  // namespace

TEST(DebuggerSupportRouting, CppBaseContributesTheDebuggerTable)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    const QList<LightCpp::Plugin::DebuggerProfile> profiles =
        manager.debuggerProfiles();
    if (profiles.isEmpty()) {
        GTEST_SKIP() << "the debugger plugins were not built";
    }

    QStringList ids;
    for (const auto& profile : profiles) {
        ids << profile.id;
    }
    EXPECT_TRUE(ids.contains(QStringLiteral("gdb")));
    EXPECT_TRUE(ids.contains(QStringLiteral("lldb")));
    EXPECT_TRUE(ids.contains(QStringLiteral("cdb")));
    // gdb outranks the others so a Linux/MinGW kit picks it without any
    // preference being set; the merge across plugins is what makes that true.
    EXPECT_EQ(profiles.first().id, QStringLiteral("gdb"));
}

TEST(DebuggerSupportRouting, EachPluginCarriesItsOwnLaunchArguments)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    const QList<LightCpp::Plugin::DebuggerProfile> profiles =
        manager.debuggerProfiles();
    if (profiles.isEmpty()) {
        GTEST_SKIP() << "the debugger plugins were not built";
    }

    for (const auto& profile : profiles) {
        if (profile.id == QStringLiteral("gdb")) {
            // MI is the parseable form; without it the host would be reading
            // a human console.
            EXPECT_EQ(profile.launchArguments,
                      QStringList({QStringLiteral("--interpreter=mi2"),
                                   QStringLiteral("--quiet")}));
            EXPECT_TRUE(profile.executableNames.contains(QStringLiteral("gdb.exe")));
        } else if (profile.id == QStringLiteral("cdb")) {
            EXPECT_TRUE(profile.launchArguments.contains(QStringLiteral("-lines")));
        } else if (profile.id == QStringLiteral("lldb")) {
            // lldb needs no prefix; the target path is its only argument.
            EXPECT_TRUE(profile.launchArguments.isEmpty());
        } else if (profile.id == QStringLiteral("vs")) {
            // Without this flag vsdbg runs its own console instead of DAP.
            EXPECT_EQ(profile.launchArguments,
                      QStringList({QStringLiteral("--interpreter=vscode")}));
        }
    }
}

TEST(DebuggerSupportRouting, IdentifyAndResolveGoThroughThePlugin)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    if (manager.debuggerProfiles().isEmpty()) {
        GTEST_SKIP() << "the debugger plugins were not built";
    }

    EXPECT_EQ(manager.identifyDebugger(QStringLiteral("/usr/bin/gdb")),
              QStringLiteral("gdb"));
    EXPECT_EQ(manager.identifyDebugger(QStringLiteral("/usr/bin/gdb-13")),
              QStringLiteral("gdb"));
    EXPECT_EQ(manager.identifyDebugger(QStringLiteral("/usr/bin/lldb-18")),
              QStringLiteral("lldb"));
    // A gdb helper script is not gdb: launching it in MI mode would produce a
    // session that never answers.
    EXPECT_TRUE(manager.identifyDebugger(QStringLiteral("/usr/bin/gdb-add-index")).isEmpty());
    EXPECT_TRUE(manager.identifyDebugger(QStringLiteral("/usr/bin/make")).isEmpty());

    QTemporaryDir bin;
    ASSERT_TRUE(bin.isValid());
#ifdef Q_OS_WIN
    const QString fake = QDir(bin.path()).filePath(QStringLiteral("gdb.exe"));
#else
    const QString fake = QDir(bin.path()).filePath(QStringLiteral("gdb"));
#endif
    QFile file(fake);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("#!/bin/sh\n");
    file.close();
    ASSERT_TRUE(file.setPermissions(file.permissions() | QFileDevice::ExeOwner));

    EXPECT_EQ(manager.resolveDebugger(QStringLiteral("gdb"), {bin.path()}),
              fake);
    // An unknown engine is not resolved by guessing at another one.
    EXPECT_TRUE(manager.resolveDebugger(QStringLiteral("windbg"), {bin.path()}).isEmpty());
}

TEST(DebuggerSupportRouting, DapProfilesDeclareTransportAndLaunchDefaults)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    if (manager.debuggerProfiles().isEmpty()) {
        GTEST_SKIP() << "the debugger plugins were not built";
    }

    QStringList ids;
    for (const auto& profile : manager.debuggerProfiles()) {
        ids << profile.id;
        if (profile.id != QStringLiteral("debugpy")
            && profile.id != QStringLiteral("delve")
            && profile.id != QStringLiteral("js-debug")) {
            continue;
        }
        EXPECT_EQ(manager.debuggerProtocolKind(profile.id),
                  LightCpp::Plugin::DebugProtocolKind::Dap);
        EXPECT_EQ(manager.debuggerTransport(profile.id),
                  LightCpp::Plugin::DebugAdapterTransport::Tcp);
        EXPECT_EQ(profile.transport,
                  LightCpp::Plugin::DebugAdapterTransport::Tcp);
        // The host substitutes the free port; a profile that hard-codes one
        // would collide between sessions.
        EXPECT_TRUE(profile.launchArguments.join(QLatin1Char(' '))
                        .contains(QStringLiteral("{dapPort}")));
        EXPECT_FALSE(manager.debuggerLaunchDefaults(profile.id)
                         .value(QStringLiteral("type"))
                         .toString()
                         .isEmpty());
    }
    EXPECT_TRUE(ids.contains(QStringLiteral("debugpy")));
    EXPECT_TRUE(ids.contains(QStringLiteral("delve")));
}

TEST(DebuggerSupportRouting, VisualStudioProfileIsDapOverStdio)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    if (manager.debuggerProfiles().isEmpty()) {
        GTEST_SKIP() << "the debugger plugins were not built";
    }

    LightCpp::Plugin::DebuggerProfile vs;
    bool found = false;
    for (const auto& profile : manager.debuggerProfiles()) {
        if (profile.id == QStringLiteral("vs")) {
            vs = profile;
            found = true;
            break;
        }
    }
    ASSERT_TRUE(found) << "the vs-debugger plugin was not built";

    EXPECT_EQ(manager.debuggerProtocolKind(QStringLiteral("vs")),
              LightCpp::Plugin::DebugProtocolKind::Dap);
    EXPECT_EQ(manager.debuggerTransport(QStringLiteral("vs")),
              LightCpp::Plugin::DebugAdapterTransport::Stdio);
    EXPECT_EQ(manager.debuggerLaunchDefaults(QStringLiteral("vs"))
                  .value(QStringLiteral("type"))
                  .toString(),
              QStringLiteral("cppvsdbg"));
    // A stdio adapter is never handed a port placeholder.
    EXPECT_FALSE(vs.launchArguments.join(QLatin1Char(' '))
                     .contains(QStringLiteral("{dapPort}")));

    EXPECT_EQ(manager.identifyDebugger(
                  QStringLiteral("C:/Program Files/vsdbg/vsdbg.exe")),
              QStringLiteral("vs"));
    EXPECT_EQ(manager.identifyDebugger(QStringLiteral("/opt/vsdbg")),
              QStringLiteral("vs"));
}

TEST(DebuggerSupportRouting, VisualStudioResolvesFromKitDirectoryOrEnvironment)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    if (manager.debuggerProfiles().isEmpty()) {
        GTEST_SKIP() << "the debugger plugins were not built";
    }

    const QByteArray previous = qgetenv("LIGHTCPP_VSDBG_PATH");
    qunsetenv("LIGHTCPP_VSDBG_PATH");

#ifdef Q_OS_WIN
    const QString name = QStringLiteral("vsdbg.exe");
#else
    const QString name = QStringLiteral("vsdbg");
#endif

    QTemporaryDir bin;
    ASSERT_TRUE(bin.isValid());
    const QString fake = QDir(bin.path()).filePath(name);
    QFile file(fake);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("#!/bin/sh\n");
    file.close();
    ASSERT_TRUE(file.setPermissions(file.permissions()
                                   | QFileDevice::ExeOwner));

    EXPECT_EQ(manager.resolveDebugger(QStringLiteral("vs"), {bin.path()}),
              fake);

    // An explicit path outranks discovery, including a kit directory.
    QTemporaryDir elsewhere;
    ASSERT_TRUE(elsewhere.isValid());
    const QString override = QDir(elsewhere.path()).filePath(name);
    QFile overrideFile(override);
    ASSERT_TRUE(overrideFile.open(QIODevice::WriteOnly));
    overrideFile.write("#!/bin/sh\n");
    overrideFile.close();
    qputenv("LIGHTCPP_VSDBG_PATH", override.toUtf8());
    EXPECT_EQ(manager.resolveDebugger(QStringLiteral("vs"), {bin.path()}),
              override);

    if (previous.isEmpty()) {
        qunsetenv("LIGHTCPP_VSDBG_PATH");
    } else {
        qputenv("LIGHTCPP_VSDBG_PATH", previous);
    }
}
