// LanguageFormatting — the formatter table for every language plugin whose
// formatting is an external command.
//
// Why the table is here and not in each plugin: the command lines are data,
// and the manifests under manifests/<id>/plugin.json already declare them
// (formatters[].bufferCommand / fileCommand). Putting the same data in one
// header means a plugin implementation is a two-line delegation, the tests
// can assert the exact command line without loading a shared library, and a
// new language cannot ship a spec that disagrees with the tool it runs.
//
// Where the manifest and this table differ, this table is right and the
// manifest is descriptive: the manifest omits the driver word for `zig fmt`,
// for example. Every command below was chosen so the tool reads stdin and
// writes stdout for a buffer run, which is what the IDE's CodeFormatter
// requires.

#pragma once

#include "ToolFormatter.hpp"

#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Support {

namespace detail {

[[nodiscard]] inline FormatterTool prettierTool()
{
    // prettier picks the parser from the file name, which is why the buffer
    // run passes --stdin-filepath instead of a parser name.
    FormatterTool tool;
    tool.executable = QStringLiteral("prettier");
    tool.bufferArguments = {QStringLiteral("--stdin-filepath"),
                            QStringLiteral("<file>")};
    tool.fileArguments = {QStringLiteral("--write"), QStringLiteral("<file>")};
    return tool;
}

[[nodiscard]] inline FormatterSpec prettierSpec(const QString& id,
                                                const QStringList& patterns)
{
    FormatterSpec spec;
    spec.id = id;
    spec.filePatterns = patterns;
    spec.tools = {prettierTool()};
    return spec;
}

}  // namespace detail

/// Formatter declarations of the shared small-language plugins
/// (LanguageBasics). The patterns below mirror each plugin's descriptor
/// `extensions`, because the host routes a file to a plugin by
/// SimpleLanguage::filePatterns(), not by the patterns in this table: an
/// extension the descriptor does not claim never reaches the formatter.
///
/// INI returns nothing: the manifest declares a formatter without any
/// command, because no external tool formats the INI family. SCSS and Less
/// route to their own plugins (which declare no settings page), so prettier
/// is offered for plain .css only.
[[nodiscard]] inline QList<FormatterSpec>
basicsFormatterSpecs(const QString& languageId)
{
    if (languageId == QLatin1String("json")) {
        return {detail::prettierSpec(
            QStringLiteral("prettier-json"),
            {QStringLiteral("*.json"), QStringLiteral("*.jsonc")})};
    }
    if (languageId == QLatin1String("yaml")) {
        return {detail::prettierSpec(
            QStringLiteral("prettier-yaml"),
            {QStringLiteral("*.yaml"), QStringLiteral("*.yml")})};
    }
    if (languageId == QLatin1String("css")) {
        return {detail::prettierSpec(QStringLiteral("prettier-css"),
                                     {QStringLiteral("*.css")})};
    }
    if (languageId == QLatin1String("html")) {
        return {detail::prettierSpec(
            QStringLiteral("prettier-html"),
            {QStringLiteral("*.html"), QStringLiteral("*.htm")})};
    }
    if (languageId == QLatin1String("javascript")) {
        return {detail::prettierSpec(
            QStringLiteral("prettier-js"),
            {QStringLiteral("*.js"), QStringLiteral("*.mjs"),
             QStringLiteral("*.cjs"), QStringLiteral("*.jsx")})};
    }
    if (languageId == QLatin1String("typescript")) {
        // eslint --fix is declared by the manifest but deliberately not
        // listed here: it cannot read a buffer from stdin or write the result
        // to stdout, so it cannot answer Format Document. Its diagnostics do
        // come through the TypeScript grammar below.
        return {detail::prettierSpec(
            QStringLiteral("prettier-ts"),
            {QStringLiteral("*.ts"), QStringLiteral("*.tsx"),
             QStringLiteral("*.mts"), QStringLiteral("*.cts")})};
    }
    if (languageId == QLatin1String("java")) {
        FormatterTool tool;
        tool.executable = QStringLiteral("google-java-format");
        // "-" reads stdin and writes stdout; -i rewrites the file.
        tool.bufferArguments = {QStringLiteral("-")};
        tool.fileArguments = {QStringLiteral("-i"), QStringLiteral("<file>")};
        FormatterSpec spec;
        spec.id = QStringLiteral("google-java-format");
        spec.filePatterns = {QStringLiteral("*.java")};
        spec.tools = {tool};
        return {spec};
    }
    return {};
}

/// gofmt: stdin -> stdout with no arguments, `-w` in place.
[[nodiscard]] inline QList<FormatterSpec> goFormatterSpecs()
{
    FormatterTool tool;
    tool.executable = QStringLiteral("gofmt");
    tool.bufferArguments = {};
    tool.fileArguments = {QStringLiteral("-w"), QStringLiteral("<file>")};
    FormatterSpec spec;
    spec.id = QStringLiteral("gofmt");
    spec.filePatterns = {QStringLiteral("*.go")};
    spec.tools = {tool};
    return {spec};
}

/// rustfmt: --emit stdout keeps the source file untouched for a buffer run,
/// while the file run rewrites in place.
[[nodiscard]] inline QList<FormatterSpec> rustFormatterSpecs()
{
    FormatterTool tool;
    tool.executable = QStringLiteral("rustfmt");
    tool.bufferArguments = {QStringLiteral("--emit"),
                            QStringLiteral("stdout"),
                            QStringLiteral("--edition"),
                            QStringLiteral("2021")};
    tool.fileArguments = {QStringLiteral("--edition"), QStringLiteral("2021"),
                          QStringLiteral("<file>")};
    FormatterSpec spec;
    spec.id = QStringLiteral("rustfmt");
    spec.filePatterns = {QStringLiteral("*.rs")};
    spec.tools = {tool};
    return {spec};
}

/// Python has two formatters with different command lines. Listing both lets
/// the `tool.formatter` setting pick one: the declaration whose executable
/// matches the pinned path is the one whose arguments are used.
[[nodiscard]] inline QList<FormatterSpec> pythonFormatterSpecs()
{
    FormatterTool ruff;
    ruff.executable = QStringLiteral("ruff");
    ruff.bufferArguments = {QStringLiteral("format"), QStringLiteral("-")};
    ruff.fileArguments = {QStringLiteral("format"), QStringLiteral("<file>")};

    FormatterTool black;
    black.executable = QStringLiteral("black");
    black.bufferArguments = {QStringLiteral("-")};
    black.fileArguments = {QStringLiteral("<file>")};

    FormatterSpec spec;
    spec.id = QStringLiteral("ruff");
    spec.filePatterns = {QStringLiteral("*.py"), QStringLiteral("*.pyi")};
    spec.tools = {ruff, black};
    return {spec};
}

/// zig fmt: --stdin for a buffer run, the file name in place.
[[nodiscard]] inline QList<FormatterSpec> zigFormatterSpecs()
{
    FormatterTool tool;
    tool.executable = QStringLiteral("zig");
    tool.bufferArguments = {QStringLiteral("fmt"), QStringLiteral("--stdin")};
    tool.fileArguments = {QStringLiteral("fmt"), QStringLiteral("<file>")};
    FormatterSpec spec;
    spec.id = QStringLiteral("zig-fmt");
    spec.filePatterns = {QStringLiteral("*.zig"), QStringLiteral("*.zon")};
    spec.tools = {tool};
    return {spec};
}

}  // namespace LightCpp::Plugins::Support
