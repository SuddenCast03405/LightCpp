#include "LightCpp/App/ProjectFileFilters.hpp"

#include <QCoreApplication>

namespace LightCpp::App {

QString projectFileDialogFilter(const QStringList& backendFilters)
{
    QStringList filters = backendFilters;
    filters.removeDuplicates();
    if (filters.isEmpty()) {
        return QCoreApplication::translate("MainWindow", "All files (*)");
    }

    // One combined entry lists every descriptor, so Open Project can show a
    // single "Projects" choice. The individual backend entries stay below it
    // for users who know which format they want.
    QStringList patterns;
    for (const QString& filter : filters) {
        const qsizetype open = filter.lastIndexOf(QLatin1Char('('));
        const qsizetype close = filter.lastIndexOf(QLatin1Char(')'));
        if (open >= 0 && close > open) {
            patterns.append(
                filter.mid(open + 1, close - open - 1).split(QLatin1Char(' ')));
        }
    }
    patterns.removeAll(QString());

    QStringList entries;
    if (!patterns.isEmpty()) {
        entries.append(QCoreApplication::translate("MainWindow", "Projects (%1)")
                           .arg(patterns.join(QLatin1Char(' '))));
    }
    entries.append(filters);
    entries.append(QCoreApplication::translate("MainWindow", "All files (*)"));
    return entries.join(QStringLiteral(";;"));
}

QString unrecognisedProjectMessage(const QString& fileName,
                                   const QStringList& backendFilters)
{
    QStringList supported = backendFilters;
    supported.removeDuplicates();
    QString message = QCoreApplication::translate(
                          "MainWindow", "Unrecognised project file: %1")
                          .arg(fileName);
    if (supported.isEmpty()) {
        message += QCoreApplication::translate(
            "MainWindow",
            "\n\nNo installed plugin can open this format.\n"
            "Enable a project plugin in the Plugins panel.");
    } else {
        message += QCoreApplication::translate(
                       "MainWindow",
                       "\n\nNo installed plugin can open this format.\n"
                       "Supported project files: %1.")
                       .arg(supported.join(QStringLiteral(", ")));
    }
    return message;
}

}  // namespace LightCpp::App
