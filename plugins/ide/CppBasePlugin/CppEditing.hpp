// CppEditing — folding, indentation and snippets for C/C++ buffers.
//
// The editor owns the text and the undo stack; this module owns the small
// language rules it would otherwise have to hard-code:
//
//   * fold regions: brace blocks, `#pragma region` ... `#pragma endregion`,
//     `#if` ... `#endif`, and multi-line comments;
//   * auto-indent: after `{`, before `}`, and after a case label;
//   * a tiny snippet table for the constructs users type most.
//
// Folding is line-based on purpose: a brace inside a string or comment must
// not open a region, so the scanner runs first and only sees real tokens.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::CppBase::Editing {

struct FoldRegion {
    int startLine = 0;  ///< 0-based, inclusive
    int endLine = 0;    ///< 0-based, inclusive
    QString kind;       ///< "brace" / "region" / "preprocessor" / "comment"
    QString label;      ///< text after #pragma region, when present
};

[[nodiscard]] QList<FoldRegion> foldRegions(const QString& text);

/// The indentation (spaces) a new line should start with when the caret is
/// at the end of `previousLine`. `indentWidth` is the unit for one level.
[[nodiscard]] QString indentForNewLine(const QString& previousLine,
                                       int indentWidth = 4);

/// True when the line starts with `}` and should lose one level.
[[nodiscard]] bool closesBlock(const QString& line);

struct Snippet {
    QString prefix;
    QString description;
    QString body;  ///< with ${cursor} marking the caret
};

[[nodiscard]] QList<Snippet> snippets();
[[nodiscard]] QString expandSnippet(const QString& prefix);

}  // namespace LightCpp::Plugin::CppBase::Editing
