#include "ClangFormatConfig.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace LightCpp::Plugin::ClangCore {

namespace {

/// `Key: value` with an optional trailing comment. Values are not quoted in
/// .clang-format, so the comment marker is the first ` #` outside a string;
/// a simple search is enough because the values this IDE edits are scalars.
const QRegularExpression& keyValueLine()
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*([A-Za-z][A-Za-z0-9_]*)\\s*:\\s*(.*?)\\s*$"));
    return re;
}

}  // namespace

QList<FormatOption> commonFormatOptions()
{
    return {
        {QStringLiteral("BasedOnStyle"),
         QStringLiteral("Base style"),
         {QStringLiteral("LLVM"), QStringLiteral("Google"),
          QStringLiteral("Chromium"), QStringLiteral("Mozilla"),
          QStringLiteral("WebKit"), QStringLiteral("Microsoft"),
          QStringLiteral("GNU")},
         QStringLiteral("Preset every other option inherits from.")},
        {QStringLiteral("IndentWidth"),
         QStringLiteral("Indent width"),
         {QStringLiteral("2"), QStringLiteral("4"), QStringLiteral("8")},
         QStringLiteral("Spaces per indentation level.")},
        {QStringLiteral("TabWidth"),
         QStringLiteral("Tab width"),
         {QStringLiteral("2"), QStringLiteral("4"), QStringLiteral("8")},
         QStringLiteral("Width of a tab character.")},
        {QStringLiteral("UseTab"),
         QStringLiteral("Use tabs"),
         {QStringLiteral("Never"), QStringLiteral("ForIndentation"),
          QStringLiteral("ForContinuationAndIndentation"),
          QStringLiteral("Always")},
         QStringLiteral("When to indent with tabs.")},
        {QStringLiteral("ColumnLimit"),
         QStringLiteral("Column limit"),
         {QStringLiteral("0"), QStringLiteral("80"), QStringLiteral("100"),
          QStringLiteral("120")},
         QStringLiteral("Soft line-length limit; 0 disables it.")},
        {QStringLiteral("BreakBeforeBraces"),
         QStringLiteral("Brace style"),
         {QStringLiteral("Attach"), QStringLiteral("Linux"),
          QStringLiteral("Mozilla"), QStringLiteral("Stroustrup"),
          QStringLiteral("Allman"), QStringLiteral("Whitesmiths"),
          QStringLiteral("GNU")},
         QStringLiteral("Where an opening brace goes.")},
        {QStringLiteral("PointerAlignment"),
         QStringLiteral("Pointer alignment"),
         {QStringLiteral("Left"), QStringLiteral("Right"),
          QStringLiteral("Middle")},
         QStringLiteral("`int* p` vs `int *p`.")},
        {QStringLiteral("Standard"),
         QStringLiteral("Language standard"),
         {QStringLiteral("c++03"), QStringLiteral("c++11"),
          QStringLiteral("c++14"), QStringLiteral("c++17"),
          QStringLiteral("c++20"), QStringLiteral("Latest")},
         QStringLiteral("Standard used to parse the source.")},
        {QStringLiteral("SortIncludes"),
         QStringLiteral("Sort includes"),
         {QStringLiteral("Never"), QStringLiteral("CaseSensitive"),
          QStringLiteral("CaseInsensitive")},
         QStringLiteral("Whether #include lines are sorted.")},
        {QStringLiteral("AllowShortFunctionsOnASingleLine"),
         QStringLiteral("Short functions on one line"),
         {QStringLiteral("None"), QStringLiteral("Inline"),
          QStringLiteral("Empty"), QStringLiteral("All")},
         QStringLiteral("Keep `int f() { return 1; }` on one line.")},
    };
}

QString ClangFormatConfig::value(const QString& key) const
{
    for (const auto& entry : entries) {
        if (entry.first.compare(key, Qt::CaseInsensitive) == 0) {
            return entry.second;
        }
    }
    return {};
}

void ClangFormatConfig::setValue(const QString& key, const QString& value)
{
    for (auto& entry : entries) {
        if (entry.first.compare(key, Qt::CaseInsensitive) == 0) {
            entry.second = value;
            return;
        }
    }
    entries.append(qMakePair(key, value));
}

bool ClangFormatConfig::contains(const QString& key) const
{
    for (const auto& entry : entries) {
        if (entry.first.compare(key, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

ClangFormatConfig parseClangFormat(const QString& text)
{
    ClangFormatConfig config;
    bool inLanguageBlock = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& raw : lines) {
        QString line = raw;
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))
            || trimmed == QLatin1String("---")) {
            config.preamble.append(line);
            continue;
        }
        if (trimmed.startsWith(QLatin1String("Language:"))) {
            // Language-specific overrides are nested and this flat model does
            // not claim to edit them; keep them verbatim below the options.
            inLanguageBlock = true;
            config.preamble.append(line);
            continue;
        }
        if (inLanguageBlock && line.startsWith(QLatin1Char(' '))) {
            config.preamble.append(line);
            continue;
        }
        inLanguageBlock = false;
        const auto match = keyValueLine().match(line);
        if (!match.hasMatch()) {
            config.valid = false;
            config.error = QStringLiteral("cannot parse line: %1").arg(trimmed);
            config.preamble.append(line);
            continue;
        }
        QString value = match.captured(2);
        // Drop a trailing comment that is not inside quotes.
        bool inQuote = false;
        for (qsizetype i = 0; i < value.size(); ++i) {
            if (value.at(i) == QLatin1Char('"')) {
                inQuote = !inQuote;
            } else if (!inQuote && value.at(i) == QLatin1Char('#')
                       && i > 0 && value.at(i - 1).isSpace()) {
                value = value.left(i).trimmed();
                break;
            }
        }
        config.entries.append(qMakePair(match.captured(1), value));
    }
    return config;
}

QString serializeClangFormat(const ClangFormatConfig& config)
{
    QStringList lines;
    for (const QString& line : config.preamble) {
        lines.append(line);
    }
    if (!lines.isEmpty() && !lines.last().isEmpty()) {
        lines.append(QString());
    }
    for (const auto& entry : config.entries) {
        lines.append(entry.first + QStringLiteral(": ") + entry.second);
    }
    while (!lines.isEmpty() && lines.last().isEmpty()) {
        lines.removeLast();
    }
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QString findClangFormatFile(const QString& startPath)
{
    if (startPath.isEmpty()) {
        return {};
    }
    QFileInfo info(startPath);
    if (!info.isAbsolute()) {
        info = QFileInfo(QDir::current().absoluteFilePath(startPath));
    }
    QDir directory(info.isDir() ? info.absoluteFilePath() : info.absolutePath());
    while (directory.exists()) {
        for (const QString& name :
             {QStringLiteral(".clang-format"), QStringLiteral("_clang-format")}) {
            const QString candidate = directory.filePath(name);
            if (QFileInfo(candidate).isFile()) {
                return candidate;
            }
        }
        const QString parentPath =
            QDir::cleanPath(directory.filePath(QStringLiteral("..")));
        const QDir parent(parentPath);
        if (!parent.exists()
            || parent.absolutePath() == directory.absolutePath()) {
            break;
        }
        directory = parent;
    }
    return {};
}

}  // namespace LightCpp::Plugin::ClangCore
