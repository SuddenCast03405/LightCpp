// PluginUiRegistryTests — the selection rules behind the widget-level plugin
// extension points. No MainWindow is constructed: priority, tie-breaking,
// glob matching and per-plugin removal are pure logic.

#include "LightCpp/App/PluginUiRegistry.hpp"

#include <gtest/gtest.h>

#include <utility>

namespace
{

class DummyStartup : public LightCpp::Plugin::StartupPageProvider
{
public:
    DummyStartup(QString title, int priority)
        : title_(std::move(title))
        , priority_(priority)
    {
    }
    QString title() const override { return title_; }
    int priority() const override { return priority_; }
    QWidget* createPage(QWidget*) override { return nullptr; }

private:
    QString title_;
    int priority_;
};

class DummyEditor : public LightCpp::Plugin::EditorProvider
{
public:
    DummyEditor(QStringList patterns, int priority)
        : patterns_(std::move(patterns))
        , priority_(priority)
    {
    }
    QStringList filePatterns() const override { return patterns_; }
    int priority() const override { return priority_; }
    QWidget* createEditor(const QString&, QWidget*) override { return nullptr; }
    bool saveEditor(QWidget*, const QString&, QString*) override
    {
        return true;
    }
    bool isModified(const QWidget*) const override { return false; }

private:
    QStringList patterns_;
    int priority_;
};

class DummySettingsPage : public LightCpp::Plugin::SettingsPageProvider
{
public:
    DummySettingsPage(QString id, int priority)
        : id_(std::move(id))
        , priority_(priority)
    {
    }
    QString pageId() const override { return id_; }
    QString title() const override { return id_; }
    int priority() const override { return priority_; }
    QWidget* createPage(QWidget*) override { return nullptr; }

private:
    QString id_;
    int priority_;
};

class DummySideBar : public LightCpp::Plugin::SideBarProvider
{
public:
    DummySideBar(QString id, LightCpp::Plugin::SideBarSide side, int priority)
        : id_(std::move(id))
        , side_(side)
        , priority_(priority)
    {
    }
    QString panelId() const override { return id_; }
    QString title() const override { return id_; }
    LightCpp::Plugin::SideBarSide side() const override { return side_; }
    int priority() const override { return priority_; }
    QWidget* createPanel(QWidget*) override { return nullptr; }

private:
    QString id_;
    LightCpp::Plugin::SideBarSide side_;
    int priority_;
};

} // namespace

TEST(PluginUiRegistry, MatchesBareNamePatternsAndFullPaths)
{
    EXPECT_TRUE(LightCpp::App::PluginUiRegistry::matchesPattern(
        QStringLiteral("/tmp/project/README.md"), QStringLiteral("*.md")));
    EXPECT_TRUE(LightCpp::App::PluginUiRegistry::matchesPattern(
        QStringLiteral("/tmp/project/README.md"),
        QStringLiteral("/tmp/project/*.md")));
    EXPECT_FALSE(LightCpp::App::PluginUiRegistry::matchesPattern(
        QStringLiteral("/tmp/project/main.cpp"), QStringLiteral("*.md")));
    EXPECT_TRUE(LightCpp::App::PluginUiRegistry::matchesPattern(
        QStringLiteral("/tmp/anything"), QStringLiteral("*")));
    EXPECT_FALSE(LightCpp::App::PluginUiRegistry::matchesPattern(
        QStringLiteral("/tmp/anything"), QString()));
}

TEST(PluginUiRegistry, EditorPriorityThenRegistrationOrder)
{
    LightCpp::App::PluginUiRegistry registry;
    DummyEditor first({QStringLiteral("*.md")}, 1);
    DummyEditor second({QStringLiteral("*.md")}, 5);
    DummyEditor tieLater({QStringLiteral("*.md")}, 5);
    registry.registerEditor(QStringLiteral("a"), &first);
    registry.registerEditor(QStringLiteral("b"), &second);
    registry.registerEditor(QStringLiteral("c"), &tieLater);

    EXPECT_EQ(registry.editorFor(QStringLiteral("/tmp/notes.md")), &second);
    EXPECT_EQ(registry.editorFor(QStringLiteral("/tmp/main.cpp")), nullptr);
}

TEST(PluginUiRegistry, StartupPageUsesPriority)
{
    LightCpp::App::PluginUiRegistry registry;
    DummyStartup low(QStringLiteral("low"), 0);
    DummyStartup high(QStringLiteral("high"), 10);
    registry.registerStartupPage(QStringLiteral("a"), &low);
    registry.registerStartupPage(QStringLiteral("b"), &high);
    ASSERT_NE(registry.startupPage(), nullptr);
    EXPECT_EQ(registry.startupPage()->title(), QStringLiteral("high"));
}

TEST(PluginUiRegistry, SettingsPagesReplaceById)
{
    LightCpp::App::PluginUiRegistry registry;
    DummySettingsPage low(QStringLiteral("toolchains"), 1);
    DummySettingsPage high(QStringLiteral("toolchains"), 10);
    DummySettingsPage extra(QStringLiteral("deploy"), 0);
    registry.registerSettingsPage(QStringLiteral("a"), &low);
    registry.registerSettingsPage(QStringLiteral("b"), &high);
    registry.registerSettingsPage(QStringLiteral("c"), &extra);

    EXPECT_EQ(registry.settingsPageForId(QStringLiteral("toolchains")), &high);
    EXPECT_EQ(registry.settingsPageForId(QStringLiteral("deploy")), &extra);
    EXPECT_EQ(registry.settingsPageForId(QStringLiteral("missing")), nullptr);
    EXPECT_EQ(registry.settingsPages().size(), 3);
    EXPECT_EQ(registry.settingsPages().first(), &high);
}

TEST(PluginUiRegistry, SideBarsAreFilteredAndSorted)
{
    LightCpp::App::PluginUiRegistry registry;
    DummySideBar leftLow(QStringLiteral("one"),
                         LightCpp::Plugin::SideBarSide::Left, 1);
    DummySideBar leftHigh(QStringLiteral("two"),
                          LightCpp::Plugin::SideBarSide::Left, 9);
    DummySideBar right(QStringLiteral("three"),
                       LightCpp::Plugin::SideBarSide::Right, 0);
    registry.registerSideBar(QStringLiteral("a"), &leftLow);
    registry.registerSideBar(QStringLiteral("b"), &leftHigh);
    registry.registerSideBar(QStringLiteral("c"), &right);

    const auto left =
        registry.sideBarPanels(LightCpp::Plugin::SideBarSide::Left);
    ASSERT_EQ(left.size(), 2);
    EXPECT_EQ(left.first(), &leftHigh);
    EXPECT_EQ(left.last(), &leftLow);
    EXPECT_EQ(
        registry.sideBarPanels(LightCpp::Plugin::SideBarSide::Bottom).size(),
        0);
    EXPECT_EQ(
        registry.sideBarPanels(LightCpp::Plugin::SideBarSide::Right).size(), 1);
}

TEST(PluginUiRegistry, RemovePluginDropsEverythingItOwned)
{
    LightCpp::App::PluginUiRegistry registry;
    DummyEditor editor({QStringLiteral("*.md")}, 0);
    DummySideBar side(QStringLiteral("md"), LightCpp::Plugin::SideBarSide::Left,
                      0);
    registry.registerEditor(QStringLiteral("markdown"), &editor);
    registry.registerSideBar(QStringLiteral("markdown"), &side);
    EXPECT_EQ(registry.providerCount(), 2);

    registry.removePlugin(QStringLiteral("markdown"));
    EXPECT_EQ(registry.providerCount(), 0);
    EXPECT_EQ(registry.editorFor(QStringLiteral("/tmp/a.md")), nullptr);
}
