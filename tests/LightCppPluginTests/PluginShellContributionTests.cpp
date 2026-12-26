// PluginShellContributionTests — the editor-top bar, status-bar and
// menu-bar-button extension points reach the manager through qobject_cast,
// and a plugin's manifest permissions travel with its Loaded record.
//
// A registered (in-process) plugin is used instead of a shared library: the
// cast path is identical, and the test does not need to build a second dll
// just to exercise the wiring.

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/Debugger.hpp"
#include "LightCpp/Plugin/IdeUiExtension.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/SurfaceBackgroundProvider.hpp"
#include "LightCpp/Plugin/TestFramework.hpp"
#include "LightCpp/Plugin/ThemeProvider.hpp"
#include <QPainter>
#include <QImage>
#include <stdexcept>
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


class ThrowingBgProvider final : public QObject,
                                 public LightCpp::Plugin::Plugin,
                                 public LightCpp::Plugin::SurfaceBackgroundProvider,
                                 public LightCpp::Plugin::ThemeProvider,
                                 public LightCpp::Plugin::IdeUiExtension {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SurfaceBackgroundProvider
                     LightCpp::Plugin::ThemeProvider
                     LightCpp::Plugin::IdeUiExtension)
public:
    QString name() const override { return QStringLiteral("VisualProbe"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("Test"); }
    bool initialize(LightCpp::Plugin::IdeServices*) override { return true; }
    void shutdown() override {}

    QString id() const override { return QStringLiteral("throwing-bg"); }
    bool hasBackdropFor(LightCpp::Plugin::SurfaceRole) const override { return true; }
    LightCpp::Plugin::SurfaceBackdropSpec
    backdropFor(LightCpp::Plugin::SurfaceRole) const override
    {
        LightCpp::Plugin::SurfaceBackdropSpec spec;
        spec.style.tintColor = QStringLiteral("#223344");
        spec.style.opacity = 0.8;
        return spec;
    }
    bool paintBackdrop(QPainter&, const QRect&,
                       LightCpp::Plugin::SurfaceRole) override
    {
        throw std::runtime_error("boom");
    }

    QList<LightCpp::Plugin::PluginThemeDescriptor> themes() const override
    {
        LightCpp::Plugin::PluginThemeDescriptor d;
        d.id = QStringLiteral("probe-dark");
        d.displayName = QStringLiteral("Probe Dark");
        d.isDark = true;
        return {d};
    }

    Area area() const override { return Area::BottomBar; }
    Slot slot() const override { return Slot::Append; }
    QString label() const override { return QStringLiteral("Probe"); }
    QWidget* createWidget(QWidget*, const QString&) override { return nullptr; }
};

TEST(PluginShellContribution, ThemeSnapshotsAndBackgroundQuarantineWork)
{
    LightCpp::Plugin::PluginManager manager;
    auto probe = std::make_unique<ThrowingBgProvider>();
    manager.registerPlugin(std::move(probe), nullptr,
                           QStringLiteral("test://visual-probe"));

    // Theme snapshot survives even after unload.
    LightCpp::Plugin::PluginThemeDescriptor snap;
    ASSERT_TRUE(manager.findThemeSnapshot(QStringLiteral("probe-dark"), &snap));
    EXPECT_TRUE(snap.isDark);
    EXPECT_EQ(manager.ideUiExtensionsFor(
                  LightCpp::Plugin::IdeUiExtension::Area::BottomBar)
                  .size(),
              1);

    QImage img(16, 16, QImage::Format_ARGB32);
    QPainter painter(&img);
    QString err;
    EXPECT_FALSE(manager.safePaintSurfaceBackdrop(
        painter, QRect(0, 0, 16, 16), LightCpp::Plugin::SurfaceRole::Window,
        &err));
    EXPECT_EQ(err, QStringLiteral("boom"));
    EXPECT_TRUE(
        manager.isBackgroundProviderQuarantined(QStringLiteral("throwing-bg")));
    EXPECT_TRUE(
        manager.activeSurfaceBackdrop(LightCpp::Plugin::SurfaceRole::Window)
            .isEmpty());

    manager.unloadRegistered(QStringLiteral("test://visual-probe"));
    EXPECT_TRUE(manager.findThemeSnapshot(QStringLiteral("probe-dark"), &snap));
}

TEST(PluginShellContribution, StructuredTestParsersAndBranchCoverageWork)
{
    const QString junit = QStringLiteral(
        "<testsuite name=\"Math\">"
        "<testcase classname=\"Math\" name=\"Adds\" time=\"0.012\"/>"
        "<testcase classname=\"Math\" name=\"Div\" time=\"0.004\">"
        "<failure message=\"bad\">expected 2 got 3</failure>"
        "</testcase></testsuite>");
    const auto junitEvents = LightCpp::Plugin::parseJUnitXmlTestEvents(junit);
    ASSERT_EQ(junitEvents.size(), 2);
    EXPECT_EQ(junitEvents[0].status, LightCpp::Plugin::TestStatus::Passed);
    EXPECT_EQ(junitEvents[1].status, LightCpp::Plugin::TestStatus::Failed);

    const QString gtestJson = QStringLiteral(
        "{\"testsuites\":[{\"name\":\"Suite\","
        "\"testsuite\":[{\"name\":\"Ok\",\"time\":\"0.002s\","
        "\"status\":\"RUN\",\"failures\":[]}]}]}");
    const auto gtestEvents = LightCpp::Plugin::parseGTestJsonTestEvents(gtestJson);
    ASSERT_EQ(gtestEvents.size(), 1);
    EXPECT_EQ(gtestEvents[0].status, LightCpp::Plugin::TestStatus::Passed);

    struct StubCov final : LightCpp::Plugin::CoverageProvider {
        QString id() const override { return QStringLiteral("lcov"); }
        QStringList formats() const override { return {QStringLiteral("lcov")}; }
        bool canParse(const QString&) const override { return true; }
        LightCpp::Plugin::CoverageReport parse(const QString&) const override
        {
            return {};
        }
    };
    StubCov cov;
    const auto structured = cov.parseStructured(QStringLiteral(
        "SF:main.cpp\nDA:1,3\nBRDA:2,0,0,-\nBRDA:2,0,1,4\nend_of_record\n"));
    EXPECT_EQ(structured.lineHitsByFile.value(QStringLiteral("main.cpp")).size(), 1);
    EXPECT_EQ(structured.branchHitsByFile.value(QStringLiteral("main.cpp")).size(), 2);
    EXPECT_EQ(structured.branchHitsByFile.value(QStringLiteral("main.cpp"))[0].hitCount, -1);
}

#include "PluginShellContributionTests.moc"
