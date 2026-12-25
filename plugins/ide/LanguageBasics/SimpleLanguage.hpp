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
};

class SimpleLanguage : public QObject,
                       public LightCpp::Plugin::Plugin,
                       public LightCpp::Plugin::SyntaxHighlighterProvider,
                       public LightCpp::Plugin::LanguageServerProvider {
    Q_OBJECT
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::SyntaxHighlighterProvider
                 LightCpp::Plugin::LanguageServerProvider)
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

private:
    LanguageDescriptor descriptor_;
    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::Basics
