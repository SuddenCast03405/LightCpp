#include "PascalFormatter.hpp"

#include <QFileInfo>
#include <QStandardPaths>

namespace LightCpp::Plugin::Pascal {
namespace {

const QStringList kPatterns = {
    QStringLiteral("*.pas"), QStringLiteral("*.pp"), QStringLiteral("*.p"),
    QStringLiteral("*.lpr"), QStringLiteral("*.dpr"), QStringLiteral("*.dpk"),
    QStringLiteral("*.inc"),
};

QString baseName(const QString& program)
{
    return QFileInfo(program).completeBaseName().toLower();
}

QString firstOnPath(const QStringList& names)
{
    for (const QString& name : names) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

}  // namespace

QString PascalFormatter::languageId() const
{
    return QStringLiteral("pascal");
}

QStringList PascalFormatter::filePatterns() const
{
    return kPatterns;
}

QString PascalFormatter::resolveBufferProgram(const FormatOptions& options)
{
    if (!options.toolPath.isEmpty()
        && baseName(options.toolPath) == QLatin1String("ptop")) {
        return options.toolPath;
    }
    return firstOnPath({QStringLiteral("ptop")});
}

QString PascalFormatter::resolveFileProgram(const FormatOptions& options)
{
    if (!options.toolPath.isEmpty()
        && (baseName(options.toolPath) == QLatin1String("pasfmt")
            || baseName(options.toolPath) == QLatin1String("jcf"))) {
        return options.toolPath;
    }
    return firstOnPath({QStringLiteral("pasfmt"), QStringLiteral("jcf")});
}

bool PascalFormatter::isAvailable(const FormatOptions& options) const
{
    for (const QString& program :
         {resolveBufferProgram(options), resolveFileProgram(options)}) {
        if (program.isEmpty()) {
            continue;
        }
        const QFileInfo info(program);
        if (info.isFile() && info.isExecutable()) {
            return true;
        }
    }
    return false;
}

FormatCommand
PascalFormatter::commandForBuffer(const QString& filePath,
                                  const FormatOptions& options) const
{
    Q_UNUSED(filePath);
    FormatCommand command;
    command.program = resolveBufferProgram(options);
#ifdef Q_OS_WIN
    // ptop only takes file names; Windows has no /dev/stdin equivalent, so
    // the buffer command stays empty and file-level formatting still works
    // through JCF/pasfmt.
    command.program.clear();
#else
    if (!command.program.isEmpty()) {
        command.arguments << QStringLiteral("-i") << QStringLiteral("2")
                          << QStringLiteral("/dev/stdin")
                          << QStringLiteral("/dev/stdout");
    }
#endif
    return command;
}

FormatCommand
PascalFormatter::commandForFile(const QString& filePath,
                                const FormatOptions& options) const
{
    FormatCommand command;
    command.program = resolveFileProgram(options);
    if (command.program.isEmpty()) {
        return command;
    }
    if (baseName(command.program) == QLatin1String("pasfmt")) {
        command.arguments << filePath;
    } else {
        // JEDI Code Format's non-interactive in-place invocation.
        command.arguments << filePath << QStringLiteral("-clarify")
                          << QStringLiteral("-inplace")
                          << QStringLiteral("-y");
    }
    return command;
}

}  // namespace LightCpp::Plugin::Pascal
