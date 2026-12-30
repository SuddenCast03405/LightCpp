#include "LightCpp/Project/CMakeListsEditor.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

namespace LightCpp::Project {
namespace {

const QString kCmakeLists = QStringLiteral("CMakeLists.txt");

/// A CMake invocation (`add_executable(...)`, `add_library(...)`,
/// `target_sources(...)`) inside the text, as byte offsets of the whole call
/// and of its closing parenthesis.
struct CallRange {
    qsizetype start = 0;
    qsizetype openParen = 0;
    qsizetype closeParen = 0;
    QString command;
};

bool isCommandChar(QChar ch)
{
    return ch.isLetterOrNumber() || ch == QLatin1Char('_');
}

/// Find every add_executable / add_library / target_sources call. Parentheses
/// nest and quoted strings may contain them, so the closing parenthesis is
/// found with a small scanner instead of a regular expression.
QList<CallRange> findCalls(const QString& text)
{
    QList<CallRange> calls;
    const QStringList commands = {QStringLiteral("add_executable"),
                                  QStringLiteral("add_library"),
                                  QStringLiteral("target_sources")};
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (i > 0 && isCommandChar(text.at(i - 1))) {
            continue;
        }
        bool matched = false;
        QString command;
        qsizetype after = i;
        for (const QString& candidate : commands) {
            if (text.mid(i, candidate.size()).compare(candidate,
                                                      Qt::CaseInsensitive) == 0) {
                matched = true;
                command = candidate;
                after = i + candidate.size();
                break;
            }
        }
        if (!matched) {
            continue;
        }
        const bool atStart = (i == 0 || text.at(i - 1).isSpace()
                              || text.at(i - 1) == QLatin1Char('(')
                              || text.at(i - 1) == QLatin1Char('\n'));
        if (!atStart) {
            continue;
        }
        qsizetype open = after;
        while (open < text.size() && text.at(open).isSpace()) {
            ++open;
        }
        if (open >= text.size() || text.at(open) != QLatin1Char('(')) {
            continue;
        }
        int depth = 0;
        bool inQuote = false;
        bool escaped = false;
        qsizetype close = -1;
        for (qsizetype j = open; j < text.size(); ++j) {
            const QChar ch = text.at(j);
            if (escaped) {
                escaped = false;
                continue;
            }
            if (inQuote && ch == QLatin1Char('\\')) {
                escaped = true;
                continue;
            }
            if (ch == QLatin1Char('"')) {
                inQuote = !inQuote;
                continue;
            }
            if (inQuote) {
                continue;
            }
            if (ch == QLatin1Char('(')) {
                ++depth;
            } else if (ch == QLatin1Char(')')) {
                --depth;
                if (depth == 0) {
                    close = j;
                    break;
                }
            }
        }
        if (close < 0) {
            continue;
        }
        CallRange range;
        range.start = i;
        range.openParen = open;
        range.closeParen = close;
        range.command = command;
        calls.append(range);
        i = close;
    }
    return calls;
}

/// CMake argument spelling for a relative path: quoted only when it contains
/// whitespace or characters CMake would split on.
QString cmakeToken(const QString& relative)
{
    static const QRegularExpression needsQuote(QStringLiteral("[\\s\"();]"));
    if (needsQuote.match(relative).hasMatch()) {
        return QLatin1Char('"') + relative + QLatin1Char('"');
    }
    return relative;
}

/// Escape `text` for QRegularExpression.
QString escaped(const QString& text)
{
    return QRegularExpression::escape(text);
}

/// The token as it may appear in CMake: quoted or bare.
QString tokenPattern(const QString& relative)
{
    const QString bare = escaped(relative);
    return QStringLiteral("(?:\"%1\"|%1)").arg(bare);
}

QString relativeToBase(const QString& baseDir, const QString& path)
{
    const QString base = QDir(baseDir).absolutePath();
    const QString absolute = QFileInfo(path).isAbsolute()
                                 ? QDir::cleanPath(path)
                                 : QDir(base).absoluteFilePath(path);
    const QString relative = QDir(base).relativeFilePath(absolute);
    if (relative.isEmpty() || relative.startsWith(QStringLiteral(".."))
        || QFileInfo(relative).isAbsolute()) {
        return {};
    }
    return relative;
}

QString relativeTo(const QString& projectDir, const QString& path)
{
    return relativeToBase(projectDir, path);
}

/// CMakeLists.txt files from the file's directory up to the project root.
/// A source in `src/` usually belongs to `src/CMakeLists.txt`; walking to the
/// root covers single-list projects and files outside nested targets.
QStringList candidateCMakeLists(const QString& projectDir, const QString& path)
{
    const QString root = QDir(projectDir).absolutePath();
    const QString absolute = QFileInfo(path).isAbsolute()
                                 ? QDir::cleanPath(path)
                                 : QDir(root).absoluteFilePath(path);
    QString dir = QFileInfo(absolute).absolutePath();
    QStringList lists;
    while (!dir.isEmpty()
           && (dir == root || dir.startsWith(root + QLatin1Char('/')))) {
        const QString candidate = QDir(dir).filePath(kCmakeLists);
        if (QFileInfo(candidate).isFile() && !lists.contains(candidate)) {
            lists.append(candidate);
        }
        if (dir == root) {
            break;
        }
        const QString parent = QFileInfo(dir).absolutePath();
        if (parent == dir) {
            break;
        }
        dir = parent;
    }
    const QString rootLists = QDir(root).filePath(kCmakeLists);
    if (QFileInfo(rootLists).isFile() && !lists.contains(rootLists)) {
        lists.append(rootLists);
    }
    return lists;
}

QString lineEnding(const QString& text)
{
    return text.contains(QStringLiteral("\r\n")) ? QStringLiteral("\r\n")
                                                   : QStringLiteral("\n");
}

bool writeText(const QString& path, const QString& text, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot write %1: %2")
                         .arg(QDir::toNativeSeparators(path), file.errorString());
        }
        return false;
    }
    const QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size()) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot write %1: %2")
                         .arg(QDir::toNativeSeparators(path), file.errorString());
        }
        return false;
    }
    return true;
}

bool readText(const QString& path, QString* text, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot read %1: %2")
                         .arg(QDir::toNativeSeparators(path), file.errorString());
        }
        return false;
    }
    *text = QString::fromUtf8(file.readAll());
    return true;
}

/// Insert `token` before the closing parenthesis of the call at `range`.
QString insertToken(const QString& text, const CallRange& range,
                    const QString& token)
{
    const QString body = text.mid(range.start, range.closeParen - range.start);
    if (body.contains(QLatin1Char('\n'))) {
        // Multi-line call: put the new argument on its own line with the same
        // indentation as the line holding the closing parenthesis.
        qsizetype lineStart = range.closeParen;
        while (lineStart > range.start && text.at(lineStart - 1) != QLatin1Char('\n')) {
            --lineStart;
        }
        QString indent;
        for (qsizetype i = lineStart; i < range.closeParen; ++i) {
            if (text.at(i).isSpace() && text.at(i) != QLatin1Char('\n')) {
                indent += text.at(i);
            } else {
                break;
            }
        }
        if (indent.isEmpty()) {
            indent = QStringLiteral("    ");
        }
        return text.left(lineStart) + indent + token + lineEnding(text)
               + text.mid(lineStart);
    }
    return text.left(range.closeParen) + QLatin1Char(' ') + token
           + text.mid(range.closeParen);
}

/// Remove every occurrence of `token` from the body of one call. Whitespace
/// in front of the token goes with it so removing a middle entry does not
/// leave a double space or a blank line.
QString removeTokenFromCall(const QString& body, const QString& relative)
{
    const QRegularExpression pattern(
        QStringLiteral("[ \\t]*%1(?=\\s|\\))").arg(tokenPattern(relative)));
    QString out = body;
    out.replace(pattern, QString());
    // A whole line that only held the token is now empty; drop it while
    // keeping the file's own line ending.
    const QString newline = lineEnding(out);
    out.replace(QRegularExpression(QStringLiteral("(?:\\r?\\n)[ \\t]*(?:\\r?\\n)")),
                newline);
    return out;
}

/// Replace tokens matching `oldRelative` (or anything under that directory
/// when `prefix` is true) with the matching token for `newRelative`.
QString replaceTokenInCall(const QString& body, const QString& oldRelative,
                           const QString& newRelative, bool* replaced)
{
    *replaced = false;
    const QString oldBare = escaped(oldRelative);
    const QString newToken = cmakeToken(newRelative);
    const QRegularExpression pattern(
        QStringLiteral("(?:(?:\"%1\"|%1))(?=\\s|\\))").arg(oldBare));
    auto match = pattern.match(body);
    if (match.hasMatch()) {
        *replaced = true;
        QString out = body;
        out.replace(pattern, newToken);
        return out;
    }
    // Directory rename: rewrite every entry below `oldRelative/`.
    const QRegularExpression under(
        QStringLiteral("(?:\"?%1/([^\\s\")]+)\"?)(?=\\s|\\))").arg(oldBare));
    QString out;
    qsizetype last = 0;
    auto it = under.globalMatch(body);
    while (it.hasNext()) {
        const auto m = it.next();
        *replaced = true;
        out += body.mid(last, m.capturedStart() - last);
        out += cmakeToken(newRelative + QLatin1Char('/') + m.captured(1));
        last = m.capturedEnd();
    }
    out += body.mid(last);
    return out;
}

/// Apply `editor` to every call body and return the rewritten text.
template <typename Editor>
QString transformCalls(const QString& text, Editor editor, bool* changed)
{
    QList<CallRange> calls = findCalls(text);
    QString out = text;
    // Work back to front so earlier offsets stay valid.
    for (qsizetype index = calls.size() - 1; index >= 0; --index) {
        const CallRange& range = calls.at(index);
        const QString body = out.mid(range.start, range.closeParen - range.start + 1);
        QString updated = editor(body);
        if (updated != body) {
            out.replace(range.start, body.size(), updated);
            *changed = true;
        }
    }
    return out;
}

}  // namespace

bool isCMakeSourceFile(const QString& path)
{
    static const QStringList suffixes = {
        QStringLiteral("c"),   QStringLiteral("cc"),  QStringLiteral("cpp"),
        QStringLiteral("cxx"), QStringLiteral("c++"), QStringLiteral("h"),
        QStringLiteral("hh"),  QStringLiteral("hpp"), QStringLiteral("hxx"),
        QStringLiteral("h++"), QStringLiteral("inl"), QStringLiteral("ipp"),
        QStringLiteral("tpp"), QStringLiteral("m"),   QStringLiteral("mm"),
        QStringLiteral("cu"),  QStringLiteral("cuh"), QStringLiteral("f"),
        QStringLiteral("f90"), QStringLiteral("f95"), QStringLiteral("s"),
        QStringLiteral("asm"),
    };
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}

bool addCMakeSource(const QString& projectDir, const QString& filePath,
                    QString* error)
{
    if (!isCMakeSourceFile(filePath)) {
        return false;
    }
    const QStringList candidates = candidateCMakeLists(projectDir, filePath);
    if (candidates.isEmpty()) {
        return false;
    }
    // Prefer add_executable, then add_library, then target_sources.
    const QStringList order = {QStringLiteral("add_executable"),
                               QStringLiteral("add_library"),
                               QStringLiteral("target_sources")};
    for (const QString& lists : candidates) {
        const QString relative =
            relativeToBase(QFileInfo(lists).absolutePath(), filePath);
        if (relative.isEmpty()) {
            continue;
        }
        QString text;
        if (!readText(lists, &text, error)) {
            return false;
        }
        const QList<CallRange> calls = findCalls(text);
        for (const QString& command : order) {
            for (const CallRange& range : calls) {
                if (range.command.compare(command, Qt::CaseInsensitive) != 0) {
                    continue;
                }
                const QString body =
                    text.mid(range.start, range.closeParen - range.start);
                const QRegularExpression existing(
                    QStringLiteral("(?<=[\\s(])(?:\"%1\"|%1)(?=\\s|\\))")
                        .arg(escaped(relative)));
                if (existing.match(body).hasMatch()) {
                    return false;  // already listed
                }
                const QString updated =
                    insertToken(text, range, cmakeToken(relative));
                return writeText(lists, updated, error);
            }
        }
    }
    return false;
}

bool removeCMakeSource(const QString& projectDir, const QString& path,
                       QString* error)
{
    const QStringList candidates = candidateCMakeLists(projectDir, path);
    bool anyChanged = false;
    for (const QString& lists : candidates) {
        const QString relative =
            relativeToBase(QFileInfo(lists).absolutePath(), path);
        if (relative.isEmpty()) {
            continue;
        }
        QString text;
        if (!readText(lists, &text, error)) {
            return false;
        }
        bool changed = false;
        const QString updated = transformCalls(
            text,
            [&relative](const QString& body) {
                // The call body includes "command(" at the front; a path token
                // can never be the command name, so removing from the whole
                // body is safe.
                QString out = removeTokenFromCall(body, relative);
                const QRegularExpression under(
                    QStringLiteral("\\s*\"?%1/[^\\s\")]+\"?(?=\\s|\\))")
                        .arg(escaped(relative)));
                out.replace(under, QString());
                return out;
            },
            &changed);
        if (changed) {
            if (!writeText(lists, updated, error)) {
                return false;
            }
            anyChanged = true;
        }
    }
    return anyChanged;
}

bool renameCMakeSource(const QString& projectDir, const QString& oldPath,
                       const QString& newPath, QString* error)
{
    if (relativeTo(projectDir, oldPath).isEmpty()
        || relativeTo(projectDir, newPath).isEmpty()) {
        return false;
    }
    const QStringList candidates = candidateCMakeLists(projectDir, oldPath);
    bool anyChanged = false;
    for (const QString& lists : candidates) {
        const QString base = QFileInfo(lists).absolutePath();
        const QString oldRelative = relativeToBase(base, oldPath);
        const QString newRelative = relativeToBase(base, newPath);
        if (oldRelative.isEmpty() || newRelative.isEmpty()) {
            continue;
        }
        QString text;
        if (!readText(lists, &text, error)) {
            return false;
        }
        bool changed = false;
        const QString updated = transformCalls(
            text,
            [&oldRelative, &newRelative](const QString& body) {
                bool replaced = false;
                QString out = replaceTokenInCall(body, oldRelative,
                                                  newRelative, &replaced);
                if (!replaced) {
                    return body;
                }
                return out;
            },
            &changed);
        if (changed) {
            if (!writeText(lists, updated, error)) {
                return false;
            }
            anyChanged = true;
        }
    }
    if (anyChanged) {
        return true;
    }
    // Nothing listed the old name: add the new file when it is a source.
    return addCMakeSource(projectDir, newPath, error);
}

}  // namespace LightCpp::Project
