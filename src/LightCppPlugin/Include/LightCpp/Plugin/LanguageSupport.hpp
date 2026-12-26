// LanguageSupport — the extension points through which a language plugin
// supplies what the IDE needs for one language: syntax highlighting, a
// formatter command line, and a compiler-diagnostic parser.
//
// Why these live here rather than in LightCppApp: before this file, every
// C/C++ specific rule (the keyword table, the clang-format invocation, the
// GCC/MSVC diagnostic grammar) was compiled into the IDE. `cpp-base` and
// `clang-core` were then only manifest entries with nothing to contribute.
// These three interfaces give them something real to register, so the IDE
// core can stop knowing C++ at all and a missing plugin degrades to plain
// text instead of breaking the editor.
//
// The interfaces are deliberately narrow and free of state: a provider is a
// pure answerer ("what patterns do you claim?", "what command line would you
// run?", "is this line a diagnostic?"). Running processes, owning widgets and
// scheduling stay in the host, which keeps plugin code testable without a
// window and keeps the ABI surface small.

#pragma once

#include <QObject>  // Q_DECLARE_INTERFACE
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/PluginTypes.hpp"

class QSyntaxHighlighter;
class QTextDocument;

namespace LightCpp::Plugin {

/// Supplies a syntax highlighter for the files it claims.
///
/// The host asks highlighterFor(path) once per editor and otherwise forgets
/// about it: with no provider installed the editor simply shows plain text.
/// That is the intended behaviour — highlighting belongs to `cpp-base`, so
/// disabling that plugin removes the colouring rather than falling back to a
/// copy compiled into the IDE.
class SyntaxHighlighterProvider {
public:
    virtual ~SyntaxHighlighterProvider() = default;

    /// Stable language id, e.g. "cpp". Used for logging and for the plugin
    /// panel; routing is done by filePatterns().
    [[nodiscard]] virtual QString languageId() const = 0;

    /// Human-readable name shown in the status-bar file-type picker and the
    /// settings page. The default keeps old plugins usable: they show their
    /// language id until they choose a nicer label.
    [[nodiscard]] virtual QString displayName() const { return languageId(); }

    /// The label for one concrete file. Languages that distinguish variants
    /// by extension (JSON vs JSONL, C++ vs C header) override this; the
    /// default is the language-wide displayName().
    [[nodiscard]] virtual QString displayNameForFile(
        const QString& /*filePath*/) const
    {
        return displayName();
    }

    /// Glob patterns this provider claims, e.g. {"*.cpp", "*.h", "*.hpp"}.
    /// An empty list means "claims nothing" — a provider that wants every
    /// file must list "*".
    [[nodiscard]] virtual QStringList filePatterns() const = 0;

    /// Build a highlighter bound to `document`. Ownership passes to the
    /// caller (QSyntaxHighlighter parents itself to the document, so letting
    /// QSyntaxHighlighter do that is fine). Returning nullptr means "I claim
    /// this pattern but cannot highlight it", and the editor stays plain.
    [[nodiscard]] virtual QSyntaxHighlighter*
    createHighlighter(QTextDocument* document) const = 0;
};

/// Supplies the command lines used to format a buffer or a tree of files.
///
/// The host still owns the process, the queue and the undo grouping; the
/// provider only decides *what* to run. Splitting it this way means a plugin
/// cannot block the UI thread, and the flag logic is a pure function that can
/// be unit-tested without a clang-format binary.
class DocumentFormatter {
public:
    virtual ~DocumentFormatter() = default;

    [[nodiscard]] virtual QString languageId() const = 0;
    [[nodiscard]] virtual QStringList filePatterns() const = 0;

    /// Whether the tool this provider needs is actually installed. `options`
    /// carries the settings override, so a project that pins an explicit
    /// path reports availability for that path and not for PATH's copy.
    [[nodiscard]] virtual bool isAvailable(const FormatOptions& options) const = 0;

    /// The executable and arguments for formatting one in-memory buffer.
    /// The host pipes the buffer text to stdin and replaces it with stdout,
    /// so the command must read stdin and write stdout.
    [[nodiscard]] virtual FormatCommand
    commandForBuffer(const QString& filePath,
                     const FormatOptions& options) const = 0;

    /// The executable and arguments for formatting `filePath` in place. The
    /// host runs these one file at a time and re-reads the file afterwards.
    [[nodiscard]] virtual FormatCommand
    commandForFile(const QString& filePath,
                   const FormatOptions& options) const = 0;

    /// Optional command for formatting only `range` of an in-memory buffer.
    /// Defaults to full-buffer formatting so older plugins stay compatible.
    [[nodiscard]] virtual FormatCommand
    commandForRange(const QString& filePath, const FormatRange& range,
                    const FormatOptions& options) const
    {
        (void)range;
        return commandForBuffer(filePath, options);
    }

    /// Optional discovery of project-local formatter config (e.g. .clang-format).
    [[nodiscard]] virtual FormatConfigInfo
    discoverConfig(const QString& filePath) const
    {
        (void)filePath;
        return {};
    }

    /// Whether this formatter opts into automatic format-on-save by default.
    [[nodiscard]] virtual bool supportsFormatOnSave() const { return false; }

    /// Optional parser converting formatter stderr lines into diagnostics.
    [[nodiscard]] virtual QList<FormatDiagnostic>
    parseDiagnostics(const QString& filePath, const QString& stderrText) const
    {
        (void)filePath;
        (void)stderrText;
        return {};
    }
};

/// Parses one line of build output into a diagnostic.
///
/// Compilers do not share a diagnostic grammar (GCC prints
/// `file:line:col: error: msg`, MSVC prints `file(line,col): error C1234:
/// msg`), and the grammar belongs to the toolchain a plugin wraps, not to the
/// IDE. A line the parser does not recognise returns false and the host
/// keeps it as plain output.
class DiagnosticsParser {
public:
    virtual ~DiagnosticsParser() = default;

    [[nodiscard]] virtual QString languageId() const = 0;

    /// True when `line` is a diagnostic and `out` was filled.
    virtual bool parseLine(const QString& line, PluginDiagnostic* out) const = 0;
};

}  // namespace LightCpp::Plugin

// The IIDs are part of the ABI: a plugin built against a newer header that
// changes one of these strings will not be cast successfully by an older
// host, which is the intended failure mode (silent no-op instead of a crash).
// 1.1 adds the display-name hooks used by the file-type picker. The IID is
// bumped so a plugin built against 1.0 fails the cast (plain text) instead of
// calling a vtable slot its class does not have.
Q_DECLARE_INTERFACE(LightCpp::Plugin::SyntaxHighlighterProvider,
                    "org.lightcpp.SyntaxHighlighterProvider/1.1")
Q_DECLARE_INTERFACE(LightCpp::Plugin::DocumentFormatter,
                    "org.lightcpp.DocumentFormatter/1.0")
Q_DECLARE_INTERFACE(LightCpp::Plugin::DiagnosticsParser,
                    "org.lightcpp.DiagnosticsParser/1.0")
