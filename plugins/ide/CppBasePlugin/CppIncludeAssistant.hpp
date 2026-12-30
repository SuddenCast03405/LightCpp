// CppIncludeAssistant — "you use std::vector but did not include <vector>".
//
// This is the part of a missing-include quick fix that can be answered
// without a compiler: a table of standard-library symbols and the header
// each one lives in, plus a scan for uses that the file's existing
// `#include` lines do not cover. It is deliberately limited to the standard
// library. Guessing a project header from a symbol name would produce
// suggestions that are wrong often enough to be worse than silence.
//
// The suggestion is only a *suggestion*: the host decides whether to apply
// it, and the insertion point is returned as a line so the host can show the
// fix in its own UI and keep undo grouping.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::CppBase::IncludeAssistant {

struct Suggestion {
    /// The header to add, e.g. "<vector>".
    QString header;
    /// The first symbol that requires it, e.g. "std::vector".
    QString symbol;
    /// 0-based line after which the include should be inserted.
    int insertAfterLine = 0;
};

/// The `#include` targets already present, in source order, normalized to
/// the text between the angle brackets or quotes.
[[nodiscard]] QStringList parsedIncludes(const QString& text);

/// Missing standard headers, one per header, in the order the symbols first
/// appear. Empty when nothing is missing or the file is not C/C++.
[[nodiscard]] QList<Suggestion> missingIncludes(const QString& text);

/// The 0-based line after which a new include belongs: the last existing
/// `#include`, or the last leading `#pragma once` / comment / blank line.
[[nodiscard]] int insertionLine(const QString& text);

/// `text` with `header` inserted at insertionLine(), preserving the file's
/// line ending style. Returns the input unchanged when the header is already
/// included.
[[nodiscard]] QString applyInclude(const QString& text, const QString& header);

}  // namespace LightCpp::Plugin::CppBase::IncludeAssistant
