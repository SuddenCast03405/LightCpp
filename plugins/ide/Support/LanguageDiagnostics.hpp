// LanguageDiagnostics — the build-tool grammars of the language plugins.
//
// One place for "what does this toolchain print", so the plugin is a
// delegation and the tests can feed real captured lines through the same
// parser the IDE runs. The grammars are deliberately narrow: the IDE tries
// every installed parser on every build-log line, so a pattern that also
// matches unrelated output would turn ordinary log text into problems.
//
// Line and column numbers in the patterns are 1-based, because that is what
// these tools print; PluginDiagnostic itself is 0-based (see PluginTypes.hpp)
// and ToolDiagnosticsParser does the conversion.
//
// Not covered on purpose: JSON, YAML, CSS, HTML and INI have no build tool
// whose diagnostics these plugins could parse — their problems come from the
// language server. Their entries in manifests/*/plugin.json are declarations
// of intent, and the parser returns false for every line.

#pragma once

#include "ToolDiagnostics.hpp"

#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Support {

namespace detail {

/// The shared "file:line:col: severity: message" shape used by
/// zig, javac (without a column) and most other compilers.
[[nodiscard]] inline DiagnosticGrammar colonGrammar(const QString& pattern,
                                                    int fileGroup, int lineGroup,
                                                    int columnGroup,
                                                    int severityGroup,
                                                    int messageGroup,
                                                    int fixedSeverity = 1)
{
    DiagnosticGrammar grammar;
    grammar.pattern = QRegularExpression(
        pattern, QRegularExpression::CaseInsensitiveOption);
    grammar.fileGroup = fileGroup;
    grammar.lineGroup = lineGroup;
    grammar.columnGroup = columnGroup;
    grammar.severityGroup = severityGroup;
    grammar.messageGroup = messageGroup;
    grammar.fixedSeverity = fixedSeverity;
    return grammar;
}

}  // namespace detail

[[nodiscard]] inline QList<DiagnosticGrammar> goDiagnosticGrammars()
{
    QList<DiagnosticGrammar> grammars;
    // go vet prefixes the location with "vet: "; its findings are warnings,
    // while the same shape without the prefix is a compile error.
    grammars.append(detail::colonGrammar(
        QStringLiteral(R"(^vet:\s*(.+?\.go):(\d+):(\d+):\s*(.+)$)"), 1, 2, 3,
        0, 4, 2));
    grammars.append(detail::colonGrammar(
        QStringLiteral(R"(^(.+?\.go):(\d+):(\d+):\s*(.+)$)"), 1, 2, 3, 0, 4,
        1));
    return grammars;
}

[[nodiscard]] inline QList<DiagnosticGrammar> rustDiagnosticGrammars()
{
    QList<DiagnosticGrammar> grammars;
    // Short form (cargo build --message-format short, or rustc directly).
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^(.+?\.rs):(\d+):(\d+):\s*(error|warning)(?:\[[A-Za-z0-9]+\])?:\s*(.+)$)"),
        1, 2, 3, 4, 5));
    // Block form (plain cargo build): the header carries severity and
    // message, the " --> " line carries the location.
    DiagnosticGrammar block = detail::colonGrammar(
        QStringLiteral(R"(^\s*-->\s*(.+?\.rs):(\d+):(\d+))"), 1, 2, 3, 0, 0, 1);
    block.locationOnly = true;
    block.headerPattern = QRegularExpression(QStringLiteral(
        R"(^(error|warning)(?:\[[A-Za-z0-9]+\])?:\s*(.+)$)"));
    block.headerSeverityGroup = 1;
    block.headerMessageGroup = 2;
    grammars.append(block);
    return grammars;
}

[[nodiscard]] inline QList<DiagnosticGrammar> pythonDiagnosticGrammars()
{
    QList<DiagnosticGrammar> grammars;
    // pyright: "file.py:3:5 - error: message".
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^(.+?\.pyi?):(\d+):(\d+)\s+-\s+(error|warning|information):\s*(.+)$)"),
        1, 2, 3, 4, 5));
    // ruff: "file.py:1:1: E501 Line too long". The rule code decides the
    // severity (W-prefixed codes are warnings); severityForText() reads it.
    grammars.append(detail::colonGrammar(
        QStringLiteral(R"(^(.+?\.pyi?):(\d+):(\d+):\s*([A-Z]+[0-9]+)\s+(.+)$)"),
        1, 2, 3, 4, 5));
    // mypy, with or without a column.
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^(.+?\.pyi?):(\d+):\s*(?:(\d+):\s*)?(error|warning|note):\s*(.+)$)"),
        1, 2, 3, 4, 5));
    return grammars;
}

[[nodiscard]] inline QList<DiagnosticGrammar> zigDiagnosticGrammars()
{
    QList<DiagnosticGrammar> grammars;
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^(.+?\.zig):(\d+):(\d+):\s*(error|warning|note):\s*(.+)$)"),
        1, 2, 3, 4, 5));
    return grammars;
}

[[nodiscard]] inline QList<DiagnosticGrammar> javaDiagnosticGrammars()
{
    QList<DiagnosticGrammar> grammars;
    // javac prints no column: "Main.java:3: error: ';' expected".
    grammars.append(detail::colonGrammar(
        QStringLiteral(R"(^(.+?\.java):(\d+):\s*(error|warning|note):\s*(.+)$)"),
        1, 2, 0, 3, 4));
    // Maven and Gradle reformat javac's output as
    // "[ERROR] /abs/Main.java:[3,5] message".
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^\[(ERROR|WARNING|INFO)\]\s+(.+?\.java):\[(\d+),(\d+)\]\s*(.+)$)"),
        2, 3, 4, 1, 5));
    return grammars;
}

[[nodiscard]] inline QList<DiagnosticGrammar> typescriptDiagnosticGrammars()
{
    QList<DiagnosticGrammar> grammars;
    // tsc: "src/app.ts(3,5): error TS2322: Type 'string' is not assignable".
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^(.+?)\((\d+),(\d+)\):\s*(error|warning)\s+TS\d+:\s*(.+)$)"),
        1, 2, 3, 4, 5));
    // eslint's unix formatter, shared with the JavaScript plugin.
    grammars.append(detail::colonGrammar(
        QStringLiteral(
            R"(^(.+?):\s*line (\d+),\s*col (\d+),\s*(Error|Warning)\s*-\s*(.+)$)"),
        1, 2, 3, 4, 5));
    return grammars;
}

/// Grammar set of the shared small-language plugins (LanguageBasics).
[[nodiscard]] inline QList<DiagnosticGrammar>
basicsDiagnosticGrammars(const QString& languageId)
{
    if (languageId == QLatin1String("typescript")
        || languageId == QLatin1String("javascript")) {
        return typescriptDiagnosticGrammars();
    }
    return {};
}

}  // namespace LightCpp::Plugins::Support
