// BasicTokenScan — which parts of one FreeBASIC line are comments, strings
// and preprocessor directives. The highlighter paints from this one pass so a
// keyword inside a comment cannot keep its bold weight, and a `'` inside a
// string does not turn the rest of the line into a comment.

#pragma once

#include <QList>
#include <QString>

namespace LightCpp::Plugin::Basic::TokenScan {

enum class Kind {
    Literal,        ///< "..." including the quotes.
    LineComment,    ///< `'` or a `rem` statement to the end of the line.
    BlockComment,   ///< `/' ... '/`, or the tail of one that runs past the line.
    Directive,      ///< A `#...` preprocessor line.
};

struct Span {
    int start = 0;
    int length = 0;
    Kind kind = Kind::Literal;

    [[nodiscard]] int end() const { return start + length; }
};

struct Line {
    QList<Span> spans;
    /// The line ended inside a `/' ... '/` comment.
    bool endsInsideBlockComment = false;
};

/// Scan one line. `startsInsideBlockComment` is the previous line's
/// `endsInsideBlockComment`.
[[nodiscard]] Line scan(const QString& text, bool startsInsideBlockComment);

/// True when [start, start+length) touches any span in `spans`.
[[nodiscard]] bool overlapsAny(const QList<Span>& spans, int start, int length);

}  // namespace LightCpp::Plugin::Basic::TokenScan
