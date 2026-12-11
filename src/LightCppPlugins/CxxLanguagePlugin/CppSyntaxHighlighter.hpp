// C++ syntax highlighting — moved out of the IDE core.
//
// The C/C++ token scan and the highlighter used to live in LightCppApp, which
// meant the core shipped C++ colouring even when no C/C++ plugin was enabled.
// They now live here: LightCppCxxLanguage is a normal plugin that links Qt
// Widgets, declares the "lang-cpp" / "lang-c" languages and hands the IDE an
// instance through LanguageSupport::createHighlighter().

#pragma once

#include "LightCpp/Plugin/LanguageHighlighter.hpp"

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QHash>
#include <QList>
#include <QRegularExpression>

namespace LightCpp::Plugins::Cxx {

/// Minimal C/C++ syntax highlighter: keywords, types, strings, comments,
/// preprocessor, numbers.
///
/// What counts as a literal or a comment is decided by CppTokenScan (one
/// left-to-right pass over the block), not by rules here: a rule paints, it
/// cannot know that the `/*` it matched sits inside a string.
class CppSyntaxHighlighter : public QSyntaxHighlighter,
                             public LightCpp::Plugin::LanguageHighlighter {
    Q_OBJECT
public:
    explicit CppSyntaxHighlighter(QTextDocument* parent = nullptr);
    ~CppSyntaxHighlighter() override;

    [[nodiscard]] QString highlighterName() const override
    {
        return QStringLiteral("C/C++");
    }

protected:
    void highlightBlock(const QString& text) override;

private:
    /// A set of whole words (the keywords, the built-in types) matched by ONE
    /// alternation regex, with the format per word looked up in a hash.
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
    /// literal spans so they stay visible inside comments.
    QRegularExpression todoRule_;
    QTextCharFormat todoFormat_;

    QTextCharFormat keywordFormat_;
    QTextCharFormat typeFormat_;
    QTextCharFormat stringFormat_;
    QTextCharFormat commentFormat_;
    QTextCharFormat preprocFormat_;
    QTextCharFormat numberFormat_;
    QTextCharFormat funcFormat_;
};

}  // namespace LightCpp::Plugins::Cxx
