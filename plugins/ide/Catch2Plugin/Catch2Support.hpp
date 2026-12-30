// Catch2Support — SECTION tree and tag expressions from the source.
//
// Catch2's `--list-tests` prints a case once, even when the body contains
// several `SECTION` blocks: the sections only multiply at run time. An IDE
// that wants to show the tree — and run one branch — reads the SECTION
// declarations from the source. The same file supplies the tags that
// `--list-tests` prints at the end of each name.
//
// Nesting is tracked by brace depth; a SECTION inside another SECTION is a
// child, and its run name is the framework's own path (`parent/child` is not
// a Catch2 filter, so the path is used for display only).

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Catch2 {

struct Section {
    QString name;
    int depth = 0;  ///< 0 for a top-level SECTION
    int line = 0;   ///< 1-based
};

/// SECTION declarations in `sourceText`, in source order.
[[nodiscard]] QList<Section> sections(const QString& sourceText);

/// `[fast][math]` for {"fast", "math"}; empty labels gives an empty string.
[[nodiscard]] QString tagExpression(const QStringList& labels);

/// The Catch2 spelling of "run only this case": the name, quoted when it
/// contains spaces, plus any tag expression.
[[nodiscard]] QString runFilter(const QString& name, const QStringList& labels);

}  // namespace LightCpp::Plugins::Catch2
