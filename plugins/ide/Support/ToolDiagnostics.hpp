// ToolDiagnostics — the DiagnosticsParser implementation shared by the
// language plugins whose toolchain prints file:line:col diagnostics.
//
// The IDE calls parseLine() for every build-log line, so the grammar data
// lives with the language plugin that owns the tool. This class only maps a
// regular expression's capture groups onto PluginDiagnostic: which group is
// the file, which are line and column, which carries the severity word, and
// whether the numbers are 1-based (nearly every tool) or 0-based.
//
// rustc is the exception that needs state. Its diagnostics arrive as a header
// line ("error[E0308]: mismatched types") followed by a location line
// ("  --> src/main.rs:3:9"). A grammar can therefore be marked as
// "location only": the header is remembered instead of reported, and the
// location line completes it. Reproducing that with a single stateless
// pattern is impossible, and reporting the header separately would show every
// Rust error twice.

#pragma once

#include "LightCpp/Plugin/LanguageSupport.hpp"

#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Support {

/// One line grammar of a tool's diagnostic output.
struct DiagnosticGrammar {
    QRegularExpression pattern;
    /// Capture group indices; 0 means "this line has no such field".
    int fileGroup = 1;
    int lineGroup = 2;
    int columnGroup = 3;
    /// Group whose text names the severity ("error", "warning", "note").
    /// 0 falls back to fixedSeverity.
    int severityGroup = 0;
    int messageGroup = 4;
    /// 1 = Error, 2 = Warning, 3 = Information. Matches the IDE's LSP codes.
    int fixedSeverity = 1;
    bool lineIsOneBased = true;
    bool columnIsOneBased = true;

    /// When set, the matched line carries only a location: the message and
    /// severity come from the most recent line that matched headerPattern.
    bool locationOnly = false;
    QRegularExpression headerPattern;
    int headerSeverityGroup = 1;
    int headerMessageGroup = 2;
};

/// Maps a severity word onto the IDE's LSP codes.
[[nodiscard]] inline int severityForText(const QString& text)
{
    const QString lowered = text.toLower();
    if (lowered.contains(QLatin1String("warn"))
        || lowered.startsWith(QLatin1Char('w'))) {
        return 2;
    }
    if (lowered.contains(QLatin1String("note"))
        || lowered.contains(QLatin1String("info"))
        || lowered.contains(QLatin1String("hint"))) {
        return 3;
    }
    return 1;
}

class ToolDiagnosticsParser final : public LightCpp::Plugin::DiagnosticsParser {
public:
    ToolDiagnosticsParser(QString languageId,
                          QList<DiagnosticGrammar> grammars)
        : languageId_(std::move(languageId)), grammars_(std::move(grammars))
    {
    }

    [[nodiscard]] QString languageId() const override { return languageId_; }

    bool parseLine(const QString& line,
                   LightCpp::Plugin::PluginDiagnostic* out) const override
    {
        if (out == nullptr || line.trimmed().isEmpty()) {
            return false;
        }
        for (const DiagnosticGrammar& grammar : grammars_) {
            if (grammar.locationOnly) {
                if (rememberHeader(grammar, line)) {
                    // The header is not a diagnostic on its own: the location
                    // line that follows it is.
                    return false;
                }
                const QRegularExpressionMatch match =
                    grammar.pattern.match(line);
                if (!match.hasMatch() || pendingMessage_.isEmpty()) {
                    continue;
                }
                fillLocation(grammar, match, out);
                out->severity = pendingSeverity_;
                out->message = pendingMessage_;
                pendingMessage_.clear();
                return true;
            }
            const QRegularExpressionMatch match = grammar.pattern.match(line);
            if (!match.hasMatch()) {
                continue;
            }
            fillLocation(grammar, match, out);
            out->severity =
                grammar.severityGroup > 0
                    ? severityForText(match.captured(grammar.severityGroup))
                    : grammar.fixedSeverity;
            out->message = grammar.messageGroup > 0
                               ? match.captured(grammar.messageGroup).trimmed()
                               : QString();
            return true;
        }
        return false;
    }

private:
    [[nodiscard]] bool rememberHeader(const DiagnosticGrammar& grammar,
                                      const QString& line) const
    {
        if (!grammar.headerPattern.isValid()) {
            return false;
        }
        const QRegularExpressionMatch header = grammar.headerPattern.match(line);
        if (!header.hasMatch()) {
            return false;
        }
        pendingSeverity_ =
            grammar.headerSeverityGroup > 0
                ? severityForText(header.captured(grammar.headerSeverityGroup))
                : grammar.fixedSeverity;
        pendingMessage_ =
            grammar.headerMessageGroup > 0
                ? header.captured(grammar.headerMessageGroup).trimmed()
                : QString();
        return true;
    }

    static void fillLocation(const DiagnosticGrammar& grammar,
                             const QRegularExpressionMatch& match,
                             LightCpp::Plugin::PluginDiagnostic* out)
    {
        out->file = grammar.fileGroup > 0
                        ? match.captured(grammar.fileGroup).trimmed()
                        : QString();
        if (grammar.lineGroup > 0) {
            const int number = match.captured(grammar.lineGroup).toInt();
            if (grammar.lineIsOneBased) {
                out->line = number > 0 ? number - 1 : 0;
            } else {
                out->line = number >= 0 ? number : 0;
            }
        } else {
            out->line = 0;
        }
        if (grammar.columnGroup > 0) {
            const int column = match.captured(grammar.columnGroup).toInt();
            if (grammar.columnIsOneBased) {
                out->column = column > 0 ? column - 1 : 0;
            } else {
                out->column = column >= 0 ? column : 0;
            }
        } else {
            out->column = 0;
        }
    }

    QString languageId_;
    QList<DiagnosticGrammar> grammars_;
    /// State for the header/location pair of the rustc grammar. The host
    /// feeds build-log lines in order, so remembering one header is enough;
    /// the next parsed location consumes it.
    mutable QString pendingMessage_;
    mutable int pendingSeverity_ = 1;
};

}  // namespace LightCpp::Plugins::Support
