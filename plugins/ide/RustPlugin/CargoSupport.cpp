#include "CargoSupport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace LightCpp::Plugins::Rust {

namespace {

QString readText(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QString unquote(const QString& value)
{
    QString text = value.trimmed();
    if (text.size() >= 2
        && ((text.startsWith(QLatin1Char('"'))
             && text.endsWith(QLatin1Char('"')))
            || (text.startsWith(QLatin1Char('\''))
                && text.endsWith(QLatin1Char('\''))))) {
        text = text.mid(1, text.size() - 2);
    }
    return text;
}

QStringList parseStringArray(const QString& value)
{
    QStringList out;
    static const QRegularExpression itemRe(QStringLiteral("\"([^\"]+)\""));
    auto it = itemRe.globalMatch(value);
    while (it.hasNext()) {
        out.append(it.next().captured(1));
    }
    return out;
}

}  // namespace

CargoWorkspace readCargoWorkspace(const QString& manifestPath)
{
    CargoWorkspace workspace;
    workspace.root = QFileInfo(manifestPath).absolutePath();
    const QString text = readText(manifestPath);
    QString section;
    bool inMembers = false;
    QString membersText;
    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            section = line.mid(1, line.size() - 2).trimmed();
            inMembers = false;
            continue;
        }
        if (section == QLatin1String("workspace")) {
            workspace.virtualWorkspace = true;
            if (line.startsWith(QLatin1String("members"))) {
                inMembers = !line.contains(QLatin1Char(']'));
                membersText = line;
                if (!inMembers) {
                    workspace.members = parseStringArray(membersText);
                }
                continue;
            }
            if (inMembers) {
                membersText += QLatin1Char('\n') + line;
                if (line.contains(QLatin1Char(']'))) {
                    workspace.members = parseStringArray(membersText);
                    inMembers = false;
                }
                continue;
            }
            if (line.startsWith(QLatin1String("default-members"))) {
                workspace.defaultMembers = parseStringArray(line);
            }
        } else if (section == QLatin1String("package")) {
            workspace.virtualWorkspace = false;
            if (line.startsWith(QLatin1String("name"))) {
                workspace.packageName = unquote(line.section(QLatin1Char('='), 1));
            }
        }
    }
    QStringList absolute;
    for (const QString& member : workspace.members) {
        const QString path = QDir::cleanPath(QDir(workspace.root).filePath(member));
        if (QFileInfo(path).isDir()) {
            absolute.append(path);
        }
    }
    workspace.members = absolute;
    return workspace;
}

QList<CargoProfile> readCargoProfiles(const QString& manifestPath)
{
    QList<CargoProfile> profiles;
    const QString text = readText(manifestPath);
    QString current;
    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            const QString section = line.mid(1, line.size() - 2).trimmed();
            if (section.startsWith(QLatin1String("profile."))) {
                current = section.mid(8);
                CargoProfile profile;
                profile.name = current;
                profiles.append(profile);
            } else {
                current.clear();
            }
            continue;
        }
        if (current.isEmpty() || !line.contains(QLatin1Char('='))) {
            continue;
        }
        CargoProfile& profile = profiles.last();
        const QString key = line.section(QLatin1Char('='), 0, 0).trimmed();
        const QString value = unquote(line.section(QLatin1Char('='), 1));
        if (key == QLatin1String("inherits")) {
            profile.inherits = value;
        } else if (key == QLatin1String("opt-level")) {
            profile.optLevel = value;
        } else if (key == QLatin1String("debug")) {
            profile.debug = value == QLatin1String("true")
                            || (!value.isEmpty()
                                && value.at(0).isDigit());
        } else if (key == QLatin1String("lto")) {
            profile.lto = value;
        }
    }
    return profiles;
}

QList<LightCpp::Plugin::PluginDiagnostic> parseCargoDiagnostics(
    const QString& text)
{
    QList<LightCpp::Plugin::PluginDiagnostic> diagnostics;
    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (!line.startsWith(QLatin1Char('{'))) {
            continue;
        }
        const QJsonObject root =
            QJsonDocument::fromJson(line.toUtf8()).object();
        if (root.value(QStringLiteral("reason")).toString()
            != QLatin1String("compiler-message")) {
            continue;
        }
        const QJsonObject message =
            root.value(QStringLiteral("message")).toObject();
        const QString level = message.value(QStringLiteral("level")).toString();
        if (level != QLatin1String("error") && level != QLatin1String("warning")
            && level != QLatin1String("note")) {
            continue;
        }
        LightCpp::Plugin::PluginDiagnostic diagnostic;
        diagnostic.severity = level == QLatin1String("error")
                                  ? 1
                                  : level == QLatin1String("warning") ? 2 : 3;
        diagnostic.message = message.value(QStringLiteral("message")).toString();
        const QJsonArray spans = message.value(QStringLiteral("spans")).toArray();
        for (const QJsonValue& value : spans) {
            const QJsonObject span = value.toObject();
            if (!span.value(QStringLiteral("is_primary")).toBool(false)) {
                continue;
            }
            diagnostic.file =
                span.value(QStringLiteral("file_name")).toString();
            diagnostic.line = span.value(QStringLiteral("line_start")).toInt();
            diagnostic.column =
                span.value(QStringLiteral("column_start")).toInt();
            break;
        }
        diagnostics.append(diagnostic);
    }
    return diagnostics;
}

}  // namespace LightCpp::Plugins::Rust
