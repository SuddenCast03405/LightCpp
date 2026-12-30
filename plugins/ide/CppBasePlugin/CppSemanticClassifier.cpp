#include "CppSemanticClassifier.hpp"

#include "CppTokenScan.hpp"

#include <QHash>
#include <QSet>
#include <QStringList>

namespace LightCpp::Plugin::CppBase::Semantic {

namespace {

namespace TokenScan = LightCpp::Plugin::CppBase::TokenScan;

/// The C++ keywords the highlighter already colours. The classifier skips
/// them so it can never repaint `class` as a type just because a name follows
/// it.
const QSet<QString>& keywordSet()
{
    static const QSet<QString> words = {
        QStringLiteral("alignas"),      QStringLiteral("alignof"),
        QStringLiteral("auto"),         QStringLiteral("break"),
        QStringLiteral("case"),         QStringLiteral("catch"),
        QStringLiteral("class"),        QStringLiteral("concept"),
        QStringLiteral("const"),        QStringLiteral("constexpr"),
        QStringLiteral("continue"),     QStringLiteral("co_await"),
        QStringLiteral("co_return"),    QStringLiteral("co_yield"),
        QStringLiteral("decltype"),     QStringLiteral("default"),
        QStringLiteral("delete"),       QStringLiteral("do"),
        QStringLiteral("else"),         QStringLiteral("enum"),
        QStringLiteral("explicit"),     QStringLiteral("export"),
        QStringLiteral("extern"),       QStringLiteral("for"),
        QStringLiteral("friend"),       QStringLiteral("goto"),
        QStringLiteral("if"),           QStringLiteral("inline"),
        QStringLiteral("mutable"),      QStringLiteral("namespace"),
        QStringLiteral("new"),          QStringLiteral("noexcept"),
        QStringLiteral("operator"),     QStringLiteral("private"),
        QStringLiteral("protected"),    QStringLiteral("public"),
        QStringLiteral("register"),     QStringLiteral("requires"),
        QStringLiteral("return"),       QStringLiteral("sizeof"),
        QStringLiteral("static"),       QStringLiteral("static_assert"),
        QStringLiteral("struct"),       QStringLiteral("switch"),
        QStringLiteral("template"),     QStringLiteral("this"),
        QStringLiteral("throw"),        QStringLiteral("try"),
        QStringLiteral("typedef"),      QStringLiteral("typename"),
        QStringLiteral("using"),        QStringLiteral("virtual"),
        QStringLiteral("while"),        QStringLiteral("restrict"),
        QStringLiteral("true"),         QStringLiteral("false"),
        QStringLiteral("nullptr"),
    };
    return words;
}

/// Built-in types are already coloured by the highlighter's type class, and
/// a second, semantic colour would only fight it.
const QSet<QString>& builtinSet()
{
    static const QSet<QString> words = {
        QStringLiteral("bool"),     QStringLiteral("char"),
        QStringLiteral("char8_t"),  QStringLiteral("char16_t"),
        QStringLiteral("char32_t"), QStringLiteral("double"),
        QStringLiteral("float"),    QStringLiteral("int"),
        QStringLiteral("long"),     QStringLiteral("short"),
        QStringLiteral("signed"),   QStringLiteral("unsigned"),
        QStringLiteral("void"),     QStringLiteral("wchar_t"),
        QStringLiteral("size_t"),   QStringLiteral("ptrdiff_t"),
        QStringLiteral("int8_t"),   QStringLiteral("int16_t"),
        QStringLiteral("int32_t"),  QStringLiteral("int64_t"),
        QStringLiteral("uint8_t"),  QStringLiteral("uint16_t"),
        QStringLiteral("uint32_t"), QStringLiteral("uint64_t"),
        QStringLiteral("nullptr_t"), QStringLiteral("uint"),
        QStringLiteral("int8"),     QStringLiteral("int16"),
        QStringLiteral("int32"),    QStringLiteral("int64"),
    };
    return words;
}

const QSet<QString>& namespaceSet()
{
    static const QSet<QString> names = {
        QStringLiteral("std"),       QStringLiteral("boost"),
        QStringLiteral("fmt"),       QStringLiteral("ranges"),
        QStringLiteral("views"),     QStringLiteral("chrono"),
        QStringLiteral("filesystem"),QStringLiteral("literals"),
        QStringLiteral("this_thread"),QStringLiteral("placeholders"),
        QStringLiteral("qt"),        QStringLiteral("Qt"),
        QStringLiteral("testing"),   QStringLiteral("gtest"),
        QStringLiteral("testing"),   QStringLiteral("cv"),
        QStringLiteral("Eigen"),     QStringLiteral("glm"),
        QStringLiteral("spdlog"),    QStringLiteral("nlohmann"),
        QStringLiteral("asio"),      QStringLiteral("msvc"),
        QStringLiteral("detail"),    QStringLiteral("internal"),
        QStringLiteral("impl"),      QStringLiteral("lightcpp"),
        QStringLiteral("LightCpp"),
    };
    return names;
}

const QSet<QString>& knownTypeSet()
{
    static const QSet<QString> names = {
        QStringLiteral("vector"),      QStringLiteral("string"),
        QStringLiteral("wstring"),     QStringLiteral("map"),
        QStringLiteral("unordered_map"),QStringLiteral("set"),
        QStringLiteral("unordered_set"),QStringLiteral("list"),
        QStringLiteral("deque"),       QStringLiteral("array"),
        QStringLiteral("pair"),        QStringLiteral("tuple"),
        QStringLiteral("optional"),    QStringLiteral("variant"),
        QStringLiteral("any"),         QStringLiteral("function"),
        QStringLiteral("shared_ptr"),  QStringLiteral("unique_ptr"),
        QStringLiteral("weak_ptr"),    QStringLiteral("make_shared"),
        QStringLiteral("make_unique"), QStringLiteral("thread"),
        QStringLiteral("mutex"),       QStringLiteral("condition_variable"),
        QStringLiteral("atomic"),      QStringLiteral("filesystem"),
        QStringLiteral("path"),        QStringLiteral("string_view"),
        QStringLiteral("span"),        QStringLiteral("byte"),
        QStringLiteral("u8string"),    QStringLiteral("ostream"),
        QStringLiteral("istream"),     QStringLiteral("stringstream"),
        QStringLiteral("ifstream"),    QStringLiteral("ofstream"),
        QStringLiteral("exception"),   QStringLiteral("runtime_error"),
        QStringLiteral("logic_error"), QStringLiteral("cout"),
        QStringLiteral("cerr"),        QStringLiteral("cin"),
        QStringLiteral("endl"),        QStringLiteral("move"),
        QStringLiteral("forward"),     QStringLiteral("swap"),
    };
    return names;
}

bool isIdentifierStart(QChar c)
{
    return c.isLetter() || c == QLatin1Char('_');
}

bool isIdentifierPart(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

/// ALL_CAPS with at least one letter: the near-universal macro convention.
/// `A` is accepted (a one-letter macro is still a macro); a pure number is
/// not an identifier in the first place.
bool looksLikeMacro(const QString& word)
{
    if (word.size() < 2) {
        return false;
    }
    bool hasLetter = false;
    for (const QChar c : word) {
        if (c.isLetter()) {
            hasLetter = true;
            if (!c.isUpper()) {
                return false;
            }
        } else if (c != QLatin1Char('_') && !c.isDigit()) {
            return false;
        }
    }
    return hasLetter;
}

struct Token {
    int start = 0;
    int length = 0;
    QString text;
    bool identifier = false;

    [[nodiscard]] int end() const { return start + length; }
};

bool overlaps(const QList<TokenScan::Span>& spans, int start, int length)
{
    return TokenScan::overlapsAny(spans, start, length);
}

/// Tokenize identifiers and the punctuation the classifier cares about.
/// Comments and literals are dropped: an identifier inside them is text, not
/// code.
QList<Token> tokenize(const QString& text, const QList<TokenScan::Span>& spans)
{
    QList<Token> tokens;
    qsizetype i = 0;
    while (i < text.size()) {
        if (overlaps(spans, static_cast<int>(i), 1)) {
            // Skip the whole span in one go; spans are sorted and disjoint.
            int advance = 1;
            for (const TokenScan::Span& span : spans) {
                if (i >= span.start && i < span.end()) {
                    advance = span.end() - static_cast<int>(i);
                    break;
                }
            }
            i += advance;
            continue;
        }
        const QChar c = text.at(i);
        if (isIdentifierStart(c)) {
            const qsizetype start = i;
            while (i < text.size() && isIdentifierPart(text.at(i))
                   && !overlaps(spans, static_cast<int>(i), 1)) {
                ++i;
            }
            Token token;
            token.start = static_cast<int>(start);
            token.length = static_cast<int>(i - start);
            token.text = text.mid(start, i - start);
            token.identifier = true;
            tokens.append(token);
            continue;
        }
        if (c == QLatin1Char(':') && i + 1 < text.size()
            && text.at(i + 1) == QLatin1Char(':')) {
            Token token;
            token.start = static_cast<int>(i);
            token.length = 2;
            token.text = QStringLiteral("::");
            token.identifier = false;
            tokens.append(token);
            i += 2;
            continue;
        }
        if (c == QLatin1Char('-') && i + 1 < text.size()
            && text.at(i + 1) == QLatin1Char('>')) {
            Token token;
            token.start = static_cast<int>(i);
            token.length = 2;
            token.text = QStringLiteral("->");
            token.identifier = false;
            tokens.append(token);
            i += 2;
            continue;
        }
        if (c == QLatin1Char(':') || c == QLatin1Char('.')
            || c == QLatin1Char('{') || c == QLatin1Char('}')
            || c == QLatin1Char('=') || c == QLatin1Char('(')
            || c == QLatin1Char(')') || c == QLatin1Char(',')
            || c == QLatin1Char(';') || c == QLatin1Char('*')
            || c == QLatin1Char('&')) {
            Token token;
            token.start = static_cast<int>(i);
            token.length = 1;
            token.text = QString(c);
            token.identifier = false;
            tokens.append(token);
        }
        ++i;
    }
    return tokens;
}

QString previousSignificant(const QList<Token>& tokens, int index)
{
    if (index <= 0) {
        return {};
    }
    return tokens.at(index - 1).text;
}

QString nextSignificant(const QList<Token>& tokens, int index)
{
    if (index + 1 >= tokens.size()) {
        return {};
    }
    return tokens.at(index + 1).text;
}

}  // namespace

bool isKeywordOrBuiltin(const QString& word)
{
    return keywordSet().contains(word) || builtinSet().contains(word);
}

bool isKnownNamespace(const QString& word)
{
    return namespaceSet().contains(word);
}

bool isKnownTypeName(const QString& word)
{
    return knownTypeSet().contains(word);
}

QList<Span> classifyLine(const QString& text, const Context& context,
                         Context* next)
{
    QList<Span> result;
    Context state = context;
    const TokenScan::Line scan =
        TokenScan::scan(text, context.startsInBlockComment);
    const QList<Token> tokens = tokenize(text, scan.spans);

    const auto add = [&result](const Token& token, Kind kind) {
        Span span;
        span.start = token.start;
        span.length = token.length;
        span.kind = kind;
        result.append(span);
    };

    // --- preprocessor line -------------------------------------------------
    qsizetype first = 0;
    while (first < text.size() && text.at(first).isSpace()) {
        ++first;
    }
    const bool preprocessor = first < text.size()
                              && text.at(first) == QLatin1Char('#');

    if (preprocessor) {
        QString directive;
        for (qsizetype i = 0; i < tokens.size(); ++i) {
            const Token& token = tokens.at(i);
            if (!token.identifier) {
                continue;
            }
            if (directive.isEmpty()) {
                directive = token.text;
                continue;
            }
            // #define / #undef name the macro explicitly.
            if (directive == QLatin1String("define")
                || directive == QLatin1String("undef")) {
                add(token, Kind::Macro);
                break;
            }
            // #ifdef / #ifndef take a macro name; #if and #elif mention
            // macros freely, so every ALL_CAPS identifier counts.
            if (looksLikeMacro(token.text)) {
                add(token, Kind::Macro);
            }
        }
        // Braces cannot appear on a preprocessor line (except inside a macro
        // body, where they do not affect the file's block structure).
        if (next != nullptr) {
            *next = state;
        }
        return result;
    }

    // --- enum bodies -------------------------------------------------------
    // Find `enum ... {` on this line and the matching `}` (if it closes on
    // the same line). A multi-line enum is carried by Context::enumDepth.
    int lineEnumStart = -1;
    int lineEnumEnd = -1;
    if (state.inEnum()) {
        lineEnumStart = 0;
    }
    for (int i = 0; i < tokens.size(); ++i) {
        if (tokens.at(i).text != QLatin1String("enum")) {
            continue;
        }
        for (int j = i + 1; j < tokens.size(); ++j) {
            if (tokens.at(j).text == QLatin1String("{")) {
                lineEnumStart = tokens.at(j).end();
                int depth = 1;
                for (int k = j + 1; k < tokens.size(); ++k) {
                    if (tokens.at(k).text == QLatin1String("{")) {
                        ++depth;
                    } else if (tokens.at(k).text == QLatin1String("}")) {
                        --depth;
                        if (depth == 0) {
                            lineEnumEnd = tokens.at(k).start;
                            break;
                        }
                    }
                }
                break;
            }
            if (tokens.at(j).text == QLatin1String(";")) {
                break;
            }
        }
        break;
    }

    // `namespace a::b {` names every identifier between the keyword and the
    // opening brace. Computing that interval once keeps the loop below from
    // needing to remember "we are still in the namespace name".
    int namespaceKeyword = -1;
    int namespaceEnd = -1;
    for (int i = 0; i < tokens.size(); ++i) {
        if (tokens.at(i).text == QLatin1String("namespace")) {
            namespaceKeyword = tokens.at(i).start;
            for (int j = i + 1; j < tokens.size(); ++j) {
                if (tokens.at(j).text == QLatin1String("{")
                    || tokens.at(j).text == QLatin1String(";")) {
                    namespaceEnd = tokens.at(j).start;
                    break;
                }
            }
            break;
        }
    }

    // --- identifier classification ----------------------------------------
    for (int i = 0; i < tokens.size(); ++i) {
        const Token& token = tokens.at(i);
        if (!token.identifier || isKeywordOrBuiltin(token.text)) {
            continue;
        }

        const QString prev = previousSignificant(tokens, i);
        const QString nextToken = nextSignificant(tokens, i);
        const bool afterScope = prev == QLatin1String("::");
        const bool beforeScope = nextToken == QLatin1String("::");
        const bool memberAccess = prev == QLatin1Char('.')
                                  || prev == QLatin1String("->");

        if (namespaceKeyword >= 0 && token.start > namespaceKeyword
            && (namespaceEnd < 0 || token.start < namespaceEnd)) {
            add(token, Kind::Namespace);
            continue;
        }
        if (afterScope) {
            // `std::vector`: the left side was already coloured when it was
            // visited (it is followed by `::`), so only the right side is
            // decided here. Adding the qualifier again would paint the same
            // range twice.
            if (isKnownTypeName(token.text) || looksLikeMacro(token.text)
                || token.text.front().isUpper()) {
                add(token, Kind::Type);
            }
            continue;
        }
        if (beforeScope && isKnownNamespace(token.text)) {
            add(token, Kind::Namespace);
            continue;
        }
        if (prev == QLatin1String("namespace")) {
            add(token, Kind::Namespace);
            continue;
        }
        if (prev == QLatin1String("struct") || prev == QLatin1String("class")
            || prev == QLatin1String("union")
            || prev == QLatin1String("typename")) {
            add(token, Kind::Type);
            continue;
        }
        if (prev == QLatin1String("enum")) {
            add(token, Kind::Type);
            continue;
        }
        if (memberAccess) {
            add(token, Kind::Member);
            continue;
        }
        if (token.text.startsWith(QLatin1String("m_"))
            || token.text.startsWith(QLatin1String("s_"))
            || (token.text.startsWith(QLatin1Char('_'))
                && token.text.size() > 1
                && token.text.at(1).isLower())) {
            add(token, Kind::Member);
            continue;
        }
        if (prev == QLatin1String("auto") || prev == QLatin1String("&")
            || prev == QLatin1String("*")) {
            // `auto x`, `const auto& x`: the name introduced by auto is a
            // local by construction. A `*`/`&` after a type is the same
            // declaration shape.
            if (prev != QLatin1String("&") && prev != QLatin1String("*")) {
                add(token, Kind::Local);
                continue;
            }
        }
        // Enumerator: inside `enum { ... }` and not a call.
        const bool insideEnum =
            (lineEnumStart >= 0 && token.start >= lineEnumStart
             && (lineEnumEnd < 0 || token.start < lineEnumEnd));
        if (insideEnum && nextToken != QLatin1Char('(')) {
            add(token, Kind::Enumerator);
            continue;
        }
        // `MyType value`: an upper-case name directly followed by another
        // identifier, `*` or `&` at statement scope is a type.
        if (token.text.front().isUpper()
            && (nextToken.compare(QLatin1String("*")) == 0
                || nextToken.compare(QLatin1String("&")) == 0
                || (i + 1 < tokens.size() && tokens.at(i + 1).identifier))) {
            add(token, Kind::Type);
            continue;
        }
        if (token.text.endsWith(QLatin1String("_t"))) {
            add(token, Kind::Type);
            continue;
        }
        if (looksLikeMacro(token.text)) {
            add(token, Kind::Macro);
            continue;
        }
    }

    // --- carried state -----------------------------------------------------
    // Brace depth is updated from tokens, so braces in comments and literals
    // do not count.
    int depth = state.braceDepth;
    for (const Token& token : tokens) {
        if (token.identifier) {
            continue;
        }
        if (token.text == QLatin1String("{")) {
            ++depth;
            if (lineEnumStart >= 0 && lineEnumEnd < 0
                && token.start < lineEnumStart) {
                state.enumDepth = depth;
            }
        } else if (token.text == QLatin1String("}")) {
            --depth;
            if (state.inEnum() && depth < state.enumDepth) {
                state.enumDepth = -1;
            }
        }
    }
    state.braceDepth = depth;
    if (state.inEnum() && lineEnumEnd >= 0 && depth < state.enumDepth) {
        state.enumDepth = -1;
    }
    state.startsInBlockComment = scan.endsInsideBlockComment;
    if (next != nullptr) {
        *next = state;
    }
    return result;
}

}  // namespace LightCpp::Plugin::CppBase::Semantic
