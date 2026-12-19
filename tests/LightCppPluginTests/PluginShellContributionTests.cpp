// PluginShellContributionTests — the editor-top bar, status-bar and
// menu-bar-button extension points reach the manager through qobject_cast,
// and a plugin's manifest permissions travel with its Loaded record.
//
// A registered (in-process) plugin is used instead of a shared library: the
// cast path is identical, and the test does not need to build a second dll
// just to exercise the wiring.

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"

#include <gtest/gtest.h>

#include <QFile>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

namespace {

class QuietServices final : public LightCpp::Plugin::IdeServices {
public:
    void log(const QString&) override {}
    [[nodiscard]] QString activeEditorPath() const override { return {}; }
    [[nodiscard]] QString editorText() const override { return {}; }
    void setEditorText(const QString&) override {}
    void insertAtCursor(const QString&) override {}
    void gotoLine(int) override {}
    [[nodiscard]] QStringList actionIds() const override { return {}; }
    [[nodiscard]] QString actionText(const QString&) const override
    {
        return {};
    }
    void setActionText(const QString&, const QString&) override {}
    [[nodiscard]] QStringList menuIds() const override { return {}; }
    [[nodiscard]] QString menuTitle(const QString&) const override
    {
        return {};
    }
    void setMenuTitle(const QString&, const QString&) override {}
    void registerCommand(const QString&, const QString&, const QString&,
                         const QString&, std::function<void()>) override
    {
    }
};

/// One plugin that contributes every new shell extension point at once.
class ShellProbe final : public QObject,
                         public LightCpp::Plugin::Plugin,
                         public LightCpp::Plugin::EditorTopBarProvider,
                         public LightCpp::Plugin::StatusBarProvider,
                         public LightCpp::Plugin::MenuBarActionProvider {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::EditorTopBarProvider
                         LightCpp::Plugin::StatusBarProvider
                             LightCpp::Plugin::MenuBarActionProvider)

public:
    [[nodiscard]] QString name() const override
    {
        return QStringLiteral("ShellProbe");
    }
    [[nodiscard]] QString version() const override
    {
        return QStringLiteral("1.0.0");
    }
    bool initialize(LightCpp::Plugin::IdeServices*) override { return true; }
    void shutdown() override {}

    [[nodiscard]] QString id() const override
    {
        return QStringLiteral("shell-probe");
    }
    [[nodiscard]] QWidget* createEditorTopBar(QWidget*) override
    {
        return nullptr;
    }

    [[nodiscard]] LightCpp::Plugin::StatusBarArea area() const override
    {
        return LightCpp::Plugin::StatusBarArea::Left;
    }
    [[nodiscard]] QWidget* createStatusBarWidget(QWidget*) override
    {
        return nullptr;
    }

    [[nodiscard]] QList<LightCpp::Plugin::MenuBarAction>
    menuBarActions() const override
    {
        LightCpp::Plugin::MenuBarAction action;
        action.id = QStringLiteral("submit");
        action.text = QStringLiteral("Submit");
        action.tooltip = QStringLiteral("Submit the active file");
        return {action};
    }
    void triggerMenuBarAction(const QString& id) override { triggered = id; }

    QString triggered;
};

}  // namespace

TEST(PluginShellContributions, ProvidersAndPermissionsReachTheManager)
{
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString source = dir.filePath(QStringLiteral("shell-probe.lua"));
    {
        QFile file(source);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("-- lightcpp.id: shell-probe\n"
                   "-- lightcpp.permissions: filesystem.read, process.execute, "
                   "network\n"
                   "plugin = { name = \"shell-probe\" }\n");
    }

    QuietServices services;
    LightCpp::Plugin::PluginManager manager;
    auto probe = std::make_unique<ShellProbe>();
    ShellProbe* raw = probe.get();
    manager.registerPlugin(std::move(probe), &services, source);

    ASSERT_EQ(manager.editorTopBarProviders().size(), 1);
    EXPECT_EQ(manager.editorTopBarProviders().first()->id(),
              QStringLiteral("shell-probe"));

    ASSERT_EQ(manager.statusBarProviders().size(), 1);
    EXPECT_EQ(manager.statusBarProviders().first()->area(),
              LightCpp::Plugin::StatusBarArea::Left);

    ASSERT_EQ(manager.menuBarActionProviders().size(), 1);
    const QList<LightCpp::Plugin::MenuBarAction> actions =
        manager.menuBarActionProviders().first()->menuBarActions();
    ASSERT_EQ(actions.size(), 1);
    EXPECT_EQ(actions.first().text, QStringLiteral("Submit"));
    manager.menuBarActionProviders().first()->triggerMenuBarAction(
        QStringLiteral("submit"));
    EXPECT_EQ(raw->triggered, QStringLiteral("submit"));

    // The declaration travels with the plugin: both its display name and its
    // file stem resolve, and an undeclared permission stays false.
    EXPECT_TRUE(manager.hasPermission(QStringLiteral("ShellProbe"),
                                      QStringLiteral("process.execute")));
    EXPECT_TRUE(manager.hasPermission(QStringLiteral("shell-probe"),
                                      QStringLiteral("filesystem.read")));
    EXPECT_TRUE(manager.hasPermission(QStringLiteral("ShellProbe"),
                                      QStringLiteral("network")));
    EXPECT_FALSE(manager.hasPermission(QStringLiteral("someone-else"),
                                       QStringLiteral("process.execute")));

    // Hot unload removes every extension point the object contributed.
    EXPECT_TRUE(manager.unloadRegistered(source));
    EXPECT_TRUE(manager.editorTopBarProviders().isEmpty());
    EXPECT_TRUE(manager.statusBarProviders().isEmpty());
    EXPECT_TRUE(manager.menuBarActionProviders().isEmpty());
    EXPECT_FALSE(manager.hasPermission(QStringLiteral("ShellProbe"),
                                       QStringLiteral("process.execute")));
}

#include "PluginShellContributionTests.moc"
