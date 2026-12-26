#include "BasicSyntaxHighlighter.hpp"

#include <algorithm>

#include <QRegularExpression>
#include <QTextDocument>

#include "BasicTokenScan.hpp"

namespace LightCpp::Plugin::Basic {
namespace {

constexpr int kBlockCommentState = 1;

QString alternationOf(QStringList words)
{
    std::sort(words.begin(), words.end(),
              [](const QString& a, const QString& b) {
                  if (a.size() != b.size()) {
                      return a.size() > b.size();
                  }
                  return a < b;
              });
    QStringList escaped;
    escaped.reserve(words.size());
    for (const QString& word : words) {
        escaped.append(QRegularExpression::escape(word));
    }
    return QStringLiteral("(?<!\\w)(?:%1)(?!\\w)")
        .arg(escaped.join(QLatin1Char('|')));
}

QStringList basicKeywords()
{
    return {
        QStringLiteral("and"),           QStringLiteral("andalso"),
        QStringLiteral("as"),            QStringLiteral("asm"),
        QStringLiteral("base"),          QStringLiteral("byref"),
        QStringLiteral("byval"),         QStringLiteral("call"),
        QStringLiteral("case"),          QStringLiteral("cast"),
        QStringLiteral("class"),         QStringLiteral("close"),
        QStringLiteral("common"),        QStringLiteral("const"),
        QStringLiteral("continue"),      QStringLiteral("data"),
        QStringLiteral("declare"),       QStringLiteral("defbyte"),
        QStringLiteral("defdbl"),        QStringLiteral("defint"),
        QStringLiteral("deflng"),        QStringLiteral("defsng"),
        QStringLiteral("defstr"),        QStringLiteral("delete"),
        QStringLiteral("dim"),           QStringLiteral("do"),
        QStringLiteral("else"),          QStringLiteral("elseif"),
        QStringLiteral("end"),           QStringLiteral("endif"),
        QStringLiteral("enum"),          QStringLiteral("eqv"),
        QStringLiteral("erase"),         QStringLiteral("error"),
        QStringLiteral("exit"),          QStringLiteral("export"),
        QStringLiteral("extends"),       QStringLiteral("extern"),
        QStringLiteral("false"),         QStringLiteral("field"),
        QStringLiteral("for"),           QStringLiteral("function"),
        QStringLiteral("get"),           QStringLiteral("gosub"),
        QStringLiteral("goto"),          QStringLiteral("if"),
        QStringLiteral("implements"),    QStringLiteral("import"),
        QStringLiteral("in"),            QStringLiteral("input"),
        QStringLiteral("interface"),     QStringLiteral("is"),
        QStringLiteral("let"),           QStringLiteral("lib"),
        QStringLiteral("line"),          QStringLiteral("loop"),
        QStringLiteral("mod"),           QStringLiteral("namespace"),
        QStringLiteral("new"),           QStringLiteral("next"),
        QStringLiteral("not"),           QStringLiteral("on"),
        QStringLiteral("open"),          QStringLiteral("operator"),
        QStringLiteral("option"),        QStringLiteral("or"),
        QStringLiteral("orelse"),        QStringLiteral("out"),
        QStringLiteral("overload"),      QStringLiteral("print"),
        QStringLiteral("private"),       QStringLiteral("property"),
        QStringLiteral("protected"),     QStringLiteral("public"),
        QStringLiteral("put"),           QStringLiteral("read"),
        QStringLiteral("redim"),         QStringLiteral("rem"),
        QStringLiteral("restore"),       QStringLiteral("resume"),
        QStringLiteral("return"),        QStringLiteral("scope"),
        QStringLiteral("screen"),        QStringLiteral("select"),
        QStringLiteral("shared"),        QStringLiteral("static"),
        QStringLiteral("step"),          QStringLiteral("stop"),
        QStringLiteral("sub"),           QStringLiteral("swap"),
        QStringLiteral("then"),          QStringLiteral("to"),
        QStringLiteral("true"),          QStringLiteral("type"),
        QStringLiteral("union"),         QStringLiteral("until"),
        QStringLiteral("using"),         QStringLiteral("var"),
        QStringLiteral("wend"),          QStringLiteral("while"),
        QStringLiteral("with"),          QStringLiteral("xor"),
        QStringLiteral("declare"),       QStringLiteral("constructor"),
        QStringLiteral("destructor"),    QStringLiteral("virtual"),
        QStringLiteral("abstract"),      QStringLiteral("override"),
        QStringLiteral("final"),         QStringLiteral("extern"),
        QStringLiteral("cdecl"),         QStringLiteral("stdcall"),
        QStringLiteral("pascal"),        QStringLiteral("fastcall"),
        QStringLiteral("thiscall"),      QStringLiteral("alias"),
        QStringLiteral("sizeof"),        QStringLiteral("typeof"),
        QStringLiteral("preserve"),      QStringLiteral("once"),
        QStringLiteral("null"),
    };
}

QStringList basicTypes()
{
    return {
        QStringLiteral("boolean"), QStringLiteral("byte"),
        QStringLiteral("ubyte"),   QStringLiteral("short"),
        QStringLiteral("ushort"),
        QStringLiteral("integer"), QStringLiteral("uinteger"),
        QStringLiteral("long"),    QStringLiteral("ulong"),
        QStringLiteral("longint"), QStringLiteral("ulongint"),
        QStringLiteral("int8"),    QStringLiteral("uint8"),
        QStringLiteral("int16"),   QStringLiteral("uint16"),
        QStringLiteral("int32"),   QStringLiteral("uint32"),
        QStringLiteral("int64"),   QStringLiteral("uint64"),
        QStringLiteral("single"),  QStringLiteral("double"),
        QStringLiteral("string"),  QStringLiteral("zstring"),
        QStringLiteral("wstring"), QStringLiteral("any"),
        QStringLiteral("ptr"),     QStringLiteral("pointer"),
        QStringLiteral("void"),    QStringLiteral("object"),
    };
}

}  // namespace

BasicSyntaxHighlighter::BasicSyntaxHighlighter(QTextDocument* document)
    : QSyntaxHighlighter(document)
{
    keywordFormat_.setForeground(QColor(0xCF, 0x6A, 0x6A));
    keywordFormat_.setFontWeight(QFont::Bold);

    typeFormat_.setForeground(QColor(0x56, 0x9C, 0xD6));
    typeFormat_.setFontWeight(QFont::Bold);

    literalFormat_.setForeground(QColor(0x6A, 0x8B, 0x5B));
    commentFormat_.setForeground(QColor(0x80, 0x80, 0x80));
    commentFormat_.setFontItalic(true);
    directiveFormat_.setForeground(QColor(0xC6, 0x86, 0x00));
    directiveFormat_.setFontWeight(QFont::Bold);
    numberFormat_.setForeground(QColor(0x8F, 0x5C, 0xD6));
    functionFormat_.setForeground(QColor(0xDC, 0xD8, 0x4A));

    const auto addWordClass = [this](const QStringList& words,
                                     const QTextCharFormat& format) {
        WordClass cls;
        cls.pattern = QRegularExpression(
            alternationOf(words), QRegularExpression::CaseInsensitiveOption);
        for (const QString& word : words) {
            cls.formats.insert(word.toLower(), format);
        }
        wordClasses_.append(cls);
    };
    addWordClass(basicKeywords(), keywordFormat_);
    addWordClass(basicTypes(), typeFormat_);

    numberPattern_ = QRegularExpression(
        QStringLiteral(
            R"((?<![A-Za-z0-9_])(?:&[Hh][0-9A-Fa-f]+|&[Oo][0-7]+|&[Bb][01]+|[0-9]+(?:\.[0-9]*)?(?:[eEdD][+-]?[0-9]+)?[%&!#@$]?)(?![A-Za-z0-9_]))"));
}

BasicSyntaxHighlighter::~BasicSyntaxHighlighter() = default;

void BasicSyntaxHighlighter::highlightBlock(const QString& text)
{
    const TokenScan::Line tokens =
        TokenScan::scan(text, previousBlockState() == kBlockCommentState);
    setCurrentBlockState(tokens.endsInsideBlockComment ? kBlockCommentState : 0);

    const auto insideToken = [&tokens](const QRegularExpressionMatch& match) {
        return TokenScan::overlapsAny(tokens.spans, match.capturedStart(),
                                      match.capturedLength());
    };

    for (const WordClass& cls : wordClasses_) {
        auto it = cls.pattern.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            if (insideToken(match)) {
                continue;
            }
            const auto format =
                cls.formats.constFind(match.captured().toLower());
            if (format != cls.formats.constEnd()) {
                setFormat(match.capturedStart(), match.capturedLength(),
                          *format);
            }
        }
    }

    auto numberIt = numberPattern_.globalMatch(text);
    while (numberIt.hasNext()) {
        const QRegularExpressionMatch match = numberIt.next();
        if (!insideToken(match)) {
            setFormat(match.capturedStart(), match.capturedLength(),
                      numberFormat_);
        }
    }

    const auto knownWord = [this](const QString& word) {
        const QString lower = word.toLower();
        for (const WordClass& cls : wordClasses_) {
            if (cls.formats.contains(lower)) {
                return true;
            }
        }
        return false;
    };
    const QRegularExpression callPattern(
        QStringLiteral(R"(\b[A-Za-z_][A-Za-z0-9_]*(?=\s*\())"),
        QRegularExpression::CaseInsensitiveOption);
    auto callIt = callPattern.globalMatch(text);
    while (callIt.hasNext()) {
        const QRegularExpressionMatch match = callIt.next();
        if (!insideToken(match) && !knownWord(match.captured())) {
            setFormat(match.capturedStart(), match.capturedLength(),
                      functionFormat_);
        }
    }

    for (const TokenScan::Span& span : tokens.spans) {
        QTextCharFormat format = commentFormat_;
        if (span.kind == TokenScan::Kind::Literal) {
            format = literalFormat_;
        } else if (span.kind == TokenScan::Kind::Directive) {
            format = directiveFormat_;
        }
        setFormat(span.start, span.length, format);
    }
}

}  // namespace LightCpp::Plugin::Basic
