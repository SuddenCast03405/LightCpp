#include "CoverageSummary.hpp"

#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>

namespace LightCpp::Plugin::TestCore {

using LightCpp::Plugin::CoverageReport;
using LightCpp::Plugin::FileCoverage;

CoverageReport mergeCoverageReports(const QList<CoverageReport>& reports)
{
    CoverageReport merged;
    QMap<QString, FileCoverage> files;
    QMap<QString, QSet<int>> uncovered;
    QString format;
    for (const CoverageReport& report : reports) {
        if (report.isEmpty()) {
            continue;
        }
        if (format.isEmpty()) {
            format = report.format;
        } else if (format != report.format) {
            format = QStringLiteral("merged");
        }
        for (const FileCoverage& file : report.files) {
            FileCoverage& target = files[file.path];
            if (target.path.isEmpty()) {
                target.path = file.path;
                uncovered[file.path] =
                    QSet<int>(file.uncoveredLines.begin(),
                              file.uncoveredLines.end());
            } else {
                QSet<int> intersection = uncovered.value(file.path);
                const QSet<int> incoming(file.uncoveredLines.begin(),
                                         file.uncoveredLines.end());
                for (auto it = intersection.begin();
                     it != intersection.end();) {
                    if (!incoming.contains(*it)) {
                        it = intersection.erase(it);
                    } else {
                        ++it;
                    }
                }
                uncovered[file.path] = intersection;
            }
            target.linesFound = std::max(target.linesFound, file.linesFound);
            target.linesHit = std::max(target.linesHit, file.linesHit);
            target.functionsFound =
                std::max(target.functionsFound, file.functionsFound);
            target.functionsHit =
                std::max(target.functionsHit, file.functionsHit);
            target.branchesFound =
                std::max(target.branchesFound, file.branchesFound);
            target.branchesHit = std::max(target.branchesHit, file.branchesHit);
        }
    }
    for (auto it = files.begin(); it != files.end(); ++it) {
        FileCoverage file = it.value();
        const QList<int> lines = uncovered.value(it.key()).values();
        file.uncoveredLines = lines;
        std::sort(file.uncoveredLines.begin(), file.uncoveredLines.end());
        merged.files.append(file);
        merged.totalLines += file.linesFound;
        merged.totalHit += file.linesHit;
        merged.totalFunctions += file.functionsFound;
        merged.totalFunctionsHit += file.functionsHit;
        merged.totalBranches += file.branchesFound;
        merged.totalBranchesHit += file.branchesHit;
    }
    merged.format = format;
    return merged;
}

CoverageDelta compareCoverage(const CoverageReport& before,
                              const CoverageReport& after)
{
    CoverageDelta delta;
    delta.linesPercentBefore = before.percent();
    delta.linesPercentAfter = after.percent();
    delta.linesDelta = after.totalHit - before.totalHit;
    delta.functionsDelta =
        after.totalFunctionsHit - before.totalFunctionsHit;
    delta.branchesDelta = after.totalBranchesHit - before.totalBranchesHit;
    return delta;
}

QString coverageSummaryText(const CoverageReport& report)
{
    if (report.isEmpty()) {
        return {};
    }
    const auto percent = [](int hit, int found) {
        return found == 0 ? 0.0
                          : 100.0 * static_cast<double>(hit) /
                                static_cast<double>(found);
    };
    QString text = QStringLiteral("lines %1% (%2/%3)")
                       .arg(QString::number(report.percent(), 'f', 1))
                       .arg(report.totalHit)
                       .arg(report.totalLines);
    if (report.totalFunctions > 0) {
        text += QStringLiteral(", functions %1% (%2/%3)")
                    .arg(QString::number(percent(report.totalFunctionsHit,
                                                 report.totalFunctions),
                                         'f', 1))
                    .arg(report.totalFunctionsHit)
                    .arg(report.totalFunctions);
    }
    if (report.totalBranches > 0) {
        text += QStringLiteral(", branches %1% (%2/%3)")
                    .arg(QString::number(percent(report.totalBranchesHit,
                                                 report.totalBranches),
                                         'f', 1))
                    .arg(report.totalBranchesHit)
                    .arg(report.totalBranches);
    }
    return text;
}

}  // namespace LightCpp::Plugin::TestCore
