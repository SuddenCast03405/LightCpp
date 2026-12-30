#include "CMakeCache.hpp"

#include <QFile>
#include <QRegularExpression>

namespace LightCpp::Plugin::CMake {

QList<CacheEntry> readCMakeCache(const QString& path)
{
    QList<CacheEntry> entries;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return entries;
    }
    static const QRegularExpression entryRe(
        QStringLiteral("^([^:=]+):([^=]*)=(.*)$"));
    QString pendingComment;
    for (const QString& raw : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) {
            pendingComment.clear();
            continue;
        }
        if (line.startsWith(QLatin1String("//"))) {
            pendingComment = line.mid(2).trimmed();
            continue;
        }
        const auto match = entryRe.match(line);
        if (!match.hasMatch()) {
            pendingComment.clear();
            continue;
        }
        CacheEntry entry;
        entry.name = match.captured(1).trimmed();
        entry.type = match.captured(2).trimmed();
        entry.value = match.captured(3);
        entry.doc = pendingComment;
        entry.advanced = pendingComment.contains(QLatin1String("ADVANCED"),
                                                 Qt::CaseInsensitive);
        if (entry.isValid()) {
            entries.append(entry);
        }
        pendingComment.clear();
    }
    return entries;
}

QString writeCacheVariable(const QString& text, const QString& name,
                           const QString& value)
{
    static const QRegularExpression lineRe(
        QStringLiteral("^([^:=]+):([^=]*)=(.*)$"));
    QStringList lines = text.split(QLatin1Char('\n'));
    for (QString& line : lines) {
        const auto match = lineRe.match(line.trimmed());
        if (match.hasMatch() && match.captured(1).trimmed() == name) {
            line = QStringLiteral("%1:%2=%3")
                       .arg(name, match.captured(2).trimmed(), value);
            return lines.join(QLatin1Char('\n'));
        }
    }
    return text;
}

QList<CacheEntry> editableCacheEntries(const QList<CacheEntry>& entries)
{
    QList<CacheEntry> editable;
    for (const CacheEntry& entry : entries) {
        if (entry.type.compare(QLatin1String("INTERNAL"), Qt::CaseInsensitive) == 0
            || entry.advanced) {
            continue;
        }
        editable.append(entry);
    }
    return editable;
}

}  // namespace LightCpp::Plugin::CMake
