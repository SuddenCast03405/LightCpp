#include "PascalSyntaxHighlighter.hpp"

#include <algorithm>

#include <QRegularExpression>
#include <QTextDocument>

#include "PascalTokenScan.hpp"

namespace LightCpp::Plugin::Pascal {
namespace {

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

QStringList pascalKeywords()
{
    return {
        QStringLiteral("absolute"),   QStringLiteral("abstract"),
        QStringLiteral("alias"),      QStringLiteral("and"),
        QStringLiteral("array"),      QStringLiteral("as"),
        QStringLiteral("asm"),        QStringLiteral("assembler"),
        QStringLiteral("at"),         QStringLiteral("automated"),
        QStringLiteral("begin"),      QStringLiteral("break"),
        QStringLiteral("case"),       QStringLiteral("cdecl"),
        QStringLiteral("class"),      QStringLiteral("const"),
        QStringLiteral("constref"),   QStringLiteral("constructor"),
        QStringLiteral("contains"),   QStringLiteral("continue"),
        QStringLiteral("cppdecl"),    QStringLiteral("default"),
        QStringLiteral("deprecated"), QStringLiteral("destructor"),
        QStringLiteral("dispid"),     QStringLiteral("dispinterface"),
        QStringLiteral("div"),        QStringLiteral("do"),
        QStringLiteral("downto"),     QStringLiteral("dynamic"),
        QStringLiteral("else"),       QStringLiteral("end"),
        QStringLiteral("except"),     QStringLiteral("experimental"),
        QStringLiteral("export"),     QStringLiteral("exports"),
        QStringLiteral("external"),   QStringLiteral("far"),
        QStringLiteral("file"),       QStringLiteral("final"),
        QStringLiteral("finalization"), QStringLiteral("finally"),
        QStringLiteral("for"),        QStringLiteral("forward"),
        QStringLiteral("function"),   QStringLiteral("generic"),
        QStringLiteral("goto"),       QStringLiteral("hardfloat"),
        QStringLiteral("helper"),     QStringLiteral("if"),
        QStringLiteral("implementation"), QStringLiteral("implements"),
        QStringLiteral("in"),         QStringLiteral("index"),
        QStringLiteral("inherited"),  QStringLiteral("initialization"),
        QStringLiteral("inline"),     QStringLiteral("interface"),
        QStringLiteral("interrupt"),  QStringLiteral("iocheck"),
        QStringLiteral("is"),         QStringLiteral("label"),
        QStringLiteral("library"),    QStringLiteral("message"),
        QStringLiteral("mod"),        QStringLiteral("mwpascal"),
        QStringLiteral("name"),       QStringLiteral("near"),
        QStringLiteral("nodefault"),  QStringLiteral("noreturn"),
        QStringLiteral("not"),        QStringLiteral("objcclass"),
        QStringLiteral("objccategory"), QStringLiteral("objcprotocol"),
        QStringLiteral("object"),     QStringLiteral("of"),
        QStringLiteral("on"),         QStringLiteral("operator"),
        QStringLiteral("or"),         QStringLiteral("otherwise"),
        QStringLiteral("out"),        QStringLiteral("overload"),
        QStringLiteral("override"),   QStringLiteral("package"),
        QStringLiteral("packed"),     QStringLiteral("pascal"),
        QStringLiteral("platform"),   QStringLiteral("private"),
        QStringLiteral("procedure"),  QStringLiteral("program"),
        QStringLiteral("property"),   QStringLiteral("protected"),
        QStringLiteral("public"),     QStringLiteral("published"),
        QStringLiteral("raise"),      QStringLiteral("read"),
        QStringLiteral("readonly"),   QStringLiteral("record"),
        QStringLiteral("reference"),  QStringLiteral("register"),
        QStringLiteral("reintroduce"), QStringLiteral("repeat"),
        QStringLiteral("requires"),   QStringLiteral("resident"),
        QStringLiteral("resourcestring"), QStringLiteral("safecall"),
        QStringLiteral("saveregisters"), QStringLiteral("sealed"),
        QStringLiteral("set"),        QStringLiteral("shl"),
        QStringLiteral("shr"),        QStringLiteral("softfloat"),
        QStringLiteral("specialization"), QStringLiteral("static"),
        QStringLiteral("stdcall"),    QStringLiteral("stored"),
        QStringLiteral("strict"),     QStringLiteral("stringresource"),
        QStringLiteral("then"),       QStringLiteral("threadvar"),
        QStringLiteral("to"),         QStringLiteral("try"),
        QStringLiteral("type"),       QStringLiteral("unit"),
        QStringLiteral("unmanaged"),  QStringLiteral("unsafe"),
        QStringLiteral("until"),      QStringLiteral("uses"),
        QStringLiteral("var"),        QStringLiteral("varargs"),
        QStringLiteral("virtual"),    QStringLiteral("weak"),
        QStringLiteral("while"),      QStringLiteral("winapi"),
        QStringLiteral("with"),       QStringLiteral("write"),
        QStringLiteral("writeonly"),  QStringLiteral("xor"),
        QStringLiteral("true"),       QStringLiteral("false"),
        QStringLiteral("nil"),
    };
}

QStringList pascalTypes()
{
    return {
        QStringLiteral("boolean"),    QStringLiteral("byte"),
        QStringLiteral("shortint"),   QStringLiteral("smallint"),
        QStringLiteral("integer"),    QStringLiteral("int64"),
        QStringLiteral("qword"),      QStringLiteral("cardinal"),
        QStringLiteral("longint"),    QStringLiteral("longword"),
        QStringLiteral("dword"),      QStringLiteral("word"),
        QStringLiteral("nativeint"),  QStringLiteral("nativeuint"),
        QStringLiteral("real"),       QStringLiteral("single"),
        QStringLiteral("double"),     QStringLiteral("extended"),
        QStringLiteral("currency"),   QStringLiteral("comp"),
        QStringLiteral("char"),       QStringLiteral("wchar"),
        QStringLiteral("pchar"),      QStringLiteral("pwidechar"),
        QStringLiteral("ansichar"),   QStringLiteral("widechar"),
        QStringLiteral("unicodestring"), QStringLiteral("string"),
        QStringLiteral("ansistring"), QStringLiteral("widestring"),
        QStringLiteral("shortstring"), QStringLiteral("rawbytestring"),
        QStringLiteral("utf8string"), QStringLiteral("variant"),
        QStringLiteral("olevariant"), QStringLiteral("tobject"),
        QStringLiteral("tclass"),     QStringLiteral("tarray"),
        QStringLiteral("tlist"),      QStringLiteral("tstringlist"),
        QStringLiteral("exception"),  QStringLiteral("pointer"),
        QStringLiteral("int8"),       QStringLiteral("int16"),
        QStringLiteral("int32"),      QStringLiteral("uint8"),
        QStringLiteral("uint16"),     QStringLiteral("uint32"),
        QStringLiteral("uint64"),     QStringLiteral("sizeint"),
        QStringLiteral("sizeuint"),   QStringLiteral("ptrint"),
        QStringLiteral("ptruint"),    QStringLiteral("valreal"),
        QStringLiteral("real48"),     QStringLiteral("bytebool"),
        QStringLiteral("wordbool"),   QStringLiteral("longbool"),
        QStringLiteral("qwordbool"),  QStringLiteral("tdatetime"),
    };
}

}  // namespace

PascalSyntaxHighlighter::PascalSyntaxHighlighter(QTextDocument* document)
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
    addWordClass(pascalKeywords(), keywordFormat_);
    addWordClass(pascalTypes(), typeFormat_);

    numberPattern_ = QRegularExpression(
        QStringLiteral(
            R"((?<![A-Za-z0-9_])(?:\$[0-9A-Fa-f]+|%[01]+|#[0-9]+|[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)(?![A-Za-z0-9_]))"));
}

PascalSyntaxHighlighter::~PascalSyntaxHighlighter() = default;

void PascalSyntaxHighlighter::highlightBlock(const QString& text)
{
    const TokenScan::Line tokens = TokenScan::scan(text, previousBlockState());
    setCurrentBlockState(tokens.endState);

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

}  // namespace LightCpp::Plugin::Pascal
