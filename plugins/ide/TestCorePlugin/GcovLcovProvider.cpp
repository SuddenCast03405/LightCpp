#include "GcovLcovProvider.hpp"

#include <QHash>
#include <QSet>
#include <QRegularExpression>

#include <algorithm>

namespace LightCpp::Plugin::TestCore {

namespace {

/// DA:<line>,<count>[,<checksum>]
const QRegularExpression& daRecord()
{
    static const QRegularExpression re(QStringLiteral("^DA:(\\d+),(\\d+)"));
    return re;
}

/// FN:<line>,<name> and FNDA:<count>,<name>
const QRegularExpression& fnRecord()
{
    static const QRegularExpression re(QStringLiteral("^FN:(\\d+),(.+)$"));
    return re;
}

const QRegularExpression& fndaRecord()
{
    static const QRegularExpression re(QStringLiteral("^FNDA:(\\d+),(.+)$"));
    return re;
}

/// BRDA:<line>,<block>,<branch>,<taken|->
const QRegularExpression& brdaRecord()
{
    static const QRegularExpression re(
        QStringLiteral("^BRDA:(\\d+),(\\d+),(\\d+),(\\S+)$"));
    return re;
}

/// gcov text: "function foo called 5 returned 100% blocks executed 80%"
const QRegularExpression& gcovFunction()
{
    static const QRegularExpression re(
        QStringLiteral("^function\\s+(.+?)\\s+called\\s+(\\d+)"));
    return re;
}

/// One gcov text line: "<count>:<line>:<source>".
///
/// The count column is right-aligned and may be "-" (not code), "#####" or
/// "=====" (never executed), or a number possibly followed by "*".
const QRegularExpression& gcovLine()
{
    static const QRegularExpression re(QStringLiteral("^\\s*([^:]*?)\\s*:\\s*(\\d+):(.*)$"));
    return re;
}

/// Bookkeeping for one file while it is being read.
struct Accumulator {
    FileCoverage file;
    QHash<int, bool> seen;  // line -> executed, so two records merge cleanly
    QHash<QString, bool> functions;  // name -> called at least once
    QSet<QString> branches;          // "line,block,branch"
    QSet<QString> branchesHit;

    void addLine(int line, bool executed)
    {
        if (line <= 0) {
            return;
        }
        if (seen.contains(line)) {
            if (executed && !seen.value(line)) {
                seen[line] = true;
                ++file.linesHit;
                file.uncoveredLines.removeAll(line);
            }
            return;
        }
        seen.insert(line, executed);
        ++file.linesFound;
        if (executed) {
            ++file.linesHit;
        } else {
            file.uncoveredLines.append(line);
        }
    }

    void addBranch(int line, int block, int branch, bool taken)
    {
        const QString key = QStringLiteral("%1,%2,%3")
                                .arg(line)
                                .arg(block)
                                .arg(branch);
        branches.insert(key);
        if (taken) {
            branchesHit.insert(key);
        }
    }

    FileCoverage finish()
    {
        std::sort(file.uncoveredLines.begin(), file.uncoveredLines.end());
        file.functionsFound = functions.size();
        for (auto it = functions.constBegin(); it != functions.constEnd(); ++it) {
            if (it.value()) {
                ++file.functionsHit;
            }
        }
        file.branchesFound = branches.size();
        file.branchesHit = branchesHit.size();
        return file;
    }
};

}  // namespace

QString GcovLcovProvider::id() const
{
    return QStringLiteral("gcov-lcov");
}

QStringList GcovLcovProvider::formats() const
{
    return {QStringLiteral("lcov"), QStringLiteral("gcov")};
}

bool GcovLcovProvider::canParse(const QString& text) const
{
    if (text.isEmpty()) {
        return false;
    }
    if (text.contains(QLatin1String("end_of_record")) ||
        text.contains(QLatin1String("SF:"))) {
        return true;
    }
    // A gcov file names its source on the line-0 record; the count column of
    // every other line starts with a digit, '-' or '#'. The colon and the
    // line number are padded with spaces, so the check is a pattern.
    static const QRegularExpression sourceRecord(
        QStringLiteral(":\\s*0:Source:"));
    return text.contains(QLatin1String("end_of_record")) ||
           text.contains(QLatin1String("SF:")) ||
           sourceRecord.match(text).hasMatch();
}

CoverageReport GcovLcovProvider::parse(const QString& text) const
{
    CoverageReport report;
    QHash<QString, Accumulator> byFile;

    const bool lcov = text.contains(QLatin1String("end_of_record")) ||
                      text.contains(QLatin1String("\nSF:")) ||
                      text.startsWith(QLatin1String("SF:"));
    QString currentFile;

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) {
            continue;
        }

        if (lcov) {
            if (line.startsWith(QLatin1String("SF:"))) {
                currentFile = line.mid(3).trimmed();
                if (!byFile.contains(currentFile)) {
                    Accumulator accumulator;
                    accumulator.file.path = currentFile;
                    byFile.insert(currentFile, accumulator);
                }
                continue;
            }
            if (line == QLatin1String("end_of_record")) {
                currentFile.clear();
                continue;
            }
            if (currentFile.isEmpty()) {
                continue;
            }
            const auto match = daRecord().match(line);
            if (match.hasMatch()) {
                const int number = match.captured(1).toInt();
                const int count = match.captured(2).toInt();
                // lcov writes "DA:0,0" as a per-file marker in some tools;
                // line 0 is not a line of source.
                byFile[currentFile].addLine(number, count > 0);
                continue;
            }
            if (const auto fn = fnRecord().match(line); fn.hasMatch()) {
                byFile[currentFile].functions.insert(fn.captured(2), false);
                continue;
            }
            if (const auto fnda = fndaRecord().match(line); fnda.hasMatch()) {
                Accumulator& accumulator = byFile[currentFile];
                const bool called = fnda.captured(1).toInt() > 0;
                accumulator.functions[fnda.captured(2)] =
                    accumulator.functions.value(fnda.captured(2), false)
                    || called;
                continue;
            }
            if (const auto brda = brdaRecord().match(line); brda.hasMatch()) {
                const QString taken = brda.captured(4);
                byFile[currentFile].addBranch(
                    brda.captured(1).toInt(), brda.captured(2).toInt(),
                    brda.captured(3).toInt(),
                    taken != QLatin1String("-") && taken.toInt() > 0);
                continue;
            }
            continue;
        }

        // --- gcov text ------------------------------------------------------
        const auto match = gcovLine().match(raw);
        if (!match.hasMatch()) {
            continue;
        }
        const QString count = match.captured(1).trimmed();
        const int number = match.captured(2).toInt();
        const QString source = match.captured(3);
        if (const auto fn = gcovFunction().match(source); fn.hasMatch()) {
            if (!currentFile.isEmpty()) {
                byFile[currentFile].functions.insert(
                    fn.captured(1).trimmed(), fn.captured(2).toInt() > 0);
            }
            continue;
        }
        if (number == 0 && source.startsWith(QLatin1String("Source:"))) {
            currentFile = source.mid(7).trimmed();
            if (!byFile.contains(currentFile)) {
                Accumulator accumulator;
                accumulator.file.path = currentFile;
                byFile.insert(currentFile, accumulator);
            }
            continue;
        }
        if (currentFile.isEmpty() || number == 0) {
            continue;
        }
        // "-" is a comment or a brace: not an executable line, so it counts
        // for neither side of the percentage.
        if (count == QLatin1String("-")) {
            continue;
        }
        const bool executed = count != QLatin1String("#####") &&
                              count != QLatin1String("=====") && !count.isEmpty();
        byFile[currentFile].addLine(number, executed);
    }

    if (byFile.isEmpty()) {
        return report;
    }

    report.format = lcov ? QStringLiteral("lcov") : QStringLiteral("gcov");
    for (auto it = byFile.constBegin(); it != byFile.constEnd(); ++it) {
        const FileCoverage file = byFile.value(it.key()).finish();
        if (file.linesFound == 0) {
            continue;
        }
        report.files.append(file);
        report.totalLines += file.linesFound;
        report.totalHit += file.linesHit;
        report.totalFunctions += file.functionsFound;
        report.totalFunctionsHit += file.functionsHit;
        report.totalBranches += file.branchesFound;
        report.totalBranchesHit += file.branchesHit;
    }
    // Stable order: the report is shown as a list, and a hash's order would
    // change between runs.
    std::sort(report.files.begin(), report.files.end(),
              [](const FileCoverage& a, const FileCoverage& b) {
                  return a.path < b.path;
              });
    return report;
}

}  // namespace LightCpp::Plugin::TestCore
