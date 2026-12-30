// ClangCorePlugin — the clang-core plugin's contributions.
//
// Scope follows lightcpp.1.md §2: clangd-based LSP, clang-format (single file
// through clangd's built-in support, multi-file through the standalone tool),
// clang-tidy, and the discovery/settings behaviour around them.
//
// Two of those have a home here today. Formatting answers with a command
// line (DocumentFormatter). The language server answers with a launch
// configuration (LanguageServerProvider): program, flags, initialization
// options. The LSP *client* stays in the host — framing, handshake, document
// sync and process lifetime are identical for every server, and a plugin that
// had to own them would need a far wider interface than "how would you start
// your server?". clangd still belongs to this plugin in the way that matters:
// with the plugin gone there is no C/C++ server to start at all.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "ClangFormatFormatter.hpp"
#include "ClangdLanguageServer.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"
#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::ClangCore {

class ClangCorePlugin : public QObject,
                        public Plugin,
                        public DocumentFormatter,
                        public LanguageServerProvider,
                        public MenuBarActionProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::DocumentFormatter
                     LightCpp::Plugin::LanguageServerProvider
                     LightCpp::Plugin::MenuBarActionProvider)

public:
    explicit ClangCorePlugin(QObject* parent = nullptr);
    ~ClangCorePlugin() override;

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    // --- DocumentFormatter -------------------------------------------------
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] bool isAvailable(const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForBuffer(const QString& filePath,
                     const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForFile(const QString& filePath,
                   const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForRange(const QString& filePath, const FormatRange& range,
                    const FormatOptions& options) const override;
    [[nodiscard]] FormatConfigInfo
    discoverConfig(const QString& filePath) const override;
    [[nodiscard]] bool supportsFormatOnSave() const override;

    // --- LanguageServerProvider -------------------------------------------
    // languageId() and filePatterns() above are shared: one plugin, one
    // language, so the engine that colours/parses C++ is also the one that
    // serves it. Both interfaces declare the same signatures, and C++ lets a
    // single override satisfy both.
    [[nodiscard]] QString id() const override;
    [[nodiscard]] int priority() const override;
    [[nodiscard]] bool isAvailable() const override;
    [[nodiscard]] LanguageServerLaunch
    launch(const LanguageServerContext& context) const override;

    // --- MenuBarActionProvider --------------------------------------------
    [[nodiscard]] QList<MenuBarAction> menuBarActions() const override;
    void triggerMenuBarAction(const QString& id) override;

private:
    void runClangTidy();
    void editClangFormatConfig();
    IdeServices* services_ = nullptr;
    ClangFormatFormatter formatter_;
    ClangdLanguageServer server_;
};

}  // namespace LightCpp::Plugin::ClangCore
