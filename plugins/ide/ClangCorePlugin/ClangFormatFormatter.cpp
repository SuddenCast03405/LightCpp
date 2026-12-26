#include "ClangFormatFormatter.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace LightCpp::Plugin::ClangCore {

namespace {

/// The C/C++ extensions clang-format is expected to handle. Same set the
/// highlighter claims, minus the ones clang-format refuses outright; keeping
/// them aligned means "highlighted" and "formattable" mean the same thing.
const QStringList kFormattablePatterns = {
    QStringLiteral("*.c"),   QStringLiteral("*.cc"),  QStringLiteral("*.cpp"),
    QStringLiteral("*.cxx"), QStringLiteral("*.c++"), QStringLiteral("*.h"),
    QStringLiteral("*.hh"),  QStringLiteral("*.hpp"), QStringLiteral("*.hxx"),
    QStringLiteral("*.h++"), QStringLiteral("*.inl"), QStringLiteral("*.ipp"),
    QStringLiteral("*.tpp"),
};

/// The style actually passed to --fallback-style. "file" is not a preset —
/// it means "discover a .clang-format", which -style=file already does — so
/// an explicit "file" or empty setting falls back to the built-in default.
QString effectiveFallback(const FormatOptions& options)
{
    if (!options.fallbackStyle.isEmpty()
        && options.fallbackStyle.compare(QLatin1String("file"),
                                         Qt::CaseInsensitive)
               != 0) {
        return options.fallbackStyle;
    }
    return QString::fromLatin1(ClangFormatFormatter::kFallbackStyle);
}

}  // namespace

QString ClangFormatFormatter::languageId() const
{
    return QStringLiteral("cpp");
}

QStringList ClangFormatFormatter::filePatterns() const
{
    return kFormattablePatterns;
}

QString ClangFormatFormatter::resolveProgram(const FormatOptions& options)
{
    if (!options.toolPath.isEmpty()) {
        // An explicit path is trusted as given: a user who typed it wants that
        // binary even when PATH also has one. A stale path is reported as
        // "not found" by the process launch, which is more useful than
        // silently substituting a different clang-format.
        return options.toolPath;
    }
    return QStandardPaths::findExecutable(QStringLiteral("clang-format"));
}

bool ClangFormatFormatter::isAvailable(const FormatOptions& options) const
{
    const QString program = resolveProgram(options);
    if (program.isEmpty()) {
        return false;
    }
    // findExecutable() already checked PATH; an explicit override has to be
    // checked here, otherwise a typo'd path would claim formatting works.
    const QFileInfo info(program);
    return info.exists() && info.isExecutable();
}

QStringList ClangFormatFormatter::baseArguments(const FormatOptions& options)
{
    // `-style=file` makes clang-format look for the nearest .clang-format and
    // `--fallback-style` covers the common case where the project has none.
    // Naming the style directly instead (`-style=Microsoft`) would ignore a
    // project's .clang-format altogether.
    return {QStringLiteral("-style=file"),
            QStringLiteral("--fallback-style=") + effectiveFallback(options)};
}

FormatCommand
ClangFormatFormatter::commandForBuffer(const QString& filePath,
                                       const FormatOptions& options) const
{
    FormatCommand command;
    command.program = resolveProgram(options);
    command.arguments = baseArguments(options);
    if (!filePath.isEmpty()) {
        // Lets the style search start at the real file without the buffer
        // having to be saved first. With no path the style search falls back
        // to the working directory, which is what an untitled buffer wants.
        command.arguments.append(QStringLiteral("--assume-filename=") + filePath);
    }
    return command;
}

FormatCommand
ClangFormatFormatter::commandForFile(const QString& filePath,
                                     const FormatOptions& options) const
{
    FormatCommand command;
    command.program = resolveProgram(options);
    command.arguments = baseArguments(options);
    // -i rewrites the file in place; the host re-reads it afterwards.
    command.arguments.append(QStringLiteral("-i"));
    command.arguments.append(filePath);
    return command;
}

FormatCommand
ClangFormatFormatter::commandForRange(const QString& filePath,
                                      const FormatRange& range,
                                      const FormatOptions& options) const
{
    FormatCommand command = commandForBuffer(filePath, options);
    if (range.isValid()) {
        command.arguments.append(
            QStringLiteral("--lines=%1:%2")
                .arg(range.startLine)
                .arg(range.endLine));
    }
    return command;
}

FormatConfigInfo
ClangFormatFormatter::discoverConfig(const QString& filePath) const
{
    FormatConfigInfo info;
    if (filePath.isEmpty()) {
        return info;
    }
    QDir dir = QFileInfo(filePath).absoluteDir();
    while (dir.exists()) {
        for (const QString& name :
             {QStringLiteral(".clang-format"),
              QStringLiteral("_clang-format")}) {
            const QString candidate = dir.filePath(name);
            if (QFileInfo::exists(candidate)) {
                info.found = true;
                info.configPath = candidate;
                info.styleName = QStringLiteral("file");
                return info;
            }
        }
        if (!dir.cdUp()) {
            break;
        }
    }
    return info;
}

bool ClangFormatFormatter::supportsFormatOnSave() const
{
    return true;
}

}  // namespace LightCpp::Plugin::ClangCore
