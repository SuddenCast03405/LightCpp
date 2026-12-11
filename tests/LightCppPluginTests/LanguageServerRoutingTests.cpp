// LanguageServerRoutingTests — two C/C++ engines, one interface.
//
// The property that makes the plugin split real is that routing is by the
// user's engine choice, not by which plugin happened to load first: clangd
// and ccls both claim *.cpp with the same priority, so only the preferred id
// can decide between them. Loaded through the real DLLs because that is the
// contract the IDE sees — qobject_cast across the plugin boundary is exactly
// what a host-only test would miss.

#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"

#include <gtest/gtest.h>

#include <QString>
#include <QStringList>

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

/// Load the whole built plugin directory, as the IDE does.
void loadAll(LightCpp::Plugin::PluginManager* manager, SilentServices* services)
{
    const QStringList errors =
        manager->loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                   services);
    ASSERT_TRUE(errors.isEmpty())
        << errors.join(QStringLiteral("; ")).toStdString();
}

}  // namespace

TEST(LanguageServerRouting, PreferredEngineDecidesBetweenTwoClaimants)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    LightCpp::Plugin::LanguageServerProvider* clangd =
        manager.languageServerFor(QStringLiteral("/proj/main.cpp"),
                                  QStringLiteral("clangd"));
    LightCpp::Plugin::LanguageServerProvider* ccls =
        manager.languageServerFor(QStringLiteral("/proj/main.cpp"),
                                  QStringLiteral("ccls"));
    if (clangd == nullptr || ccls == nullptr) {
        GTEST_SKIP() << "clang-core / ccls plugins were not built";
    }

    // Both claim the file; the id must be what separates them. If routing fell
    // back to load order, one of these would answer with the other engine.
    EXPECT_EQ(clangd->id(), QStringLiteral("clangd"));
    EXPECT_EQ(ccls->id(), QStringLiteral("ccls"));
    EXPECT_EQ(clangd->languageId(), QStringLiteral("cpp"));
    EXPECT_EQ(ccls->languageId(), QStringLiteral("cpp"));

    // Same rank on purpose: the engine choice is the only tie-breaker.
    EXPECT_EQ(clangd->priority(), ccls->priority());
}

TEST(LanguageServerRouting, UnknownPreferenceStillFindsACppEngine)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    // A stale setting ("ccls" after the ccls plugin was removed) must not turn
    // syntax checking off when another engine claims the file.
    auto* server = manager.languageServerFor(QStringLiteral("/proj/main.cpp"),
                                             QStringLiteral("no-such-engine"));
    if (server == nullptr) {
        GTEST_SKIP() << "no C/C++ language-server plugin was built";
    }
    EXPECT_TRUE(server->filePatterns().contains(QStringLiteral("*.cpp")));
}

TEST(LanguageServerRouting, OtherLanguagesAreNotServedByACppEngine)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    // Routing is by pattern: a Go file must never be handed to a C/C++ engine
    // even when the preference names one. It is now claimed by the Go plugin's
    // own gopls provider, which is the point of giving every language plugin a
    // LanguageServerProvider — so the assertion is "not clangd/ccls", not
    // "nullptr".
    auto* server = manager.languageServerFor(QStringLiteral("/proj/main.go"),
                                             QStringLiteral("clangd"));
    if (server == nullptr) {
        GTEST_SKIP() << "the Go language plugin was not built";
    }
    EXPECT_NE(server->id(), QStringLiteral("clangd"));
    EXPECT_NE(server->id(), QStringLiteral("ccls"));
    EXPECT_EQ(server->languageId(), QStringLiteral("go"));
}

TEST(LanguageServerRouting, LaunchCarriesTheEngineFlags)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);

    auto* clangd = manager.languageServerFor(QStringLiteral("/proj/main.cpp"),
                                             QStringLiteral("clangd"));
    if (clangd == nullptr) {
        GTEST_SKIP() << "clang-core plugin was not built";
    }

    LightCpp::Plugin::LanguageServerContext context;
    context.rootPath = QStringLiteral("/proj");
    context.filePath = QStringLiteral("/proj/main.cpp");
    context.toolPath = QStringLiteral("/opt/llvm/bin/clangd");
    const LightCpp::Plugin::LanguageServerLaunch launch =
        clangd->launch(context);

    EXPECT_EQ(launch.id, QStringLiteral("clangd"));
    // The explicit path is used as given — no PATH substitution.
    EXPECT_EQ(launch.program, QStringLiteral("/opt/llvm/bin/clangd"));
    EXPECT_TRUE(launch.arguments.contains(
        QStringLiteral("--background-index=false")));
    EXPECT_TRUE(launch.arguments.contains(QStringLiteral("--clang-tidy=false")));
}
