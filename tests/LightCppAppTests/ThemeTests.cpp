// ThemeTests — the Default (system) theme must never load a QSS: the IDE
// starts with no stylesheet at all, and picking Default (system) in the
// settings page clears whatever the previous theme loaded.
//
// The suite has a QApplication (see CodeFormatterTests.cpp main()), so the
// application stylesheet can be inspected directly.

#include "LightCpp/App/CustomTitleBar.hpp"
#include "LightCpp/App/SurfaceCompositor.hpp"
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

TEST(ThemeTest, SanitizesUnsafePluginQssAndFallsBackSafely)
{
    auto* application = qobject_cast<QApplication*>(QCoreApplication::instance());
    ASSERT_NE(application, nullptr);

    QString reason;
    EXPECT_TRUE(LightCpp::App::Theme::sanitizeQssFragment(
                    QStringLiteral("QWidget { background: url(https://evil.test/x.png); }"),
                    &reason)
                    .isEmpty());
    EXPECT_FALSE(reason.isEmpty());

    reason.clear();
    EXPECT_TRUE(LightCpp::App::Theme::sanitizeQssFragment(
                    QStringLiteral("@import \"foo.qss\";"), &reason)
                    .isEmpty());

    reason.clear();
    EXPECT_TRUE(LightCpp::App::Theme::sanitizeQssFragment(
                    QStringLiteral("QWidget { color: red;"), &reason)
                    .isEmpty());

    const QString safe = LightCpp::App::Theme::sanitizeQssFragment(
        QStringLiteral("QWidget#outputPanel { border: 1px solid #444; }"));
    EXPECT_FALSE(safe.isEmpty());

    LightCpp::App::Theme::Store store = LightCpp::App::Theme::loadStore();
    QString error;
    EXPECT_FALSE(LightCpp::App::Theme::applyStoreWithFallback(
        application, store, QStringLiteral("default"),
        {QStringLiteral("QWidget { color: "), safe}, &error));
    EXPECT_TRUE(application->styleSheet().contains(
        QStringLiteral("QWidget#outputPanel")));
    application->setStyleSheet(QString());
}

TEST(ThemeTest, SurfaceCompositorInheritsGlobalBackgroundAndEnsuresContrast)
{
    LightCpp::App::SurfaceCompositor compositor;
    LightCpp::App::SurfaceCompositor::Configuration cfg;
    cfg.renderMode =
        LightCpp::Plugin::WindowRenderMode::BackdropTranslucentContentOpaque;
    cfg.windowOpacity = 0.85;
    LightCpp::Plugin::SurfaceRoleStyle global;
    global.backgroundImage = QStringLiteral("/nonexistent/backdrop.png");
    global.tintColor = QStringLiteral("#1e2028");
    global.opacity = 0.7;
    global.blurRadius = 12;
    cfg.styles.insert(LightCpp::Plugin::SurfaceRole::Window, global);
    compositor.setConfiguration(cfg);

    const auto effective = compositor.effectiveStyle(
        LightCpp::Plugin::SurfaceRole::OutputText);
    EXPECT_EQ(effective.backgroundImage, global.backgroundImage);
    EXPECT_EQ(effective.tintColor, global.tintColor);
    EXPECT_EQ(effective.blurRadius, 12);

    const QColor scrim =
        LightCpp::App::SurfaceCompositor::ensureReadableScrim(
            QColor(120, 120, 120, 30), QColor(Qt::white), 4.5);
    EXPECT_GT(scrim.alpha(), 30);
    EXPECT_GE(LightCpp::App::SurfaceCompositor::contrastRatio(
                  QColor(Qt::black), QColor(Qt::white)),
              20.0);

    LightCpp::App::CustomTitleBar bar;
    bar.setTitleText(QStringLiteral("My IDE"), QStringLiteral("master"));
    EXPECT_EQ(bar.titleText(), QStringLiteral("My IDE"));
    EXPECT_EQ(bar.subtitleText(), QStringLiteral("master"));
}
