#include "QtSupport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QXmlStreamReader>

namespace LightCpp::Plugins::Qt {

namespace {

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QStringList versionFromPath(const QString& binDir)
{
    static const QRegularExpression versionRe(
        QStringLiteral("(\\d+\\.\\d+\\.\\d+)"));
    const auto match = versionRe.match(binDir);
    return match.hasMatch() ? QStringList{match.captured(1)} : QStringList{};
}

QtKit kitFromBinDir(const QString& binDir)
{
    QtKit kit;
    const QDir dir(binDir);
#ifdef Q_OS_WIN
    const QString suffix = QStringLiteral(".exe");
#else
    const QString suffix;
#endif
    const auto tool = [&dir, &suffix](const QString& name) {
        for (const QString& candidate :
             {name + suffix, name + QStringLiteral("6") + suffix,
              name + QStringLiteral("-qt6") + suffix}) {
            const QString path = dir.filePath(candidate);
            if (QFileInfo(path).isExecutable()) {
                return path;
            }
        }
        return QString();
    };
    kit.qmake = tool(QStringLiteral("qmake"));
    kit.moc = tool(QStringLiteral("moc"));
    kit.uic = tool(QStringLiteral("uic"));
    kit.rcc = tool(QStringLiteral("rcc"));
    kit.designer = tool(QStringLiteral("designer"));
    if (kit.qmake.isEmpty()) {
        return {};
    }
    kit.binDir = dir.absolutePath();
    const QStringList versions = versionFromPath(kit.binDir);
    kit.version = versions.value(0);
    return kit;
}

QStringList candidateBinDirs()
{
    QStringList dirs;
    const QString qmake = QStandardPaths::findExecutable(QStringLiteral("qmake"));
    const QString qmake6 = QStandardPaths::findExecutable(QStringLiteral("qmake6"));
    for (const QString& path : {qmake, qmake6}) {
        if (!path.isEmpty()) {
            dirs.append(QFileInfo(path).absolutePath());
        }
    }
    for (const QString& root : {QStringLiteral("/usr/lib/qt6/bin"),
                                QStringLiteral("/usr/lib/qt5/bin"),
                                QStringLiteral("/usr/lib/x86_64-linux-gnu/qt6/bin"),
                                QStringLiteral("/usr/lib/x86_64-linux-gnu/qt5/bin"),
                                QStringLiteral("/opt/homebrew/opt/qt/bin"),
                                QStringLiteral("/usr/local/opt/qt/bin")}) {
        dirs.append(root);
    }
    for (const QString& root : {QStringLiteral("/opt/Qt"),
                                QStringLiteral("/opt/qt"),
                                QStringLiteral("C:/Qt")}) {
        const QDir base(root);
        for (const QString& version :
             base.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            for (const QString& compiler :
                 {QStringLiteral("gcc_64/bin"), QStringLiteral("msvc2019_64/bin"),
                  QStringLiteral("msvc2022_64/bin"), QStringLiteral("clang_64/bin"),
                  QStringLiteral("mingw_64/bin")}) {
                dirs.append(base.filePath(version + QLatin1Char('/') + compiler));
            }
        }
    }
    return dirs;
}

}  // namespace

QList<QtKit> discoverQtKits()
{
    QList<QtKit> kits;
    QStringList seen;
    for (const QString& dir : candidateBinDirs()) {
        const QtKit kit = kitFromBinDir(dir);
        if (kit.qmake.isEmpty() || seen.contains(kit.binDir)) {
            continue;
        }
        seen.append(kit.binDir);
        kits.append(kit);
    }
    return kits;
}

QtKit kitForQmake(const QString& qmakePath)
{
    if (qmakePath.isEmpty()) {
        return {};
    }
    return kitFromBinDir(QFileInfo(qmakePath).absolutePath());
}

QList<QtGeneratedInput> generatedInputs(const QString& proPath)
{
    QList<QtGeneratedInput> inputs;
    const QString projectDir = QFileInfo(proPath).absolutePath();
    const QString text = readText(proPath);

    QStringList forms;
    QStringList resources;
    QStringList headers;
    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("FORMS"))) {
            static const QRegularExpression fileRe(
                QStringLiteral("([^\\s=+\\\\]+\\.[A-Za-z0-9]+)"));
            auto it = fileRe.globalMatch(line.section(QLatin1Char('='), 1));
            while (it.hasNext()) {
                forms.append(it.next().captured(1));
            }
        } else if (line.startsWith(QLatin1String("RESOURCES"))) {
            static const QRegularExpression fileRe(
                QStringLiteral("([^\\s=+\\\\]+\\.[A-Za-z0-9]+)"));
            auto it = fileRe.globalMatch(line.section(QLatin1Char('='), 1));
            while (it.hasNext()) {
                resources.append(it.next().captured(1));
            }
        } else if (line.startsWith(QLatin1String("HEADERS"))) {
            static const QRegularExpression fileRe(
                QStringLiteral("([^\\s=+\\\\]+\\.[A-Za-z0-9]+)"));
            auto it = fileRe.globalMatch(line.section(QLatin1Char('='), 1));
            while (it.hasNext()) {
                headers.append(it.next().captured(1));
            }
        }
    }

    const auto stem = [](const QString& file) {
        return QFileInfo(file).completeBaseName();
    };
    for (const QString& form : forms) {
        QtGeneratedInput input;
        input.tool = QStringLiteral("uic");
        input.source = QDir(projectDir).filePath(form);
        input.output = QStringLiteral("ui_%1.h").arg(stem(form));
        inputs.append(input);
    }
    for (const QString& resource : resources) {
        QtGeneratedInput input;
        input.tool = QStringLiteral("rcc");
        input.source = QDir(projectDir).filePath(resource);
        input.output = QStringLiteral("qrc_%1.cpp").arg(stem(resource));
        inputs.append(input);
    }
    for (const QString& header : headers) {
        const QString path = QDir(projectDir).filePath(header);
        if (!readText(path).contains(QLatin1String("Q_OBJECT"))) {
            continue;
        }
        QtGeneratedInput input;
        input.tool = QStringLiteral("moc");
        input.source = path;
        input.output = QStringLiteral("moc_%1.cpp").arg(stem(header));
        inputs.append(input);
    }
    return inputs;
}

QList<QrcResource> readQrc(const QString& qrcPath)
{
    QList<QrcResource> resources;
    QFile file(qrcPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return resources;
    }
    QXmlStreamReader xml(&file);
    QString prefix;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("qresource")) {
            prefix = xml.attributes().value(QStringLiteral("prefix")).toString();
        } else if (xml.isStartElement() && xml.name() == QLatin1String("file")) {
            QrcResource resource;
            resource.prefix = prefix;
            resource.alias =
                xml.attributes().value(QStringLiteral("alias")).toString();
            resource.file = xml.readElementText();
            resources.append(resource);
        }
    }
    return resources;
}

}  // namespace LightCpp::Plugins::Qt
