// PascalTokenScan — which parts of one Pascal line are comments, literals and
// compiler directives.
//
// Object Pascal accepts two block-comment spellings (`{ ... }` and
// `(* ... *)`) and uses a doubled apostrophe inside string literals. A single
// pass keeps the highlighter from painting a keyword inside a comment or a
// `//` inside a string.

#pragma once

#include <QList>
#include <QString>

namespace LightCpp::Plugin::Pascal::TokenScan {

enum class Kind {
    Literal,      ///< '...' including the quotes.
    LineComment,  ///< `//` to the end of the line.
    BlockComment, ///< `{ ... }` / `(* ... *)`, or the tail of one.
    Directive,    ///< `{$...}` / `(*$...*)` compiler directive.
};

struct Span {
    int start = 0;
    int length = 0;
    Kind kind = Kind::Literal;

    [[nodiscard]] int end() const { return start + length; }
};

struct Line {
    QList<Span> spans;
    /// 0 = not in a block comment, 1 = inside `{ ... }`, 2 = inside `(* ... *)`.
    int endState = 0;
};

/// Scan one line. `startState` is the previous line's `endState`.
[[nodiscard]] Line scan(const QString& text, int startState);

[[nodiscard]] bool overlapsAny(const QList<Span>& spans, int start, int length);

}  // namespace LightCpp::Plugin::Pascal::TokenScan
