// CppSemanticClassifier — a conservative, single-pass semantic classifier.
//
// The highlighter can tell a keyword from an identifier because the keyword
// table is fixed. It cannot tell a type from a macro from a member, because
// that depends on the declaration the identifier belongs to. A full answer
// needs clang; this file gives the *local* answer that is derivable from one
// line plus a tiny amount of carried state, and deliberately says nothing
// when the line does not prove anything.
//
// The rule is: only classify what the local context makes unambiguous.
//   * `MY_MACRO` after `#define`, or an ALL_CAPS identifier on a
//     preprocessor line, is a macro.
//   * `namespace foo` declares a namespace; `std::` and the other names in
//     the known table are namespaces at use sites.
//   * `struct Foo` / `class Foo` / `enum Foo` declare a type.
//   * `x.member` and `p->member` are member accesses; `m_`/`s_` prefixes are
//     member naming conventions.
//   * `auto x = ...` declares a local.
//   * identifiers inside an `enum { ... }` body are enumerators.
//
// Everything else is left unclassified, which is the only honest choice: a
// wrong colour is worse than the default colour, because it teaches the
// reader something false about the code.
//
// The state carried between lines is deliberately minimal (brace depth and
// whether we are inside an enum). It is enough for multi-line enums and for
// not leaking a `namespace` colour past the line that declares it, and small
// enough that the highlighter can run it for every block without bookkeeping
// the whole document.

#pragma once

#include <QList>
#include <QString>

namespace LightCpp::Plugin::CppBase::Semantic {

enum class Kind {
    Macro,
    Type,
    Namespace,
    Member,
    Local,
    Enumerator,
};

struct Span {
    int start = 0;
    int length = 0;
    Kind kind = Kind::Macro;

    [[nodiscard]] int end() const { return start + length; }
};

/// State the classifier needs from the previous line. It is intentionally
/// tiny; a caller that does not care may pass a default-constructed value.
struct Context {
    int braceDepth = 0;
    /// Depth at which the enclosing `enum` body was opened; -1 when outside.
    int enumDepth = -1;
    /// The previous line ended inside a `/* ... */` comment.
    bool startsInBlockComment = false;

    [[nodiscard]] bool inEnum() const { return enumDepth >= 0; }
};

/// Classify one line. `startsInBlockComment` is the previous line's
/// `endsInsideBlockComment` from TokenScan; `next` receives the state for the
/// following line. When `next` is null the caller does not need it.
[[nodiscard]] QList<Span> classifyLine(const QString& text,
                                       const Context& context,
                                       Context* next = nullptr);

/// True when `word` is a C++ keyword or a built-in type. The classifier uses
/// this to stay out of the highlighter's keyword colour: repainting `class`
/// as a "type" because it precedes a name would be a regression.
[[nodiscard]] bool isKeywordOrBuiltin(const QString& word);

/// The names that are treated as namespaces at use sites (`std::vector`).
/// Exposed so a test can pin the table instead of inferring it from output.
[[nodiscard]] bool isKnownNamespace(const QString& word);

/// The standard-library spellings that are types even though they are
/// lower-case (`std::vector`). Used only after `::`, where the left side has
/// already been identified as a namespace.
[[nodiscard]] bool isKnownTypeName(const QString& word);

}  // namespace LightCpp::Plugin::CppBase::Semantic
