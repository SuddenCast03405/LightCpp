#include "BasicFormatter.hpp"

#include <QFileInfo>
#include <QStandardPaths>

namespace LightCpp::Plugin::Basic {
namespace {

const QStringList kPatterns = {
    QStringLiteral("*.bas"), QStringLiteral("*.bi"),
    QStringLiteral("*.fbas"),
};

}  // namespace

QString BasicFormatter::languageId() const
{
    return QStringLiteral("basic");
}

QStringList BasicFormatter::filePatterns() const
{
    return kPatterns;
}

QString BasicFormatter::resolveProgram(const FormatOptions& options)
{
    if (!options.toolPath.isEmpty()) {
        return options.toolPath;
    }
    return QStandardPaths::findExecutable(QStringLiteral("fbformat"));
}

bool BasicFormatter::isAvailable(const FormatOptions& options) const
{
    const QString program = resolveProgram(options);
    if (program.isEmpty()) {
        return false;
    }
    const QFileInfo info(program);
    return info.isFile() && info.isExecutable();
}

FormatCommand
BasicFormatter::commandForBuffer(const QString& filePath,
                                 const FormatOptions& options) const
{
    FormatCommand command;
    command.program = resolveProgram(options);
    if (!filePath.isEmpty()) {
        command.arguments << QStringLiteral("--stdin-filepath") << filePath;
    } else {
        // fbformat refuses a bare stdin read: it needs a config discovery
        // starting point or an explicit style.
        command.arguments << QStringLiteral("--style") << QStringLiteral("FBdocs");
    }
    command.arguments << QStringLiteral("-");
    return command;
}

FormatCommand
BasicFormatter::commandForFile(const QString& filePath,
                               const FormatOptions& options) const
{
    FormatCommand command;
    command.program = resolveProgram(options);
    command.arguments << QStringLiteral("-i") << filePath;
    return command;
}

}  // namespace LightCpp::Plugin::Basic
