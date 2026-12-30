#include "CppEditing.hpp"

#include "CppTokenScan.hpp"

#include <QRegularExpression>

namespace LightCpp::Plugin::CppBase::Editing {

namespace {

int leadingSpaces(const QString& line)
{
    int count = 0;
    for (const QChar character : line) {
        if (character == QLatin1Char(' ')) {
            ++count;
        } else if (character == QLatin1Char('\t')) {
            count += 4;
        } else {
            break;
        }
    }
    return count;
}

}  // namespace

QList<FoldRegion> foldRegions(const QString& text)
{
    QList<FoldRegion> regions;
    const QStringList lines = text.split(QLatin1Char('\n'));
    QList<int> braceStack;
    QList<int> regionStack;
    QList<QString> regionLabels;
    QList<int> preprocessorStack;
    bool inBlockComment = false;
    int commentStart = 0;

    static const QRegularExpression regionRe(
        QStringLiteral("^\\s*#\\s*pragma\\s+region\\b\\s*(.*)$"));
    static const QRegularExpression endRegionRe(
        QStringLiteral("^\\s*#\\s*pragma\\s+endregion\\b"));
    static const QRegularExpression ifRe(
        QStringLiteral("^\\s*#\\s*(if|ifdef|ifndef)\\b"));
    static const QRegularExpression endifRe(
        QStringLiteral("^\\s*#\\s*endif\\b"));

    for (int index = 0; index < lines.size(); ++index) {
        const QString& line = lines.at(index);
        const auto region = regionRe.match(line);
        if (region.hasMatch()) {
            regionStack.append(index);
            regionLabels.append(region.captured(1).trimmed());
            continue;
        }
        if (endRegionRe.match(line).hasMatch() && !regionStack.isEmpty()) {
            FoldRegion folded;
            folded.startLine = regionStack.takeLast();
            folded.endLine = index;
            folded.kind = QStringLiteral("region");
            folded.label = regionLabels.takeLast();
            if (folded.endLine > folded.startLine) {
                regions.append(folded);
            }
            continue;
        }
        if (ifRe.match(line).hasMatch()) {
            preprocessorStack.append(index);
            continue;
        }
        if (endifRe.match(line).hasMatch() && !preprocessorStack.isEmpty()) {
            FoldRegion folded;
            folded.startLine = preprocessorStack.takeLast();
            folded.endLine = index;
            folded.kind = QStringLiteral("preprocessor");
            if (folded.endLine > folded.startLine) {
                regions.append(folded);
            }
            continue;
        }

        // Comments: only the multi-line form folds.
        const bool startsInComment = inBlockComment;
        const TokenScan::Line scanned = TokenScan::scan(line, startsInComment);
        inBlockComment = scanned.endsInsideBlockComment;
        if (!startsInComment && inBlockComment) {
            commentStart = index;
        } else if (startsInComment && !inBlockComment) {
            FoldRegion folded;
            folded.startLine = commentStart;
            folded.endLine = index;
            folded.kind = QStringLiteral("comment");
            if (folded.endLine > folded.startLine) {
                regions.append(folded);
            }
        }

        for (int column = 0; column < line.size(); ++column) {
            if (TokenScan::overlapsAny(scanned.spans, column, 1)) {
                continue;
            }
            const QChar character = line.at(column);
            if (character == QLatin1Char('{')) {
                braceStack.append(index);
            } else if (character == QLatin1Char('}')
                       && !braceStack.isEmpty()) {
                FoldRegion folded;
                folded.startLine = braceStack.takeLast();
                folded.endLine = index;
                folded.kind = QStringLiteral("brace");
                if (folded.endLine > folded.startLine) {
                    regions.append(folded);
                }
            }
        }
    }
    return regions;
}

QString indentForNewLine(const QString& previousLine, int indentWidth)
{
    const QString trimmed = previousLine.trimmed();
    int level = leadingSpaces(previousLine) / (indentWidth > 0 ? indentWidth : 4);
    if (trimmed.endsWith(QLatin1Char('{')) || trimmed.endsWith(QLatin1Char(':'))) {
        ++level;
    }
    return QString(level * (indentWidth > 0 ? indentWidth : 4), QLatin1Char(' '));
}

bool closesBlock(const QString& line)
{
    return line.trimmed().startsWith(QLatin1Char('}'));
}

QList<Snippet> snippets()
{
    return {
        {QStringLiteral("main"), QStringLiteral("main function"),
         QStringLiteral("int main(int argc, char** argv)\n{\n    ${cursor}\n    return 0;\n}\n")},
        {QStringLiteral("for"), QStringLiteral("for loop"),
         QStringLiteral("for (int i = 0; i < n; ++i) {\n    ${cursor}\n}\n")},
        {QStringLiteral("if"), QStringLiteral("if statement"),
         QStringLiteral("if (condition) {\n    ${cursor}\n}\n")},
        {QStringLiteral("class"), QStringLiteral("class definition"),
         QStringLiteral("class Name\n{\npublic:\n    ${cursor}\nprivate:\n};\n")},
        {QStringLiteral("include"), QStringLiteral("#include line"),
         QStringLiteral("#include <${cursor}>\n")},
    };
}

QString expandSnippet(const QString& prefix)
{
    for (const Snippet& snippet : snippets()) {
        if (snippet.prefix == prefix) {
            return snippet.body;
        }
    }
    return {};
}

}  // namespace LightCpp::Plugin::CppBase::Editing
