// ToolFormatter — the DocumentFormatter implementation shared by every
// language plugin whose formatting is an external command.
//
// The plugin supplies data (which executables implement the language's
// formatter, and the argument vectors for stdin/stdout and in-place runs);
// this class answers the three questions the host asks: is the tool there,
// what command formats a buffer, what command formats a file. Keeping the
// command lines in a table is what lets eleven language plugins declare a
// formatter without eleven copies of the process plumbing.
//
// Why the arguments carry a placeholder: the manifest declares command
// vectors with "<file>" in them (see manifests/<id>/plugin.json). Using the
// same notation here means the table can be read against the manifest, and a
// command that must read stdin (gofmt, rustfmt, google-java-format "-") is
// simply a declaration with no placeholder.

#pragma once

#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "PluginSupport.hpp"

#include <QFileInfo>
#include <QString>
#include <QStringList>

#include <functional>

namespace LightCpp::Plugins::Support {

/// One executable that can format the language, with the arguments for each
/// invocation mode. A spec lists more than one tool when the ecosystem has
/// more than one formatter (Python: ruff, black).
struct FormatterTool {
    QString executable;
    /// Arguments for a stdin -> stdout run. Empty is valid: gofmt reads stdin
    /// and writes stdout with no arguments at all.
    QStringList bufferArguments;
    /// Arguments for an in-place run over one file.
    QStringList fileArguments;
    /// Whether this tool can format an in-memory buffer. `jq` and `eslint
    /// --fix` cannot (they only rewrite files), so a spec that lists them
    /// sets this to false and they never answer Format Document.
    bool buffer = true;
    /// Whether this tool can rewrite a file in place.
    bool file = true;
};

/// The formatter declarations of one language.
struct FormatterSpec {
    /// Stable id, also the value the plugin's own `tool.formatter` setting
    /// may name when the user pins a specific tool.
    QString id;
    QStringList filePatterns;
    /// In preference order; the first installed one wins.
    QList<FormatterTool> tools;
    /// Whether the language opts into format-on-save. The host still has the
    /// global switch; this only records that the plugin can honour it.
    bool formatOnSave = true;
};

class ToolFormatter final : public LightCpp::Plugin::DocumentFormatter {
public:
    /// `configuredProgram` returns the executable the user pinned on the
    /// language's settings page (empty = resolve from PATH). It is a callable
    /// rather than a string because the settings file is read when a command
    /// is built, not when the plugin is constructed.
    ToolFormatter(QString languageId, QList<FormatterSpec> specs,
                  std::function<QString()> configuredProgram = {})
        : languageId_(std::move(languageId)),
          specs_(std::move(specs)),
          configuredProgram_(std::move(configuredProgram))
    {
    }

    [[nodiscard]] QString languageId() const override { return languageId_; }

    [[nodiscard]] QStringList filePatterns() const override
    {
        QStringList patterns;
        for (const FormatterSpec& spec : specs_) {
            for (const QString& pattern : spec.filePatterns) {
                if (!patterns.contains(pattern)) {
                    patterns.append(pattern);
                }
            }
        }
        return patterns;
    }

    [[nodiscard]] bool isAvailable(
        const LightCpp::Plugin::FormatOptions& options) const override
    {
        const FormatterSpec* spec = specForFile(QString());
        if (spec == nullptr) {
            return false;
        }
        const FormatterTool* tool = selectTool(*spec, true, options);
        return tool != nullptr && isExecutable(resolveProgram(*tool, options));
    }

    [[nodiscard]] LightCpp::Plugin::FormatCommand commandForBuffer(
        const QString& filePath,
        const LightCpp::Plugin::FormatOptions& options) const override
    {
        const FormatterSpec* spec = specForFile(filePath);
        const FormatterTool* tool =
            spec != nullptr ? selectTool(*spec, true, options) : nullptr;
        LightCpp::Plugin::FormatCommand command;
        if (tool == nullptr) {
            return command;
        }
        command.program = resolveProgram(*tool, options);
        command.arguments =
            expand(tool->bufferArguments, filePath, *spec);
        return command;
    }

    [[nodiscard]] LightCpp::Plugin::FormatCommand commandForFile(
        const QString& filePath,
        const LightCpp::Plugin::FormatOptions& options) const override
    {
        const FormatterSpec* spec = specForFile(filePath);
        const FormatterTool* tool =
            spec != nullptr ? selectTool(*spec, false, options) : nullptr;
        LightCpp::Plugin::FormatCommand command;
        if (tool == nullptr) {
            return command;
        }
        command.program = resolveProgram(*tool, options);
        command.arguments = expand(tool->fileArguments, filePath, *spec);
        return command;
    }

    [[nodiscard]] bool supportsFormatOnSave() const override
    {
        for (const FormatterSpec& spec : specs_) {
            if (spec.formatOnSave) {
                return true;
            }
        }
        return false;
    }

private:
    [[nodiscard]] const FormatterSpec*
    specForFile(const QString& filePath) const
    {
        if (specs_.isEmpty()) {
            return nullptr;
        }
        if (filePath.isEmpty()) {
            return &specs_.first();
        }
        for (const FormatterSpec& spec : specs_) {
            for (const QString& pattern : spec.filePatterns) {
                if (matchesPattern(filePath, pattern)) {
                    return &spec;
                }
            }
        }
        return &specs_.first();
    }

    /// Picks the declaration that will run. An explicitly configured path
    /// wins over PATH order, because the user named that binary: choosing a
    /// different installed tool would silently ignore the setting.
    [[nodiscard]] const FormatterTool*
    selectTool(const FormatterSpec& spec, bool buffer,
               const LightCpp::Plugin::FormatOptions& options) const
    {
        QList<const FormatterTool*> candidates;
        for (const FormatterTool& tool : spec.tools) {
            if (buffer ? tool.buffer : tool.file) {
                candidates.append(&tool);
            }
        }
        if (candidates.isEmpty()) {
            return nullptr;
        }
        const QString pinned = pinnedProgram(options);
        if (!pinned.isEmpty()) {
            const QString name = QFileInfo(pinned).completeBaseName();
            for (const FormatterTool* tool : candidates) {
                if (tool->executable.compare(name, Qt::CaseInsensitive) == 0) {
                    return tool;
                }
            }
            return candidates.first();
        }
        for (const FormatterTool* tool : candidates) {
            if (isExecutable(resolveProgram(*tool, options))) {
                return tool;
            }
        }
        // Nothing installed: name the first candidate anyway so the host's
        // "could not start" message reports the tool the user needs.
        return candidates.first();
    }

    [[nodiscard]] QString pinnedProgram(
        const LightCpp::Plugin::FormatOptions& options) const
    {
        if (!options.toolPath.trimmed().isEmpty()) {
            return options.toolPath.trimmed();
        }
        if (configuredProgram_) {
            return configuredProgram_().trimmed();
        }
        return {};
    }

    [[nodiscard]] QString resolveProgram(
        const FormatterTool& tool,
        const LightCpp::Plugin::FormatOptions& options) const
    {
        const QString pinned = pinnedProgram(options);
        if (!pinned.isEmpty()) {
            return pinned;
        }
        return findTool({tool.executable});
    }

    [[nodiscard]] static bool isExecutable(const QString& program)
    {
        if (program.isEmpty()) {
            return false;
        }
        const QFileInfo info(program);
        return info.exists() && info.isExecutable();
    }

    /// Replaces the "<file>" placeholder. A buffer without a path (a new,
    /// unsaved tab) gets a synthetic name with the language's extension:
    /// prettier and rustfmt infer the parser/edition from it, and passing an
    /// empty string would make them fail instead of formatting the buffer.
    [[nodiscard]] static QStringList expand(const QStringList& arguments,
                                            const QString& filePath,
                                            const FormatterSpec& spec)
    {
        QString name = filePath;
        if (name.isEmpty()) {
            name = syntheticName(spec);
        }
        QStringList out;
        out.reserve(arguments.size());
        for (const QString& argument : arguments) {
            out.append(QString(argument).replace(QStringLiteral("<file>"),
                                                 name));
        }
        return out;
    }

    [[nodiscard]] static QString syntheticName(const FormatterSpec& spec)
    {
        QString extension;
        for (const QString& pattern : spec.filePatterns) {
            if (pattern.startsWith(QStringLiteral("*."))
                && !pattern.contains(QLatin1Char('/'))) {
                extension = pattern.mid(2);
                break;
            }
        }
        return extension.isEmpty() ? QStringLiteral("untitled")
                                   : QStringLiteral("untitled.") + extension;
    }

    [[nodiscard]] static bool matchesPattern(const QString& filePath,
                                             const QString& pattern)
    {
        // The host's own matcher is not reachable from a plugin, and every
        // pattern a language plugin declares is "*.ext", so a case-insensitive
        // suffix comparison is the whole rule. Paths with a dotfile name
        // (.editorconfig) are matched exactly as declared.
        if (pattern.startsWith(QLatin1String("*."))) {
            const QString suffix = pattern.mid(1);  // ".ext"
            return filePath.endsWith(suffix, Qt::CaseInsensitive);
        }
        return QFileInfo(filePath).fileName().compare(pattern,
                                                      Qt::CaseInsensitive)
               == 0;
    }

    QString languageId_;
    QList<FormatterSpec> specs_;
    std::function<QString()> configuredProgram_;
};

}  // namespace LightCpp::Plugins::Support
