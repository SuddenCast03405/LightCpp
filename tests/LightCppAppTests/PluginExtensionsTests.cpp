// PluginExtensionsTests — the host-side registries behind the UI extension
// points. No MainWindow is constructed here: the registry is deliberately
// independent of the window, so what a plugin registers and how the host
// resolves it can be pinned without a GUI.

#include "LightCpp/App/PluginExtensions.hpp"

#include <gtest/gtest.h>

#include <QWidget>

namespace {

using LightCpp::App::PluginExtensions;
using LightCpp::Plugin::FileDialogKind;
using LightCpp::Plugin::ProjectTemplate;
using LightCpp::Plugin::SettingsPageSpec;

TEST(PluginExtensionsTest, WildcardPatternMatchesFileNameOnly)
{
    EXPECT_TRUE(PluginExtensions::patternMatches(QStringLiteral("*.md"),
                                                 QStringLiteral("/a/b/x.md")));
    EXPECT_TRUE(PluginExtensions::patternMatches(QStringLiteral("*.md"),
                                                 QStringLiteral("x.MD")));
    EXPECT_FALSE(PluginExtensions::patternMatches(QStringLiteral("*.md"),
                                                  QStringLiteral("x.txt")));
    EXPECT_TRUE(PluginExtensions::patternMatches(QStringLiteral("*"),
                                                 QStringLiteral("anything")));
    // The pattern is about the file name, not a directory above it.
    EXPECT_FALSE(PluginExtensions::patternMatches(QStringLiteral("*.md"),
                                                  QStringLiteral("/md/x.txt")));
}

TEST(PluginExtensionsTest, EditorFactoryIsPickedByPatternAndCanDecline)
{
    PluginExtensions extensions_;
    QWidget* accepted = new QWidget;
    extensions_.registerEditorFactory(
        QStringLiteral("p1"), QStringLiteral("*.md"),
        [accepted](const QString&, const QString&) { return accepted; });
    extensions_.registerEditorFactory(
        QStringLiteral("p2"), QStringLiteral("*"),
        [](const QString&, const QString&) { return nullptr; });

    EXPECT_EQ(extensions_.createEditor(QStringLiteral("/tmp/a.md"),
                                       QStringLiteral("text")),
              accepted);
    // "*" declines, so a file no earlier factory claims falls through.
    EXPECT_EQ(extensions_.createEditor(QStringLiteral("/tmp/a.txt"),
                                       QStringLiteral("text")),
              nullptr);

    extensions_.removeEditorFactories(QStringLiteral("p1"));
    EXPECT_TRUE(extensions_.editorFactories().isEmpty() == false);
    EXPECT_EQ(extensions_.createEditor(QStringLiteral("/tmp/a.md"),
                                       QStringLiteral("text")),
              nullptr);
    delete accepted;
}

TEST(PluginExtensionsTest, StartupPageFactoryCanBeSetAndCleared)
{
    PluginExtensions extensions_;
    EXPECT_FALSE(extensions_.hasStartupPageFactory());
    extensions_.setStartupPageFactory(
        QStringLiteral("p1"), [] { return new QWidget; });
    ASSERT_TRUE(extensions_.hasStartupPageFactory());
    EXPECT_EQ(extensions_.startupPagePlugin(), QStringLiteral("p1"));
    QWidget* page = extensions_.createStartupPage();
    ASSERT_NE(page, nullptr);
    delete page;

    extensions_.clearStartupPageFactory(QStringLiteral("other"));
    EXPECT_TRUE(extensions_.hasStartupPageFactory());
    extensions_.clearStartupPageFactory(QStringLiteral("p1"));
    EXPECT_FALSE(extensions_.hasStartupPageFactory());
}

TEST(PluginExtensionsTest, NewestFileDialogProviderWins)
{
    PluginExtensions extensions_;
    EXPECT_FALSE(extensions_.hasFileDialogProvider());
    extensions_.setFileDialogProvider(
        QStringLiteral("p1"),
        [](FileDialogKind, const QString&, const QString&, const QString&) {
            return QStringList{QStringLiteral("one")};
        });
    extensions_.setFileDialogProvider(
        QStringLiteral("p2"),
        [](FileDialogKind, const QString&, const QString&, const QString&) {
            return QStringList{QStringLiteral("two")};
        });
    EXPECT_EQ(extensions_.requestFileDialog(FileDialogKind::OpenFile,
                                            QString(), QString(), QString()),
              QStringList{QStringLiteral("two")});

    extensions_.clearFileDialogProvider(QStringLiteral("p1"));
    EXPECT_TRUE(extensions_.hasFileDialogProvider());
    extensions_.clearFileDialogProvider(QStringLiteral("p2"));
    EXPECT_FALSE(extensions_.hasFileDialogProvider());
    EXPECT_TRUE(extensions_.requestFileDialog(FileDialogKind::SaveFile,
                                              QString(), QString(), QString())
                    .isEmpty());
}

TEST(PluginExtensionsTest, ProjectTemplatesReplaceByPluginAndId)
{
    PluginExtensions extensions_;
    ProjectTemplate first;
    first.id = QStringLiteral("cmake");
    first.label = QStringLiteral("Empty CMake");
    first.create = [](const QString&) { return true; };
    extensions_.registerProjectTemplate(QStringLiteral("p1"), first);

    ProjectTemplate relabeled = first;
    relabeled.label = QStringLiteral("CMake App");
    extensions_.registerProjectTemplate(QStringLiteral("p1"), relabeled);

    const auto templates = extensions_.projectTemplates();
    ASSERT_EQ(templates.size(), 1);
    EXPECT_EQ(templates.first().spec.label, QStringLiteral("CMake App"));

    // Same id from another plugin is a separate entry.
    extensions_.registerProjectTemplate(QStringLiteral("p2"), first);
    EXPECT_EQ(extensions_.projectTemplates().size(), 2);

    extensions_.removeProjectTemplates(QStringLiteral("p1"));
    const auto remaining = extensions_.projectTemplates();
    ASSERT_EQ(remaining.size(), 1);
    EXPECT_EQ(remaining.first().plugin, QStringLiteral("p2"));
}

TEST(PluginExtensionsTest, SettingsPagesAreRemovedPerPlugin)
{
    PluginExtensions extensions_;
    SettingsPageSpec page;
    page.id = QStringLiteral("extra");
    page.title = QStringLiteral("Extra");
    page.create = [] { return new QWidget; };
    extensions_.registerSettingsPage(QStringLiteral("p1"), page);

    SettingsPageSpec replacement = page;
    replacement.id = QStringLiteral("toolchains");
    replacement.replaces = QStringLiteral("toolchains");
    extensions_.registerSettingsPage(QStringLiteral("p2"), replacement);

    EXPECT_EQ(extensions_.settingsPages().size(), 2);
    extensions_.removeSettingsPages(QStringLiteral("p1"));
    const auto pages = extensions_.settingsPages();
    ASSERT_EQ(pages.size(), 1);
    EXPECT_EQ(pages.first().spec.replaces, QStringLiteral("toolchains"));
}

}  // namespace
