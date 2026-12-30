#include "Catch2Support.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugins::Catch2 {

QList<Section> sections(const QString& sourceText)
{
    QList<Section> sections;
    static const QRegularExpression sectionRe(
        QStringLiteral("\\bSECTION\\s*\\(\\s*\"([^\"]*)\""));
    static const QRegularExpression stringRe(
        QStringLiteral("\"(?:[^\"\\\\]|\\\\.)*\""));
    int depth = 0;
    int line = 1;
    for (const QString& raw : sourceText.split(QLatin1Char('\n'))) {
        // Braces inside strings must not change depth; remove literals first.
        QString masked = raw;
        masked.replace(stringRe, QStringLiteral("\"\""));
        if (const auto match = sectionRe.match(raw); match.hasMatch()) {
            Section section;
            section.name = match.captured(1);
            section.depth = depth;
            section.line = line;
            sections.append(section);
        }
        for (const QChar character : masked) {
            if (character == QLatin1Char('{')) {
                ++depth;
            } else if (character == QLatin1Char('}') && depth > 0) {
                --depth;
            }
        }
        ++line;
    }
    return sections;
}

QString tagExpression(const QStringList& labels)
{
    QString expression;
    for (const QString& label : labels) {
        QString tag = label.trimmed();
        if (tag.isEmpty()) {
            continue;
        }
        if (!tag.startsWith(QLatin1Char('['))) {
            tag = QLatin1Char('[') + tag + QLatin1Char(']');
        }
        expression += tag;
    }
    return expression;
}

QString runFilter(const QString& name, const QStringList& labels)
{
    QString filter = name.contains(QLatin1Char(' '))
                         ? QLatin1Char('"') + name + QLatin1Char('"')
                         : name;
    const QString tags = tagExpression(labels);
    if (!tags.isEmpty()) {
        filter += QLatin1Char(' ') + tags;
    }
    return filter;
}

}  // namespace LightCpp::Plugins::Catch2
