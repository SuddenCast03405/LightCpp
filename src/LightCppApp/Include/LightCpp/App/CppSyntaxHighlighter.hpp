#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QColor>
#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QStringList>

/// Minimal C/C++ syntax highlighter using QSyntaxHighlighter.
/// Handles keywords, types, strings, comments, preprocessor, numbers.
///
/// What counts as a literal or a comment is decided by
/// `LightCpp::App::CppTokenScan` (one left-to-right pass over the block), not
/// by rules here: a rule paints, it cannot know that the `/*` it matched sits
/// inside a string. See that header for the three passes this replaced.
class CppSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit CppSyntaxHighlighter(QTextDocument* parent = nullptr);
    ~CppSyntaxHighlighter() override;

    /// The colour roles a plugin may address, in a stable order. These are
    /// the keys of colors() / applyColors(); a role the IDE does not know is
    /// ignored rather than fatal, so a script written against a newer build
    /// keeps working on an older one.
    [[nodiscard]] static QStringList colorRoles();
    /// The built-in table, i.e. what the IDE looks like with no plugin
    /// installed. Callers snapshot this to undo a plugin's theme.
    [[nodiscard]] static QHash<QString, QColor> defaultColors();
    /// Every role with the colour currently in effect.
    [[nodiscard]] QHash<QString, QColor> colors() const { return colors_; }
    /// Recolour the named roles and re-highlight the whole document. The
    /// formats are rebuilt from scratch rather than patched in place: each
    /// rule and every keyword carries its own copy of the format, so a
    /// half-updated table would leave some words painted in the old colour.
    void applyColors(const QHash<QString, QColor>& colors);

protected:
    void highlightBlock(const QString& text) override;

private:
    /// (Re)builds every format and rule from colors_. Called by the
    /// constructor and again by applyColors().
    void buildAll();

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

    /// The colour of every role, as currently applied.
    QHash<QString, QColor> colors_;
};
