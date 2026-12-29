// MarkdownPlugin — dedicated C++ Markdown plugin for LightCpp.
//
// Replaces the minimal LanguageBasics/markdown.cpp stub with a full-featured,
// SDK-compatible plugin providing:
// - Stateful Markdown syntax highlighting (MarkdownSyntaxHighlighter)
// - Live HTML preview, heading outline, and document statistics panels
//   hosted through IdeServices::showPluginPanel()
// - marksman LSP integration (LanguageServerProvider)
// - prettier --parser markdown formatting (DocumentFormatter)
// - markdownlint output parsing (DiagnosticsParser)

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

namespace LightCpp::Plugin::Markdown {

class MarkdownPlugin : public QObject,
                       public Plugin,
                       public SyntaxHighlighterProvider,
                       public LanguageServerProvider,
                       public DocumentFormatter,
                       public DiagnosticsParser {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::SyntaxHighlighterProvider
                 LightCpp::Plugin::LanguageServerProvider
                 LightCpp::Plugin::DocumentFormatter
                 LightCpp::Plugin::DiagnosticsParser)
public:
    explicit MarkdownPlugin(QObject* parent = nullptr);
    ~MarkdownPlugin() override;

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    // --- SyntaxHighlighterProvider -----------------------------------------
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QString displayName() const override;
    [[nodiscard]] QString displayNameForFile(const QString& path) const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] QSyntaxHighlighter*
    createHighlighter(QTextDocument* document) const override;

    // --- LanguageServerProvider --------------------------------------------
    [[nodiscard]] QString id() const override;
    [[nodiscard]] bool isAvailable() const override;
    [[nodiscard]] LanguageServerLaunch
    launch(const LanguageServerContext& context) const override;

    // --- DocumentFormatter -------------------------------------------------
    [[nodiscard]] bool isAvailable(const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForBuffer(const QString& filePath,
                     const FormatOptions& options) const override;
    [[nodiscard]] FormatCommand
    commandForFile(const QString& filePath,
                   const FormatOptions& options) const override;

    // --- DiagnosticsParser -------------------------------------------------
    bool parseLine(const QString& line, PluginDiagnostic* out) const override;

private:
    void showPreview();
    void showOutline();
    void showStats();
    void refreshOpenPanels();

    IdeServices* services_ = nullptr;
    int savedSubId_ = 0;
    int activeChangedSubId_ = 0;
    bool previewOpen_ = false;
    bool outlineOpen_ = false;
};

}  // namespace LightCpp::Plugin::Markdown
