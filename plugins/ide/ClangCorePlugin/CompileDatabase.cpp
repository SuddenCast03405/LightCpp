#include "CompileDatabase.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace LightCpp::Plugin::ClangCore {

namespace {

/// Arguments that name the compiler driver rather than a compile flag.
/// clang-tidy appends its own driver, so leaving the original one in place
/// would make it run "clang++ clang++ ...".
bool isDriverArgument(const QString& argument)
{
    const QString name = QFileInfo(argument).fileName().toLower();
    return name == QLatin1String("cc") || name == QLatin1String("c++")
           || name == QLatin1String("gcc") || name == QLatin1String("g++")
           || name == QLatin1String("clang") || name == QLatin1String("clang++")
           || name == QLatin1String("clang-cl") || name == QLatin1String("cl")
           || name == QLatin1String("cc.exe") || name == QLatin1String("gcc.exe")
           || name == QLatin1String("g++.exe") || name == QLatin1String("cl.exe")
           || name == QLatin1String("clang.exe")
           || name == QLatin1String("clang++.exe");
}

/// `-o out.o` and `-c` are compile-driver concerns; clang-tidy adds its own
/// and passing a stale output path would overwrite a real object file.
bool isOutputArgument(const QString& argument)
{
    return argument == QLatin1String("-o") || argument == QLatin1String("-c")
           || argument == QLatin1String("/c");
}

QString normalizedPath(const QString& directory, const QString& file)
{
    const QFileInfo info(file);
    if (info.isAbsolute()) {
        return QDir::cleanPath(info.absoluteFilePath());
    }
    return QDir::cleanPath(QDir(directory).filePath(file));
}

}  // namespace

QStringList splitCommandLine(const QString& command)
{
    QStringList result;
    QString current;
    QChar quote;
    bool escaping = false;
    for (const QChar c : command) {
        if (escaping) {
            current.append(c);
            escaping = false;
            continue;
        }
        if (!quote.isNull()) {
            if (c == QLatin1Char('\\') && quote == QLatin1Char('"')) {
                escaping = true;
            } else if (c == quote) {
                quote = QChar();
            } else {
                current.append(c);
            }
            continue;
        }
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            quote = c;
            continue;
        }
        if (c.isSpace()) {
            if (!current.isEmpty()) {
                result.append(current);
                current.clear();
            }
            continue;
        }
        current.append(c);
    }
    if (!current.isEmpty()) {
        result.append(current);
    }
    return result;
}

QList<CompileCommand>
parseCompileDatabase(const QString& jsonText, QString* error)
{
    QList<CompileCommand> commands;
    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(jsonText.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error != nullptr) {
            *error = parseError.errorString();
        }
        return commands;
    }
    if (!document.isArray()) {
        if (error != nullptr) {
            *error = QStringLiteral("compile_commands.json must be a JSON array");
        }
        return commands;
    }
    for (const QJsonValue& value : document.array()) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        CompileCommand command;
        command.directory = object.value(QStringLiteral("directory")).toString();
        command.file = object.value(QStringLiteral("file")).toString();
        command.output = object.value(QStringLiteral("output")).toString();
        const QJsonValue arguments = object.value(QStringLiteral("arguments"));
        if (arguments.isArray()) {
            for (const QJsonValue& argument : arguments.toArray()) {
                command.arguments.append(argument.toString());
            }
        } else {
            const QString text =
                object.value(QStringLiteral("command")).toString();
            if (!text.isEmpty()) {
                command.arguments = splitCommandLine(text);
            }
        }
        if (!command.file.isEmpty() && !command.arguments.isEmpty()) {
            commands.append(command);
        }
    }
    return commands;
}

namespace {

/// The database itself, or the conventional build directories below `dir`.
/// CMake's default layout puts compile_commands.json in `build/`, which is a
/// *child* of the project root, so walking only upwards would miss every
/// default project.
QString databaseBelow(const QDir& directory)
{
    const QString direct =
        directory.filePath(QStringLiteral("compile_commands.json"));
    if (QFileInfo(direct).isFile()) {
        return direct;
    }
    QStringList children = {QStringLiteral("build"), QStringLiteral("out"),
                            QStringLiteral("Build")};
    const QStringList cmakeBuilds = directory.entryList(
        {QStringLiteral("cmake-build-*")}, QDir::Dirs | QDir::NoDotAndDotDot);
    children.append(cmakeBuilds);
    for (const QString& child : children) {
        const QString candidate = QDir(directory.filePath(child))
                                      .filePath(QStringLiteral("compile_commands.json"));
        if (QFileInfo(candidate).isFile()) {
            return candidate;
        }
    }
    return {};
}

}  // namespace

QString findCompilationDatabase(const QString& startPath)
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
        const QString candidate = databaseBelow(directory);
        if (!candidate.isEmpty()) {
            return candidate;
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

QString compilationDatabaseDirectory(const QString& startPath)
{
    const QString file = findCompilationDatabase(startPath);
    return file.isEmpty() ? QString() : QFileInfo(file).absolutePath();
}

CompileCommand commandFor(const QList<CompileCommand>& commands,
                          const QString& file)
{
    if (file.isEmpty()) {
        return {};
    }
    const QString wanted = QDir::cleanPath(QFileInfo(file).absoluteFilePath());
    for (const CompileCommand& command : commands) {
        if (normalizedPath(command.directory, command.file) == wanted) {
            return command;
        }
    }
    // A relative entry matched against a file outside the database's own
    // directory: fall back to the suffix, which is what the compiler sees.
    for (const CompileCommand& command : commands) {
        if (wanted.endsWith(QLatin1Char('/') + command.file)
            || wanted.endsWith(QLatin1Char('\\') + command.file)) {
            return command;
        }
    }
    return {};
}

QStringList argumentsFor(const QList<CompileCommand>& commands,
                         const QString& file)
{
    const CompileCommand command = commandFor(commands, file);
    if (command.arguments.isEmpty()) {
        return {};
    }
    const QString source = normalizedPath(command.directory, command.file);
    QStringList arguments;
    for (int i = 0; i < command.arguments.size(); ++i) {
        const QString& argument = command.arguments.at(i);
        if (i == 0 && isDriverArgument(argument)) {
            continue;
        }
        // clang-tidy appends the file it was given, so leaving the database's
        // copy in place would compile the file twice.
        if (!argument.startsWith(QLatin1Char('-'))
            && (argument == command.file || argument == source
                || argument.endsWith(QLatin1Char('/') + command.file)
                || argument.endsWith(QLatin1Char('\\') + command.file))) {
            continue;
        }
        if (isOutputArgument(argument)) {
            // Skip the flag and, for -o, its value.
            if (argument == QLatin1String("-o") && i + 1 < command.arguments.size()) {
                ++i;
            }
            continue;
        }
        arguments.append(argument);
    }
    return arguments;
}

}  // namespace LightCpp::Plugin::ClangCore
