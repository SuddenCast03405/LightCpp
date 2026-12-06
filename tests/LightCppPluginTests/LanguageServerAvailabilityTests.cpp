// LanguageServerAvailabilityTests — an engine that is not installed must not
// win the routing by load order.
//
// The two real engines rank identically on purpose (which engine you use is a
// preference, not a quality ordering), so with neither preferred the manager
// previously returned whichever plugin loaded first. On a machine with clangd
// but no ccls that meant "auto" resolved to ccls, whose launch() came back
// empty — the host fell back, but only because it had a second code path for
// it. These tests pin the rule at the routing layer with two fakes whose
// availability is known, so the result cannot depend on what happens to be
// installed in the build container.

#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"

#include <gtest/gtest.h>

#include <QString>
#include <QStringList>

#include <memory>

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

/// A language server plugin whose only interesting property is whether its
/// executable exists.
class FakeEngine final : public QObject,
                         public LightCpp::Plugin::Plugin,
                         public LightCpp::Plugin::LanguageServerProvider {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::LanguageServerProvider)

public:
    // Q_OBJECT ends with a private: section (it disables copying there), so
    // the interface has to be reopened explicitly.
    FakeEngine(QString id, int priority, bool installed)
        : id_(std::move(id)), priority_(priority), installed_(installed)
    {
    }

    QString name() const override { return id_; }
    QString version() const override { return QStringLiteral("0"); }
    bool initialize(LightCpp::Plugin::IdeServices*) override { return true; }
    void shutdown() override {}

    [[nodiscard]] QString id() const override { return id_; }
    [[nodiscard]] QString languageId() const override
    {
        return QStringLiteral("zz");
    }
    [[nodiscard]] QStringList filePatterns() const override
    {
        return {QStringLiteral("*.zz")};
    }
    [[nodiscard]] int priority() const override { return priority_; }
    [[nodiscard]] bool isAvailable() const override { return installed_; }
    [[nodiscard]] LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext&) const override
    {
        LightCpp::Plugin::LanguageServerLaunch result;
        result.id = id_;
        if (installed_) {
            result.program = QStringLiteral("/usr/bin/") + id_;
        }
        result.languageId = languageId();
        return result;
    }

private:
    QString id_;
    int priority_ = 0;
    bool installed_ = false;
};

void addEngine(LightCpp::Plugin::PluginManager* manager, SilentServices* services,
               const QString& id, int priority, bool installed)
{
    manager->registerPlugin(
        std::make_unique<FakeEngine>(id, priority, installed), services,
        QStringLiteral("fake:") + id);
}

}  // namespace

#include "LanguageServerAvailabilityTests.moc"

TEST(LanguageServerAvailability, InstalledEngineBeatsLoadOrder)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    // Registered first and ranked higher: without the availability rule this
    // is the one auto routing would pick.
    addEngine(&manager, &services, QStringLiteral("ghost"), 100, false);
    addEngine(&manager, &services, QStringLiteral("real"), 10, true);

    auto* picked =
        manager.languageServerFor(QStringLiteral("/proj/a.zz"), QString());
    ASSERT_NE(picked, nullptr);
    EXPECT_EQ(picked->id(), QStringLiteral("real"));
}

TEST(LanguageServerAvailability, NamedEngineIsAnsweredAsAsked)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    addEngine(&manager, &services, QStringLiteral("ghost"), 100, false);
    addEngine(&manager, &services, QStringLiteral("real"), 10, true);

    // The user's explicit choice is not second-guessed: returning "real" here
    // would make the menu say "ghost" while the log said something else.
    auto* named = manager.languageServerFor(QStringLiteral("/proj/a.zz"),
                                            QStringLiteral("ghost"));
    ASSERT_NE(named, nullptr);
    EXPECT_EQ(named->id(), QStringLiteral("ghost"));
}

TEST(LanguageServerAvailability, NothingInstalledStillReportsTheClaimant)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    addEngine(&manager, &services, QStringLiteral("ghost"), 100, false);
    addEngine(&manager, &services, QStringLiteral("also-ghost"), 10, false);

    // "No engine is installed" must still come back as an engine, so the host
    // can say which binary is missing instead of "this language has no
    // support".
    auto* picked =
        manager.languageServerFor(QStringLiteral("/proj/a.zz"), QString());
    ASSERT_NE(picked, nullptr);
    EXPECT_EQ(picked->id(), QStringLiteral("ghost"));
}
