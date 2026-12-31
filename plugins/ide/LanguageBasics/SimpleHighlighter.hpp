// SimpleHighlighter — 规则驱动的通用高亮器。
//
// YAML / JSON / CSS / JavaScript / HTML / TypeScript / Java 这类语言不需要
// 词法扫描，只是"关键字 + 数字 + 字符串 + 注释"。七个插件共用这一个实现：
// 各自只提供词表、注释/字符串界定符和数字正则。
//
// 与 CppSyntaxHighlighter 的区别是它不做 token 扫描：高亮按固定顺序叠加，
// 后画的覆盖先画的，所以字符串和注释里的关键字会被盖掉；代价是一个写在
// 字符串里的 /* 会真的开启注释。对这种语言足够，也简单得多。

#pragma once

#include "LightCpp/Plugin/LanguageHighlighter.hpp"

#include <QList>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

class QTextDocument;

namespace LightCpp::Plugins::Basics {

/// 一门语言的着色规则。空字段表示"没有这种构造"：lineComment 为空就不
/// 找行注释，blockCommentStart 为空就不找块注释。
struct HighlightRules {
    QSet<QString> keywords;
    QSet<QString> types;
    QString lineComment;
    /// 额外的行注释前缀：一门语言可能有多种写法（汇编的 ; / // / @）。
    QStringList lineComments;
    /// 只在行首（允许前导空白）才算注释的前缀，例如 Arm GNU as 的 #，
    /// 同一字符出现在立即数位置时不能被当成注释。
    QStringList lineStartComments;
    QString blockCommentStart;
    QString blockCommentEnd;
    QStringList stringDelimiters;
    QString numberPattern;
    bool caseInsensitiveKeywords = false;
    QString name;
};

class SimpleHighlighter : public QSyntaxHighlighter,
                          public LightCpp::Plugin::LanguageHighlighter {
    Q_OBJECT
public:
    SimpleHighlighter(QTextDocument* document, HighlightRules rules);
    ~SimpleHighlighter() override = default;

    [[nodiscard]] QString highlighterName() const override;

protected:
    void highlightBlock(const QString& text) override;

private:
    void paintWords(const QString& text, const QRegularExpression& pattern,
                    const QTextCharFormat& format);
    void paintNumbers(const QString& text);
    void paintStrings(const QString& text);
    void paintBlockComment(const QString& text);
    void paintLineComment(const QString& text);

    HighlightRules rules_;
    QRegularExpression keywordPattern_;
    QRegularExpression typePattern_;
    QRegularExpression numberPattern_;
    QStringList lineCommentMarkers_;
    QList<QRegularExpression> lineStartCommentPatterns_;

    QTextCharFormat keywordFormat_;
    QTextCharFormat typeFormat_;
    QTextCharFormat numberFormat_;
    QTextCharFormat stringFormat_;
    QTextCharFormat commentFormat_;
};

}  // namespace LightCpp::Plugins::Basics
