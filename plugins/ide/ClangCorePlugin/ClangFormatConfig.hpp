// ClangFormatConfig — reading and editing a .clang-format file.
//
// The IDE already discovers .clang-format and passes `-style=file`; what it
// could not do is show or change the file. This is the model behind that
// entry point: a flat key/value view of the YAML subset clang-format uses
// (`Key: value`, comments, `---`), plus the common options and their allowed
// values so a settings page can render real controls instead of a text box.
//
// It is intentionally not a general YAML parser. clang-format's own file
// format is flat except for `Language:` blocks, and those are preserved as
// opaque lines rather than misinterpreted. A file this model cannot parse is
// reported as such and the caller leaves it untouched — silently rewriting
// a user's formatting config would be worse than not editing it.

#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::ClangCore {

struct FormatOption {
    QString key;
    QString label;
    /// Suggested values; empty means free-form (numbers, patterns).
    QStringList values;
    QString description;
};

/// The options a settings page offers first. Values are the spellings
/// clang-format accepts, not human labels.
[[nodiscard]] QList<FormatOption> commonFormatOptions();

struct ClangFormatConfig {
    /// Keys in the order they appeared, with their raw values.
    QList<QPair<QString, QString>> entries;
    /// Lines that are comments, blank, `---` or part of a `Language:` block.
    /// Kept verbatim so a round-trip does not delete a user's comments.
    QStringList preamble;
    bool valid = true;
    QString error;

    [[nodiscard]] QString value(const QString& key) const;
    void setValue(const QString& key, const QString& value);
    [[nodiscard]] bool contains(const QString& key) const;
};

/// Parse `text`. `valid` is false when a non-comment line is not `Key: value`.
[[nodiscard]] ClangFormatConfig parseClangFormat(const QString& text);

/// Serialize back to the file format. The output always ends with a newline.
[[nodiscard]] QString serializeClangFormat(const ClangFormatConfig& config);

/// The nearest `.clang-format` / `_clang-format` at or above `startPath`.
[[nodiscard]] QString findClangFormatFile(const QString& startPath);

}  // namespace LightCpp::Plugin::ClangCore
