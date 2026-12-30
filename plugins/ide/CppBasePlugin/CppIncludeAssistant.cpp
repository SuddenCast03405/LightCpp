#include "CppIncludeAssistant.hpp"

#include "CppTokenScan.hpp"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

namespace LightCpp::Plugin::CppBase::IncludeAssistant {

namespace {

struct SymbolRule {
    const char* symbol;  // "std::vector"
    const char* header;  // "<vector>"
};

/// The standard-library symbols this assistant knows. The list is
/// intentionally short and high-confidence: every entry is a symbol that is
/// spelled exactly this way and lives in exactly this header. Adding a
/// symbol that is also declared elsewhere would make the suggestion a
/// coin flip.
const SymbolRule kRules[] = {
    {"std::cout", "<iostream>"},
    {"std::cerr", "<iostream>"},
    {"std::cin", "<iostream>"},
    {"std::endl", "<iostream>"},
    {"std::string", "<string>"},
    {"std::wstring", "<string>"},
    {"std::getline", "<string>"},
    {"std::to_string", "<string>"},
    {"std::stoi", "<string>"},
    {"std::stod", "<string>"},
    {"std::string_view", "<string_view>"},
    {"std::vector", "<vector>"},
    {"std::list", "<list>"},
    {"std::deque", "<deque>"},
    {"std::array", "<array>"},
    {"std::map", "<map>"},
    {"std::multimap", "<map>"},
    {"std::set", "<set>"},
    {"std::multiset", "<set>"},
    {"std::unordered_map", "<unordered_map>"},
    {"std::unordered_set", "<unordered_set>"},
    {"std::stack", "<stack>"},
    {"std::queue", "<queue>"},
    {"std::priority_queue", "<queue>"},
    {"std::pair", "<utility>"},
    {"std::make_pair", "<utility>"},
    {"std::move", "<utility>"},
    {"std::forward", "<utility>"},
    {"std::swap", "<utility>"},
    {"std::unique_ptr", "<memory>"},
    {"std::shared_ptr", "<memory>"},
    {"std::weak_ptr", "<memory>"},
    {"std::make_unique", "<memory>"},
    {"std::make_shared", "<memory>"},
    {"std::optional", "<optional>"},
    {"std::variant", "<variant>"},
    {"std::any", "<any>"},
    {"std::function", "<functional>"},
    {"std::bind", "<functional>"},
    {"std::tuple", "<tuple>"},
    {"std::tie", "<tuple>"},
    {"std::sort", "<algorithm>"},
    {"std::stable_sort", "<algorithm>"},
    {"std::find", "<algorithm>"},
    {"std::find_if", "<algorithm>"},
    {"std::max", "<algorithm>"},
    {"std::min", "<algorithm>"},
    {"std::clamp", "<algorithm>"},
    {"std::transform", "<algorithm>"},
    {"std::accumulate", "<numeric>"},
    {"std::iota", "<numeric>"},
    {"std::filesystem", "<filesystem>"},
    {"std::thread", "<thread>"},
    {"std::mutex", "<mutex>"},
    {"std::lock_guard", "<mutex>"},
    {"std::unique_lock", "<mutex>"},
    {"std::atomic", "<atomic>"},
    {"std::future", "<future>"},
    {"std::promise", "<future>"},
    {"std::chrono", "<chrono>"},
    {"std::stringstream", "<sstream>"},
    {"std::ostringstream", "<sstream>"},
    {"std::istringstream", "<sstream>"},
    {"std::ifstream", "<fstream>"},
    {"std::ofstream", "<fstream>"},
    {"std::fstream", "<fstream>"},
    {"std::regex", "<regex>"},
    {"std::runtime_error", "<stdexcept>"},
    {"std::logic_error", "<stdexcept>"},
    {"std::out_of_range", "<stdexcept>"},
    {"std::size_t", "<cstddef>"},
    {"std::uint8_t", "<cstdint>"},
    {"std::uint16_t", "<cstdint>"},
    {"std::uint32_t", "<cstdint>"},
    {"std::uint64_t", "<cstdint>"},
    {"std::int32_t", "<cstdint>"},
    {"std::int64_t", "<cstdint>"},
    {"std::printf", "<cstdio>"},
    {"std::snprintf", "<cstdio>"},
    {"std::FILE", "<cstdio>"},
    {"std::sqrt", "<cmath>"},
    {"std::abs", "<cmath>"},
    {"std::round", "<cmath>"},
    {"std::isdigit", "<cctype>"},
    {"std::isspace", "<cctype>"},
    {"std::toupper", "<cctype>"},
    {"std::tolower", "<cctype>"},
    {"std::strlen", "<cstring>"},
    {"std::memcpy", "<cstring>"},
    {"std::strcmp", "<cstring>"},
};

/// The header without its angle brackets or quotes, for comparison against
/// parsedIncludes().
QString headerName(const QString& header)
{
    QString name = header.trimmed();
    if (name.size() >= 2
        && ((name.front() == QLatin1Char('<')
             && name.back() == QLatin1Char('>'))
            || (name.front() == QLatin1Char('"')
                && name.back() == QLatin1Char('"')))) {
        name = name.mid(1, name.size() - 2);
    }
    return name;
}

bool isAlreadyIncluded(const QString& header, const QStringList& includes)
{
    const QString name = headerName(header);
    for (const QString& include : includes) {
        if (include.compare(name, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

/// True when `symbol` occurs as a whole token. `std::vector<int>` and
/// `std::vector` both match; `mystd::vectorize` does not.
bool usesSymbol(const QString& text, const QString& symbol)
{
    const QRegularExpression pattern(
        QStringLiteral("(?<![\\w:])%1(?![\\w:])")
            .arg(QRegularExpression::escape(symbol)));
    return pattern.match(text).hasMatch();
}

/// The text with comments and literals blanked out, so a symbol that only
/// appears in prose or in a string does not count as a use. Lengths are
/// preserved, which keeps the scan simple and makes a future "which line"
/// answer possible without re-scanning.
QString codeOnly(const QString& text)
{
    QString out;
    bool inBlockComment = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const LightCpp::Plugin::CppBase::TokenScan::Line scan =
            LightCpp::Plugin::CppBase::TokenScan::scan(line, inBlockComment);
        inBlockComment = scan.endsInsideBlockComment;
        QString cleaned = line;
        for (const LightCpp::Plugin::CppBase::TokenScan::Span& span : scan.spans) {
            for (int i = span.start; i < span.end() && i < cleaned.size(); ++i) {
                cleaned[i] = QLatin1Char(' ');
            }
        }
        out.append(cleaned);
        out.append(QLatin1Char('\n'));
    }
    return out;
}

}  // namespace

QStringList parsedIncludes(const QString& text)
{
    QStringList includes;
    static const QRegularExpression includeLine(
        QStringLiteral("^\\s*#\\s*include\\s*[<\"]([^>\"]+)[>\"]"));
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        const auto match = includeLine.match(line);
        if (match.hasMatch()) {
            includes.append(match.captured(1).trimmed());
        }
    }
    return includes;
}

int insertionLine(const QString& text)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    int lastInclude = -1;
    bool inBlockComment = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i);
        if (inBlockComment) {
            if (line.contains(QLatin1String("*/"))) {
                inBlockComment = false;
            }
            continue;
        }
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QLatin1String("/*"))) {
            inBlockComment = !trimmed.contains(QLatin1String("*/"));
            continue;
        }
        if (trimmed.startsWith(QLatin1String("#"))) {
            if (trimmed.contains(QLatin1String("include"))) {
                lastInclude = i;
            }
            continue;
        }
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("//"))) {
            continue;
        }
        break;
    }
    if (lastInclude >= 0) {
        return lastInclude;
    }
    // No include yet: keep the file's leading comment block and #pragma once
    // above the new include, and insert before the first declaration.
    int line = 0;
    while (line < lines.size()) {
        const QString trimmed = lines.at(line).trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("//"))
            || trimmed.startsWith(QLatin1String("/*"))
            || trimmed.startsWith(QLatin1String("#pragma"))) {
            ++line;
            continue;
        }
        break;
    }
    return line > 0 ? line - 1 : 0;
}

QList<Suggestion> missingIncludes(const QString& text)
{
    QList<Suggestion> suggestions;
    if (text.isEmpty()) {
        return suggestions;
    }
    const QStringList includes = parsedIncludes(text);
    const int line = insertionLine(text);
    const QString code = codeOnly(text);

    QSet<QString> seenHeaders;
    for (const SymbolRule& rule : kRules) {
        const QString symbol = QString::fromLatin1(rule.symbol);
        const QString header = QString::fromLatin1(rule.header);
        if (seenHeaders.contains(header) || isAlreadyIncluded(header, includes)) {
            continue;
        }
        if (!usesSymbol(code, symbol)) {
            continue;
        }
        seenHeaders.insert(header);
        Suggestion suggestion;
        suggestion.header = header;
        suggestion.symbol = symbol;
        suggestion.insertAfterLine = line;
        suggestions.append(suggestion);
    }
    return suggestions;
}

QString applyInclude(const QString& text, const QString& header)
{
    if (isAlreadyIncluded(header, parsedIncludes(text))) {
        return text;
    }
    const QString newline = text.contains(QLatin1String("\r\n"))
                                ? QStringLiteral("\r\n")
                                : QStringLiteral("\n");
    QStringList lines = text.split(QLatin1Char('\n'));
    // split() leaves the '\r' attached; keep it out of the inserted line and
    // restore the original endings by joining with '\n' again (the '\r's are
    // still on the other lines).
    for (QString& line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }
    }
    const int after = insertionLine(text);
    const QString includeLine = QStringLiteral("#include ") + header;
    if (lines.size() == 1 && lines.first().isEmpty()) {
        return includeLine + newline;
    }
    lines.insert(after + 1, includeLine);
    QString joined = lines.join(QLatin1Char('\n'));
    if (newline == QLatin1String("\r\n")) {
        joined.replace(QLatin1String("\n"), QStringLiteral("\r\n"));
    }
    if (!joined.endsWith(QLatin1Char('\n'))) {
        joined += newline;
    }
    return joined;
}

}  // namespace LightCpp::Plugin::CppBase::IncludeAssistant
