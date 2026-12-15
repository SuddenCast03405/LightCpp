// ThemeTests — the Default (system) theme must never load a QSS: the IDE
// starts with no stylesheet at all, and picking Default (system) in the
// settings page clears whatever the previous theme loaded.
//
// The suite has a QApplication (see CodeFormatterTests.cpp main()), so the
// application stylesheet can be inspected directly.

#include "LightCpp/App/Theme.hpp"

#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QWidget>

#include <gtest/gtest.h>

using LightCpp::App::Theme::Store;
using LightCpp::App::Theme::ThemeEntry;
using LightCpp::App::Theme::Tokens;

namespace {

QApplication* app()
{
    auto* instance = qobject_cast<QApplication*>(QCoreApplication::instance());
    EXPECT_NE(instance, nullptr) << "the test main() must create a QApplication";
    return instance;
}

/// A theme whose tokens differ from the defaults, so its generated
/// stylesheet is definitely non-empty.
ThemeEntry sampleTheme()
{
    ThemeEntry entry;
    entry.id = QStringLiteral("sample");
    entry.name = QStringLiteral("Sample");
    entry.tokens = LightCpp::App::Theme::defaults();
    entry.tokens.colors.insert(QStringLiteral("window"), QColor(0x10, 0x20, 0x30));
    return entry;
}

/// Put the theme store into a known state: only the built-in Default theme,
/// selected.
void resetStore(Store* store)
{
    *store = Store{};
    store->themes.append(ThemeEntry{});
    store->themes[0].id = QStringLiteral("default");
    store->themes[0].name = QStringLiteral("Default (system)");
    store->themes[0].tokens = LightCpp::App::Theme::defaults();
    store->currentId = QStringLiteral("default");
    LightCpp::App::Theme::saveStore(*store);
}

}  // namespace

TEST(ThemeTest, DefaultThemeLoadsNoStylesheetAtStartup)
{
    QApplication* application = app();
    ASSERT_NE(application, nullptr);

    Store store;
    resetStore(&store);
    application->setStyleSheet(QStringLiteral("QPushButton { color: red; }"));
    const Tokens tokens = LightCpp::App::Theme::applyStored(application);
    EXPECT_TRUE(application->styleSheet().isEmpty());
    EXPECT_FALSE(tokens.colors.isEmpty());
}

TEST(ThemeTest, ApplyingCustomThemeThenDefaultClearsTheStylesheet)
{
    QApplication* application = app();
    ASSERT_NE(application, nullptr);

    Store store;
    resetStore(&store);
    store.themes.append(sampleTheme());
    store.currentId = QStringLiteral("sample");
    LightCpp::App::Theme::saveStore(store);

    LightCpp::App::Theme::applyStored(application);
    EXPECT_FALSE(application->styleSheet().isEmpty()) << "a custom theme loads a QSS";

    store.currentId = QStringLiteral("default");
    LightCpp::App::Theme::saveStore(store);
    LightCpp::App::Theme::applyStored(application);
    EXPECT_TRUE(application->styleSheet().isEmpty())
        << "Default (system) must not load any QSS";

    resetStore(&store);
}

TEST(ThemeTest, SettingsPageOffersSystemDefaultFirstAndClearsQssWhenPicked)
{
    QApplication* application = app();
    ASSERT_NE(application, nullptr);

    Store store;
    resetStore(&store);
    store.themes.append(sampleTheme());
    store.currentId = QStringLiteral("sample");
    LightCpp::App::Theme::saveStore(store);
    LightCpp::App::Theme::applyStored(application);
    ASSERT_FALSE(application->styleSheet().isEmpty());

    QWidget* page = LightCpp::App::Theme::createSettingsPage(nullptr);
    ASSERT_NE(page, nullptr);
    auto* selector = page->findChild<QComboBox*>();
    ASSERT_NE(selector, nullptr);
    ASSERT_GE(selector->count(), 2);

    // The built-in Default (system) entry is always first.
    EXPECT_EQ(selector->itemData(0).toString(), QStringLiteral("default"));
    // The page opens on the stored current theme (the sample).
    EXPECT_EQ(selector->currentData().toString(), QStringLiteral("sample"));

    // Picking Default (system) applies it live and clears the stylesheet.
    selector->setCurrentIndex(0);
    EXPECT_EQ(selector->currentData().toString(), QStringLiteral("default"));
    EXPECT_TRUE(application->styleSheet().isEmpty());
    EXPECT_EQ(LightCpp::App::Theme::loadStore().currentId,
              QStringLiteral("default"));

    delete page;
    resetStore(&store);
}
