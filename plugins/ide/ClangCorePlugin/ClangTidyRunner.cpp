#include "ClangTidyRunner.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

namespace LightCpp::Plugin::ClangCore {

namespace {

/// `path:line:col: warning: message [check-name]`
/// The path is greedy: a Windows path contains a colon after the drive letter.
const QRegularExpression& diagnosticLine()
{
    static const QRegularExpression re(QStringLiteral(
        "^(.*):(\\d+):(\\d+):\\s*(error|warning|note):\\s*(.*)$"));
    return re;
}

/// `note: fix-it:"path":{1:2-1:5}:"replacement"`
const QRegularExpression& fixItLine()
{
    static const QRegularExpression re(QStringLiteral(
        "fix-it:\"(.*)\":\\{(\\d+):(\\d+)-(\\d+):(\\d+)\\}:\\s*\"(.*)\"\\s*$"));
    return re;
}

/// `[check-name]` at the end of a diagnostic message.
const QRegularExpression& checkSuffix()
{
    static const QRegularExpression re(
        QStringLiteral("\\s*\\[([A-Za-z0-9_.\\-]+)\\]\\s*$"));
    return re;
}

QString stripCheckName(QString* message)
{
    if (message == nullptr) {
        return {};
    }
    const auto match = checkSuffix().match(*message);
    if (!match.hasMatch()) {
        return {};
    }
    const QString check = match.captured(1);
    message->chop(match.capturedLength());
    *message = message->trimmed();
    return check;
}

/// Byte offset of a 1-based (line, column) pair, or -1 when out of range.
int offsetOf(const QString& text, int line, int column)
{
    if (line < 1 || column < 1) {
        return -1;
    }
    int currentLine = 1;
    int index = 0;
    while (index < text.size() && currentLine < line) {
        if (text.at(index) == QLatin1Char('\n')) {
            ++currentLine;
        }
        ++index;
    }
    if (currentLine != line) {
        return -1;
    }
    const int offset = index + column - 1;
    return offset <= text.size() ? offset : -1;
}

}  // namespace

QString ClangTidyRunner::resolveProgram(const QString& toolPath)
{
    if (!toolPath.isEmpty()) {
        return toolPath;
    }
    const QString onPath =
        QStandardPaths::findExecutable(QStringLiteral("clang-tidy"));
    if (!onPath.isEmpty()) {
        return onPath;
    }
    return QStandardPaths::findExecutable(QStringLiteral("clang-tidy.exe"));
}

bool ClangTidyRunner::isAvailable(const TidyOptions& options)
{
    const QString program = resolveProgram(options.toolPath);
    if (program.isEmpty()) {
        return false;
    }
    const QFileInfo info(program);
    return info.exists() && info.isExecutable();
}

FormatCommand ClangTidyRunner::commandFor(
    const QString& filePath, const TidyOptions& options,
    const QString& compileDatabaseDirectory)
{
    FormatCommand command;
    command.program = resolveProgram(options.toolPath);
    if (command.program.isEmpty() || filePath.isEmpty()) {
        return command;
    }
    if (options.useCompileDatabase && !compileDatabaseDirectory.isEmpty()) {
        command.arguments << QStringLiteral("-p") << compileDatabaseDirectory;
    }
    if (!options.checks.isEmpty()) {
        command.arguments << QStringLiteral("--checks=") + options.checks;
    }
    if (!options.headerFilter.isEmpty()) {
        command.arguments << QStringLiteral("--header-filter=")
                                 + options.headerFilter;
    }
    if (options.fix) {
        command.arguments << (options.applyErrors
                                  ? QStringLiteral("--fix-errors")
                                  : QStringLiteral("--fix"));
    }
    // No ANSI escapes in the captured output; the parser reads the plain
    // text and colour would only add noise to the log.
    command.arguments << QStringLiteral("--use-color=false");
    command.arguments << QStringLiteral("--quiet");
    command.arguments << QStringLiteral("--") << filePath;
    return command;
}

TidyResult ClangTidyRunner::parse(const QString& output)
{
    TidyResult result;
    for (const QString& raw : output.split(QLatin1Char('\n'))) {
        QString line = raw;
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }
        if (line.trimmed().isEmpty()) {
            continue;
        }
        const auto fix = fixItLine().match(line);
        if (fix.hasMatch()) {
            TidyFixIt fixIt;
            fixIt.file = fix.captured(1);
            fixIt.line = fix.captured(2).toInt();
            fixIt.column = fix.captured(3).toInt();
            fixIt.endLine = fix.captured(4).toInt();
            fixIt.endColumn = fix.captured(5).toInt();
            fixIt.replacement = fix.captured(6);
            result.fixIts.append(fixIt);
            continue;
        }
        const auto diagnostic = diagnosticLine().match(line);
        if (!diagnostic.hasMatch()) {
            result.rawLines.append(line);
            continue;
        }
        TidyDiagnostic entry;
        entry.file = diagnostic.captured(1);
        entry.line = diagnostic.captured(2).toInt();
        entry.column = diagnostic.captured(3).toInt();
        entry.severity = diagnostic.captured(4);
        entry.message = diagnostic.captured(5);
        entry.check = stripCheckName(&entry.message);
        result.diagnostics.append(entry);
    }
    return result;
}

QString ClangTidyRunner::applyFixIts(const QString& text,
                                     const QString& filePath,
                                     const QList<TidyFixIt>& fixIts)
{
    if (text.isEmpty() || fixIts.isEmpty()) {
        return text;
    }
    const QString wanted = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    struct Applied {
        int start = 0;
        int end = 0;
        QString replacement;
    };
    QList<Applied> applied;
    for (const TidyFixIt& fixIt : fixIts) {
        const QString fixFile =
            QDir::cleanPath(QFileInfo(fixIt.file).absoluteFilePath());
        if (fixFile != wanted) {
            continue;
        }
        const int start = offsetOf(text, fixIt.line, fixIt.column);
        const int end = offsetOf(text, fixIt.endLine, fixIt.endColumn);
        if (start < 0 || end < start) {
            continue;
        }
        applied.append({start, end, fixIt.replacement});
    }
    if (applied.isEmpty()) {
        return text;
    }
    // Back-to-front: a replacement never moves the offsets of the fixes that
    // still have to be applied. Overlaps are dropped (the later fix wins,
    // which is the one clang-tidy printed first after its own sorting).
    std::sort(applied.begin(), applied.end(),
              [](const Applied& a, const Applied& b) {
                  return a.start > b.start;
              });
    QString result = text;
    int lastStart = result.size() + 1;
    for (const Applied& fix : applied) {
        if (fix.end > lastStart) {
            continue;  // overlaps an already applied fix
        }
        result.replace(fix.start, fix.end - fix.start, fix.replacement);
        lastStart = fix.start;
    }
    return result;
}

QString ClangTidyRunner::checksForProfile(const QString& profile)
{
    const QString name = profile.trimmed().toLower();
    if (name == QLatin1String("default")) {
        return {};
    }
    if (name == QLatin1String("bugprone")) {
        return QStringLiteral("bugprone-*");
    }
    if (name == QLatin1String("modernize")) {
        return QStringLiteral("modernize-*,-modernize-use-trailing-return-type");
    }
    if (name == QLatin1String("readability")) {
        return QStringLiteral("readability-*,-readability-magic-numbers");
    }
    if (name == QLatin1String("performance")) {
        return QStringLiteral("performance-*");
    }
    if (name == QLatin1String("all")) {
        return QStringLiteral("*,-fuchsia-*,-llvmlibc-*,-altera-*");
    }
    return {};
}

}  // namespace LightCpp::Plugin::ClangCore
