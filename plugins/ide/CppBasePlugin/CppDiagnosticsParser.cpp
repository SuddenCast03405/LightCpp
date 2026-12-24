// CppDiagnosticsParser — the GCC/Clang/MSVC diagnostic grammar, as a plugin.
//
// This is the exact parser the IDE used to carry in
// LightCppProject/CompilerDiagnostics.cpp. It moved here because the grammar
// belongs to the toolchain a plugin wraps, not to the IDE: `cpp-base` claims
// the C/C++ compilers, so `cpp-base` is what knows how they print errors.
// With the plugin absent the host keeps every build-log line as plain output,
// which is the honest degradation — no C/C++ grammar, no C/C++ squiggles.
//
// Pure string work: no Qt widgets, no I/O, no state. The host feeds one
// decoded line at a time and keeps whatever comes back.

#include "CppDiagnosticsParser.hpp"

#include <cctype>
#include <limits>

namespace LightCpp::Plugin::CppBase {

namespace {

/// The grammar works on std::string and produces std::string; the interface
/// speaks QString. Convert once, at the edge, instead of teaching the
/// byte-level matcher about UTF-16.
struct Diagnostic {
    std::string file;
    int line = 0;
    int column = 0;
    int severity = 1;
    std::string message;
};

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

/// Read a run of decimal digits starting at `pos`; advances `pos` past them.
/// Returns -1 when there are no digits at `pos` at all, or when the run
/// exceeds INT_MAX (an overlong line or column number is not a location).
int readNumber(const std::string& s, size_t& pos)
{
    if (pos >= s.size() || !isDigit(s[pos])) {
        return -1;
    }
    constexpr long long kMax = std::numeric_limits<int>::max();
    long long value = 0;
    bool overflow = false;
    while (pos < s.size() && isDigit(s[pos])) {
        const int digit = s[pos] - '0';
        if (!overflow) {
            if (value > (kMax - digit) / 10) {
                overflow = true;  // clamp: stop growing, keep consuming digits
            } else {
                value = value * 10 + digit;
            }
        }
        ++pos;
    }
    return overflow ? -1 : static_cast<int>(value);
}

/// Skip spaces (and tabs) starting at `pos`.
void skipSpaces(const std::string& s, size_t& pos)
{
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) {
        ++pos;
    }
}

/// After a severity word, skip spaces past an optional diagnostic code and
/// return the position of the ':' that introduces the message, or npos when
/// the shape is not "<code>: <msg>" / ": <msg>".
///
/// Handles both "error: msg" (no code) and "error LNK2019: msg" /
/// "error C2065: msg" (a code word before the colon), which both the MSVC
/// and the driver-level forms need.
size_t skipCodeToColon(const std::string& s, size_t pos)
{
    skipSpaces(s, pos);
    size_t codeEnd = pos;
    while (codeEnd < s.size() && s[codeEnd] != ':' && s[codeEnd] != ' ') {
        ++codeEnd;
    }
    if (codeEnd < s.size() && s[codeEnd] == ':') {
        return codeEnd;  // ": msg" — the code run was empty
    }
    if (codeEnd > pos && codeEnd < s.size() && s[codeEnd] == ' ') {
        size_t scan = codeEnd;
        skipSpaces(s, scan);
        if (scan < s.size() && s[scan] == ':') {
            return scan;
        }
    }
    return std::string::npos;
}

/// Drop msbuild's console-logger line prefix ("<project number>>"), which is
/// "1>" for a single-project build. msbuild prints every line through it, so
/// a diagnostic arrives as "1>main.cpp(10): error C2065: ..." — left in place
/// the "1>" becomes part of the file name, the Problems entry reads
/// "1>main.cpp" and the double-click cannot open it (or opens an empty tab).
/// A line that starts with digits is only stripped when a '>' actually
/// follows, so "3:x.cpp..." (a line number, not a prefix) is untouched.
[[nodiscard]] std::string stripBuildToolPrefix(const std::string& line)
{
    size_t i = 0;
    while (i < line.size() && isDigit(line[i])) {
        ++i;
    }
    if (i > 0 && i < line.size() && line[i] == '>') {
        return line.substr(i + 1);
    }
    return line;
}

/// Match one of the severity words at `pos` (after optional "fatal ").
/// Returns the LSP severity code (1 = error, 2 = warning) or 0 on no match.
///
/// The localized MSVC words (错误/警告, 致命错误) are matched on their UTF-8
/// bytes: the host decodes console output to QString and hands lines over
/// as UTF-8 std::string, so the byte sequences are stable regardless
/// of the compiler's code page.
int readSeverity(const std::string& s, size_t& pos)
{
    static const char* kFatal = "fatal error";
    static const char* kError = "error";
    static const char* kWarning = "warning";
    // Localized MSVC: "致命错误 Cxxxx:", "错误 Cxxxx:", "警告 Cxxxx:".
    static const char* kFatalCn = "\xE8\x87\xB4\xE5\x91\xBD\xE9\x94\x99\xE8\xAF\xAF";   // 致命错误
    static const char* kErrorCn = "\xE9\x94\x99\xE8\xAF\xAF";                           // 错误
    static const char* kWarningCn = "\xE8\xAD\xA6\xE5\x91\x8A";                         // 警告

    const auto startsWith = [&s, &pos](const char* word) {
        const size_t len = std::char_traits<char>::length(word);
        if (s.compare(pos, len, word) != 0) {
            return false;
        }
        // The word must end here (space, colon or end of line), so
        // "errors" does not come back as "error" — and the multi-byte
        // words do not splice into a longer run of bytes.
        const size_t after = pos + len;
        if (after < s.size() && s[after] != ' ' && s[after] != ':' && s[after] != '\t') {
            return false;
        }
        pos = after;
        return true;
    };

    // Save the position: callers expect `pos` untouched on no match.
    const size_t start = pos;
    if (startsWith(kFatal)) {
        return 1;
    }
    pos = start;
    if (startsWith(kFatalCn)) {
        return 1;
    }
    pos = start;
    if (startsWith(kError)) {
        return 1;
    }
    pos = start;
    if (startsWith(kErrorCn)) {
        return 1;
    }
    pos = start;
    if (startsWith(kWarning)) {
        return 2;
    }
    pos = start;
    if (startsWith(kWarningCn)) {
        return 2;
    }
    pos = start;
    return 0;
}

/// Does `s` look like a compiler driver name ("clang++", "g++",
/// "collect2.exe", "cc1plus")? Used to keep driver-level errors from
/// swallowing source-file diagnostics. A path with separators is not a
/// bare driver name.
bool looksLikeDriverName(const std::string& s)
{
    if (s.empty() || s.find('/') != std::string::npos
        || s.find('\\') != std::string::npos) {
        return false;
    }
    for (const char c : s) {
        const bool ok = std::isalnum(static_cast<unsigned char>(c))
                        || c == '+' || c == '-' || c == '_' || c == '.';
        if (!ok) {
            return false;
        }
    }
    return true;
}

std::optional<Diagnostic> makeLocated(const std::string& file, int line,
                                              int column, int severity,
                                              const std::string& message)
{
    Diagnostic d;
    d.file = file;
    d.line = line > 0 ? line - 1 : 0;    // store 0-based
    d.column = column > 0 ? column - 1 : 0;
    d.severity = severity;
    d.message = message;
    return d;
}

/// A file part may be anything the compiler printed, but it must not be
/// empty and must not itself be just spaces. Drive letters are fine.
bool looksLikeFileName(const std::string& s)
{
    return !s.empty() && s.find_first_not_of(" \t") != std::string::npos;
}

/// GNU/Clang style: <file>:<line>:<col>: severity: <msg>  (col optional).
/// Candidates for the colon that ends the file part are scanned LEFT to
/// RIGHT, taking the first one followed by "<digits>:[<digits>:] <severity>:".
/// Scanning from the left keeps Windows drive letters ("E:/x.cpp") intact —
/// the drive colon is never followed by digits — and anchors the outermost
/// digits run, so "file.cpp:3:5: error:" binds file.cpp to line 3, col 5
/// rather than mis-anchoring on the inner colon.
std::optional<Diagnostic> parseGnuStyle(const std::string& line)
{
    const size_t size = line.size();
    for (size_t i = 0; i + 1 < size; ++i) {
        if (line[i] != ':') {
            continue;
        }
        size_t pos = i + 1;
        const int lineNo = readNumber(line, pos);
        if (lineNo <= 0) {
            continue;
        }
        if (pos >= line.size() || line[pos] != ':') {
            continue;
        }
        ++pos;
        int columnNo = 0;
        const int maybeColumn = readNumber(line, pos);
        if (maybeColumn > 0 && pos < line.size() && line[pos] == ':') {
            columnNo = maybeColumn;
            ++pos;
        }
        skipSpaces(line, pos);
        const int severity = readSeverity(line, pos);
        if (severity == 0) {
            continue;
        }
        if (pos >= line.size() || line[pos] != ':') {
            continue;
        }
        size_t msgPos = pos + 1;
        skipSpaces(line, msgPos);
        if (msgPos >= line.size()) {
            continue;  // severity with no message — not a report line
        }
        const std::string file = line.substr(0, i);
        if (!looksLikeFileName(file)) {
            continue;
        }
        return makeLocated(file, lineNo, columnNo, severity,
                           line.substr(msgPos));
    }
    return std::nullopt;
}


/// MSVC style: <file>(<line>[,<col>]): severity [Cxxxx]: <msg>.
///
/// The location parenthesis is scanned LEFT to RIGHT, taking the first one
/// whose contents parse as "<digits>[,<digits>]": taking the LAST '(' used
/// to derail as soon as the message itself contained a parenthesis
/// ("error: 括号不匹配((" or an English "unmatched '('"), which every
/// localized-vs-error line with a '(' in its text did.
std::optional<Diagnostic> parseMsvcStyle(const std::string& line)
{
    for (size_t open = line.find('('); open != std::string::npos;
         open = line.find('(', open + 1)) {
        size_t pos = open + 1;
        const int lineNo = readNumber(line, pos);
        if (lineNo <= 0) {
            continue;
        }
        int columnNo = 0;
        if (pos < line.size() && line[pos] == ',') {
            ++pos;
            columnNo = readNumber(line, pos);
            if (columnNo <= 0) {
                continue;
            }
        }
        if (pos >= line.size() || line[pos] != ')') {
            continue;
        }
        ++pos;
        if (pos >= line.size() || line[pos] != ':') {
            continue;
        }
        ++pos;
        skipSpaces(line, pos);
        const int severity = readSeverity(line, pos);
        if (severity == 0) {
            continue;
        }
        // Optional diagnostic code ("C2065" or the localized shape), then
        // the ':' before the message. An unrecognised code word
        // ("warning something else") means this is not a report line.
        const size_t colon = skipCodeToColon(line, pos);
        if (colon == std::string::npos) {
            continue;
        }
        pos = colon;
        size_t msgPos = pos + 1;
        skipSpaces(line, msgPos);
        if (msgPos >= line.size()) {
            continue;
        }
        return makeLocated(line.substr(0, open), lineNo, columnNo, severity,
                           line.substr(msgPos));
    }
    return std::nullopt;
}

/// Driver level: <program>: error: <msg> (no source location).
std::optional<Diagnostic> parseDriverStyle(const std::string& line)
{
    const size_t sep = line.find(": ");
    if (sep == std::string::npos) {
        return std::nullopt;
    }
    // Trim the surroundings: GNU linker output writes "main.obj : error
    // LNK2019: ..." with a space before the colon, and the trailing space made
    // looksLikeDriverName reject it — so a link failure produced no Problems
    // entry at all ("0 errors" while the build was red).
    std::string program = line.substr(0, sep);
    const size_t firstNonSpace = program.find_first_not_of(" \t");
    const size_t lastNonSpace = program.find_last_not_of(" \t");
    if (firstNonSpace == std::string::npos) {
        return std::nullopt;
    }
    program = program.substr(firstNonSpace, lastNonSpace - firstNonSpace + 1);
    if (!looksLikeDriverName(program)) {
        return std::nullopt;
    }
    size_t pos = sep + 2;
    const int severity = readSeverity(line, pos);
    if (severity == 0) {
        return std::nullopt;
    }
    // Optional diagnostic code between the severity and the ':'
    // ("main.obj : error LNK2019: ..."), the same shape the MSVC form uses.
    const size_t colon = skipCodeToColon(line, pos);
    if (colon == std::string::npos) {
        return std::nullopt;
    }
    size_t msgPos = colon + 1;
    skipSpaces(line, msgPos);
    if (msgPos >= line.size()) {
        return std::nullopt;
    }
    Diagnostic d;
    d.file.clear();
    d.line = 0;
    d.column = 0;
    d.severity = severity;
    d.message = line.substr(msgPos);
    return d;
}

/// A build tool's own failure summary: <make>: *** <why> (no location).
///
/// GNU make reports a failed recipe this way — "make: *** [Makefile.win:12:
/// all] Error 1", "mingw32-make: *** No rule to make target 'x'.  Stop." — and
/// ninja has its own "build stopped" line. None of them carries an "error:"
/// word: the word is capitalised and sits behind "***", which is why
/// parseDriverStyle cannot see it. Without these the build could be red while
/// the Problems list stayed empty — the failure was only ever reported by a
/// line nothing matched.
///
/// Deliberately an allowlist rather than "anything followed by ***": that
/// marker turns up in plenty of ordinary output (a compiler echoing a source
/// line, a test log), and a wrong match puts a bogus entry in Problems — which
/// is exactly why this was left alone until it could be written narrowly.
std::optional<Diagnostic> parseBuildToolSummary(const std::string& line)
{
    struct Shape {
        const char* program;   // executable name as printed
        const char* marker;
    };
    static const Shape kShapes[] = {
        {"make", ": *** "},
        {"make.exe", ": *** "},
        {"mingw32-make", ": *** "},
        {"mingw32-make.exe", ": *** "},
        {"gmake", ": *** "},
        {"gmake.exe", ": *** "},
        {"ninja", ": build stopped: "},
        {"ninja.exe", ": build stopped: "},
    };

    for (const Shape& shape : kShapes) {
        const size_t at = line.find(shape.marker);
        if (at == std::string::npos) {
            continue;
        }
        // The tool may print its full path ("E:/msys64/…/mingw32-make.exe"),
        // so compare the last component only.
        std::string program = line.substr(0, at);
        const size_t slash = program.find_last_of("/\\");
        if (slash != std::string::npos) {
            program = program.substr(slash + 1);
        }
        if (program != shape.program) {
            continue;
        }
        // The whole line is the message: for a summary the tool's own name is
        // the subject ("make: *** …"), so stripping it the way the driver form
        // does would leave a bare "[Makefile.win:12: all] Error 1".
        Diagnostic d;
        d.file.clear();
        d.line = 0;
        d.column = 0;
        d.severity = 1;
        d.message = line;
        return d;
    }
    return std::nullopt;
}

}  // namespace

std::optional<Diagnostic> parseLineToDiagnostic(const std::string& line)
{
    if (line.empty()) {
        return std::nullopt;
    }
    const std::string stripped = stripBuildToolPrefix(line);
    if (auto d = parseGnuStyle(stripped)) {
        return d;
    }
    if (auto d = parseMsvcStyle(stripped)) {
        return d;
    }
    if (auto d = parseBuildToolSummary(stripped)) {
        return d;
    }
    return parseDriverStyle(stripped);
}

}  // namespace LightCpp::Plugin::CppBase

namespace LightCpp::Plugin::CppBase {

QString CppDiagnosticsParser::languageId() const
{
    return QStringLiteral("cpp");
}

bool CppDiagnosticsParser::parseLine(const QString& line,
                                     PluginDiagnostic* out) const
{
    if (out == nullptr || line.isEmpty()) {
        return false;
    }
    // The grammar was written against std::string and stays that way: it is
    // byte-oriented (localized MSVC words are matched on their UTF-8 bytes),
    // and re-expressing it over QString would change what it accepts for no
    // gain. toStdString() is UTF-8, which is exactly what it expects.
    const std::optional<Diagnostic> parsed =
        parseLineToDiagnostic(line.toStdString());
    if (!parsed.has_value()) {
        return false;
    }
    out->file = QString::fromStdString(parsed->file);
    out->line = parsed->line;
    out->column = parsed->column;
    out->severity = parsed->severity;
    out->message = QString::fromStdString(parsed->message);
    return true;
}

}  // namespace LightCpp::Plugin::CppBase
