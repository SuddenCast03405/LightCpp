// CclsPlugin — ccls as the alternative C/C++ language server.
//
// The plugin exists so that "clangd or ccls" is a choice between two plugins
// rather than a branch inside the host. Both claim the same files and declare
// the same priority; the settings' engine preference decides which one the
// host asks for a launch. Disabling this plugin removes ccls from the choice
// without disturbing clangd, and vice versa.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "CclsLanguageServer.hpp"
#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"

namespace LightCpp::Plugin::Ccls {

class CclsPlugin : public QObject,
                   public Plugin,
                   public LanguageServerProvider,
                   public MenuBarActionProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::MenuBarActionProvider)

public:
    explicit CclsPlugin(QObject* parent = nullptr);
    ~CclsPlugin() override;

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    // --- LanguageServerProvider --------------------------------------------
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] int priority() const override;
    [[nodiscard]] bool isAvailable() const override;
    [[nodiscard]] LanguageServerLaunch
    launch(const LanguageServerContext& context) const override;

    // --- MenuBarActionProvider --------------------------------------------
    [[nodiscard]] QList<MenuBarAction> menuBarActions() const override;
    void triggerMenuBarAction(const QString& id) override;

private:
    void showIndexStatus();
    IdeServices* services_ = nullptr;
    CclsLanguageServer server_;
};

}  // namespace LightCpp::Plugin::Ccls
