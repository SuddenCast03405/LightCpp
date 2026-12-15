// WindowTitle — implementation of the title-bar rules.

#include "LightCpp/App/WindowTitle.hpp"

#include <QDir>
#include <QFileInfo>

namespace LightCpp::App::WindowTitle {

QString compose(const QString& fileName, const QString& projectName,
                bool belongsToProject, bool isSavedFile,
                const QString& ideName)
{
    if (fileName.isEmpty()) {
        // The start page (or nothing at all): no file part, and never a
        // project name — it is not a project file.
        return ideName;
    }
    if (!isSavedFile || projectName.isEmpty() || !belongsToProject) {
        return QStringLiteral("%1 - %2").arg(fileName, ideName);
    }
    return QStringLiteral("%1 - %2 - %3").arg(fileName, projectName, ideName);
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
