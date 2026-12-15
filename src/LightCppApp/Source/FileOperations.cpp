// FileOperations — implementation of the shared file/folder operations.

#include "LightCpp/App/FileOperations.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringList>

namespace LightCpp::App::FileOperations {
namespace {

bool fail(QString* error, const QString& message)
{
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

/// Device names Windows reserves in every directory, with or without an
/// extension ("NUL.txt" is the null device too).
bool isReservedDeviceName(const QString& name)
{
    const QString stem = name.section(QLatin1Char('.'), 0, 0).trimmed().toUpper();
    static const QSet<QString> reserved = {
        QStringLiteral("CON"),  QStringLiteral("PRN"),  QStringLiteral("AUX"),
        QStringLiteral("NUL"),  QStringLiteral("COM1"), QStringLiteral("COM2"),
        QStringLiteral("COM3"), QStringLiteral("COM4"), QStringLiteral("COM5"),
        QStringLiteral("COM6"), QStringLiteral("COM7"), QStringLiteral("COM8"),
        QStringLiteral("COM9"), QStringLiteral("LPT1"), QStringLiteral("LPT2"),
        QStringLiteral("LPT3"), QStringLiteral("LPT4"), QStringLiteral("LPT5"),
        QStringLiteral("LPT6"), QStringLiteral("LPT7"), QStringLiteral("LPT8"),
        QStringLiteral("LPT9"),
    };
    return reserved.contains(stem);
}

}  // namespace

NameCheck checkName(const QString& name)
{
    if (name.trimmed().isEmpty()) {
        return NameCheck::Empty;
    }
    if (name == QLatin1String(".") || name == QLatin1String("..")) {
        return NameCheck::ReservedName;
    }
    if (name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))) {
        return NameCheck::Separator;
    }
    if (isReservedDeviceName(name)) {
        return NameCheck::ReservedName;
    }
    // Characters Windows refuses; the others are legal on every platform.
    static const QString forbidden = QStringLiteral("<>:\"|?*");
    for (const QChar ch : name) {
        if (ch.unicode() < 0x20 || forbidden.contains(ch)) {
            return NameCheck::InvalidCharacter;
        }
    }
    // Windows drops trailing dots and spaces, which would make the entry
    // appear under a different name than the one typed.
    if (name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))) {
        return NameCheck::InvalidCharacter;
    }
    return NameCheck::Ok;
}

QString describeNameCheck(NameCheck check)
{
    switch (check) {
    case NameCheck::Ok:
        return {};
    case NameCheck::Empty:
        return QStringLiteral("the name is empty");
    case NameCheck::InvalidCharacter:
        return QStringLiteral(
            "the name contains a character that is not allowed in a file name");
    case NameCheck::ReservedName:
        return QStringLiteral("the name is reserved by the operating system");
    case NameCheck::Separator:
        return QStringLiteral("the name contains a path separator");
    }
    return {};
}

bool joinChildPath(const QString& directory, const QString& name,
                   QString* path, QString* error)
{
    if (directory.isEmpty()) {
        return fail(error, QStringLiteral("no folder was given"));
    }
    const NameCheck check = checkName(name);
    if (check != NameCheck::Ok) {
        return fail(error, describeNameCheck(check));
    }
    if (path != nullptr) {
        *path = QDir(directory).absoluteFilePath(name);
    }
    return true;
}

bool createFile(const QString& directory, const QString& name,
                QString* path, QString* error)
{
    QString target;
    if (!joinChildPath(directory, name, &target, error)) {
        return false;
    }
    if (!QFileInfo(directory).isDir()) {
        return fail(error, QStringLiteral("the folder does not exist"));
    }
    if (QFileInfo::exists(target)) {
        return fail(error, QStringLiteral("something with that name already exists"));
    }
    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        return fail(error, file.errorString());
    }
    file.close();
    if (path != nullptr) {
        *path = target;
    }
    return true;
}

bool createDirectory(const QString& directory, const QString& name,
                     QString* path, QString* error)
{
    QString target;
    if (!joinChildPath(directory, name, &target, error)) {
        return false;
    }
    if (!QFileInfo(directory).isDir()) {
        return fail(error, QStringLiteral("the folder does not exist"));
    }
    if (QFileInfo::exists(target)) {
        return fail(error, QStringLiteral("something with that name already exists"));
    }
    if (!QDir(directory).mkdir(name)) {
        return fail(error, QStringLiteral("the folder could not be created"));
    }
    if (path != nullptr) {
        *path = target;
    }
    return true;
}

bool rename(const QString& path, const QString& newName, QString* newPath,
            QString* error)
{
    const QFileInfo info(path);
    if (!info.exists()) {
        return fail(error, QStringLiteral("the entry does not exist"));
    }
    const NameCheck check = checkName(newName);
    if (check != NameCheck::Ok) {
        return fail(error, describeNameCheck(check));
    }
    if (newName == info.fileName()) {
        if (newPath != nullptr) {
            *newPath = info.absoluteFilePath();
        }
        return true;
    }
    const QString target = info.dir().absoluteFilePath(newName);
    if (QFileInfo::exists(target)) {
        return fail(error, QStringLiteral("something with that name already exists"));
    }
    if (!QFile::rename(info.absoluteFilePath(), target)) {
        return fail(error, QStringLiteral("the entry could not be renamed"));
    }
    if (newPath != nullptr) {
        *newPath = target;
    }
    return true;
}

namespace {

/// The freedesktop.org trash directory a user's files land in on Linux/Unix:
/// $XDG_DATA_HOME/Trash (default ~/.local/share/Trash). Empty on platforms
/// whose trash is not the freedesktop one — the caller only uses it to find
/// out where the entry went after a successful move.
QString freedesktopTrashRoot()
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    if (dataHome.isEmpty()) {
        const QString home = QDir::homePath();
        if (home.isEmpty()) {
            return {};
        }
        dataHome = QDir(home).filePath(QStringLiteral(".local/share"));
    }
    return QDir(dataHome).filePath(QStringLiteral("Trash"));
#else
    return {};
#endif
}

}  // namespace

bool moveToTrash(const QString& path, QString* error)
{
    if (path.isEmpty()) {
        return fail(error, QStringLiteral("nothing was selected"));
    }
    const QFileInfo info(path);
    if (!info.exists()) {
        return fail(error, QStringLiteral("the entry does not exist"));
    }
    // Qt's QFile::moveToTrash() on Unix assumes the freedesktop trash
    // directory already exists: when $XDG_DATA_HOME/Trash is missing the
    // rename fails with "Bad file descriptor" even on a writable home. Create
    // the trash root first — the same directories the desktop environment
    // would have created — so deleting works on a fresh account too.
    const QString trashRoot = freedesktopTrashRoot();
    if (!trashRoot.isEmpty() && !QFileInfo::exists(trashRoot)) {
        QDir().mkpath(trashRoot);
        QFile::setPermissions(trashRoot,
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                  QFileDevice::ExeOwner);
    }
    QFile file(path);
    if (!file.moveToTrash()) {
        // Never fall back to an unrecoverable delete: the caller reports the
        // failure and the entry stays where it was.
        return fail(error,
                    QStringLiteral("the entry could not be moved to the trash "
                                   "(%1)")
                        .arg(file.errorString()));
    }
    return true;
}

}  // namespace LightCpp::App::FileOperations
