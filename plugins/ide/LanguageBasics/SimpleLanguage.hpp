// SimpleLanguage — the shared implementation behind the small language
// plugins (JSON, YAML, CSS, HTML, JavaScript, TypeScript, Java).
//
// Each plugin supplies only data: the extensions it claims, the LSP
// languageId, the server executable and a highlighter factory. File
// recognition, highlighting and the language-server launch are the same
// code for all of them, so a new language is a descriptor rather than a new
// copy of the host plumbing.

#pragma once

#include "LightCpp/Plugin/LanguageHighlighter.hpp"
#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

class QSyntaxHighlighter;
class QTextDocument;

namespace LightCpp::Plugins::Basics {

/// Generates a highlighter already attached to `document`. Empty means the
/// language is claimed but not coloured.
using HighlighterFactory =
    std::function<QSyntaxHighlighter*(QTextDocument*)>;

struct LanguageDescriptor {
    const char* pluginName;
    const char* version;
    /// Extensions without the leading dot, e.g. {"json", "jsonc"}.
    QStringList extensions;
    QString displayName;
    /// LSP languageId sent for the common case.
    QString languageId;
    /// Stable engine id for the language-server log and the engine choice.
    QString serverId;
    /// Executable name; empty means this plugin provides no server.
    QString serverProgram;
    QStringList serverArguments;
    /// Additional glob patterns that are not `*.<extension>`, e.g. the
    /// dotfile `.editorconfig`.
    QStringList extraPatterns;
    /// Optional per-file override, e.g. .jsonc is `jsonc`, not `json`.
    std::function<QString(const QString&)> languageIdForFile;
    HighlighterFactory highlighter;
    /// Plugin id the IDE stores this plugin's settings page under (the
    /// metadata `id`, e.g. "lang-json"). Empty means the plugin declares no
    /// settings page.
    QString settingsId;
    /// External formatter. Empty means this language has none, and the
    /// Formatter interface is not offered at all.
    QString formatterProgram;
    /// Arguments for formatting a buffer. `{file}` is replaced with the
    /// buffer's path so a tool such as prettier can pick the right parser.
    QStringList formatterBufferArgs;
    /// Arguments for formatting a file in place. `{file}` is replaced with
    /// the path; without a placeholder the path is appended.
    QStringList formatterFileArgs;
};

class SimpleLanguage : public QObject,
                       public LightCpp::Plugin::Plugin,
                       public LightCpp::Plugin::SyntaxHighlighterProvider,
                       public LightCpp::Plugin::LanguageServerProvider,
                       public LightCpp::Plugin::DocumentFormatter,
                       public LightCpp::Plugin::SettingsSchemaProvider {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::SyntaxHighlighterProvider
                 LightCpp::Plugin::LanguageServerProvider
                 LightCpp::Plugin::DocumentFormatter
                 LightCpp::Plugin::SettingsSchemaProvider)
public:
    explicit SimpleLanguage(LanguageDescriptor descriptor);
    ~SimpleLanguage() override = default;

    QString name() const override
    {
        return QString::fromLatin1(descriptor_.pluginName);
    }
    QString version() const override
    {
        return QString::fromLatin1(descriptor_.version);
    }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override;
    void shutdown() override { services_ = nullptr; }

    // --- SyntaxHighlighterProvider ---------------------------------------
    QString languageId() const override { return descriptor_.languageId; }
    QString displayName() const override;
    QString displayNameForFile(const QString& path) const override;
    QStringList filePatterns() const override;
    QSyntaxHighlighter*
    createHighlighter(QTextDocument* document) const override;

    // --- LanguageServerProvider ------------------------------------------
    QString id() const override
    {
        return descriptor_.serverId.isEmpty() ? descriptor_.languageId
                                              : descriptor_.serverId;
    }
    bool isAvailable() const override;
    LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext& context) const override;

    // --- DocumentFormatter ------------------------------------------------
    [[nodiscard]] bool isAvailable(
        const LightCpp::Plugin::FormatOptions& options) const override;
    [[nodiscard]] LightCpp::Plugin::FormatCommand commandForBuffer(
        const QString& filePath,
        const LightCpp::Plugin::FormatOptions& options) const override;
    [[nodiscard]] LightCpp::Plugin::FormatCommand commandForFile(
        const QString& filePath,
        const LightCpp::Plugin::FormatOptions& options) const override;
    [[nodiscard]] bool supportsFormatOnSave() const override
    {
        return !descriptor_.formatterProgram.isEmpty();
    }

    // --- SettingsSchemaProvider -------------------------------------------
    /// The page only offers what this plugin really starts: the language
    /// server and its extra arguments. Empty when the plugin has no server.
    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override;

private:
    [[nodiscard]] QString settingsId() const
    {
        return descriptor_.settingsId;
    }

    LanguageDescriptor descriptor_;
    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::Basics
