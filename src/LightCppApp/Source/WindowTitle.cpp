// WindowTitle — implementation of the title-bar rules.

#include "LightCpp/App/WindowTitle.hpp"

#include <QDir>
#include <QFileInfo>

namespace LightCpp::App::WindowTitle {

QString compose(const QString& fileName, const QString& projectName,
                bool belongsToProject, bool isSavedFile,
                const QString& ideName, const QString& suffix)
{
    QString base;
    if (fileName.isEmpty()) {
        // No file tab: the start page shows only the IDE; an open project
        // with no active file still names where the user is.
        base = projectName.isEmpty()
                   ? ideName
                   : QStringLiteral("%1 - %2").arg(projectName, ideName);
    } else if (!isSavedFile || projectName.isEmpty() || !belongsToProject) {
        base = QStringLiteral("%1 - %2").arg(fileName, ideName);
    } else {
        base = QStringLiteral("%1 - %2 - %3").arg(fileName, projectName, ideName);
    }
    if (suffix.isEmpty()) {
        return base;
    }
    return QStringLiteral("%1 \u2014 %2").arg(base, suffix);
}

bool isInsideProject(const QString& filePath, const QString& projectRoot)
{
    if (filePath.isEmpty() || projectRoot.isEmpty()) {
        return false;
    }
    const QString root = QDir::cleanPath(QDir(projectRoot).absolutePath());
    const QString file = QDir::cleanPath(QDir(filePath).absolutePath());
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    if (file.compare(root, cs) == 0) {
        return true;
    }
    const QString prefix = root.endsWith(QLatin1Char('/'))
                               ? root
                               : root + QLatin1Char('/');
    return file.startsWith(prefix, cs);
}

}  // namespace LightCpp::App::WindowTitle
