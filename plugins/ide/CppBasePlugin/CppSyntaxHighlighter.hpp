#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QHash>
#include <QList>
#include <QRegularExpression>

#include "CppSemanticClassifier.hpp"

/// Minimal C/C++ syntax highlighter using QSyntaxHighlighter.
/// Handles keywords, types, strings, comments, preprocessor, numbers.
///
/// What counts as a literal or a comment is decided by
/// `LightCpp::Plugin::CppBase::TokenScan` (one left-to-right pass over the block), not
/// by rules here: a rule paints, it cannot know that the `/*` it matched sits
/// inside a string. See that header for the three passes this replaced.
namespace LightCpp::Plugin::CppBase {

class CppSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit CppSyntaxHighlighter(QTextDocument* parent = nullptr);
    ~CppSyntaxHighlighter() override;

protected:
    void highlightBlock(const QString& text) override;

private:
    /// A set of whole words (the keywords, the built-in types) matched by ONE
    /// alternation regex, with the format per word looked up in a hash. Two
    /// of these replace the ~110 single-word regexes this highlighter used to
    /// run over every block, which is what made big pastes stutter.
    struct WordClass {
        QRegularExpression pattern;
        QHash<QString, QTextCharFormat> formats;
    };

    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QList<Rule> rules_;
    QList<WordClass> wordClasses_;

    /// TODO / FIXME / XXX / HACK markers, applied AFTER the comment and
    /// literal spans so they stay visible inside comments (the spans would
    /// otherwise paint right over them).
    QRegularExpression todoRule_;
    QTextCharFormat todoFormat_;

    QTextCharFormat keywordFormat_;
    QTextCharFormat typeFormat_;
    QTextCharFormat stringFormat_;
    QTextCharFormat commentFormat_;
    QTextCharFormat preprocFormat_;
    QTextCharFormat numberFormat_;
    QTextCharFormat funcFormat_;

    // Semantic colours. Deliberately distinct from the syntax colours above:
    // a macro must not look like a keyword, and a member must not look like
    // a local. See CppSemanticClassifier.hpp for what each one claims.
    QTextCharFormat macroFormat_;
    QTextCharFormat namespaceFormat_;
    QTextCharFormat semanticTypeFormat_;
    QTextCharFormat memberFormat_;
    QTextCharFormat localFormat_;
    QTextCharFormat enumeratorFormat_;

    /// Carried between blocks: brace depth and the enclosing enum.
    Semantic::Context semanticContext_;
};

}  // namespace LightCpp::Plugin::CppBase

