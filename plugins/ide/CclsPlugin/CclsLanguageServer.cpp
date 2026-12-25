#include "CclsLanguageServer.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace LightCpp::Plugin::Ccls {

namespace {

/// C/C++ sources and headers, matching what clangd claims: switching engines
/// must not silently change which files get a language server.
const QStringList kServerPatterns = {
    QStringLiteral("*.c"),   QStringLiteral("*.cc"),  QStringLiteral("*.cpp"),
    QStringLiteral("*.cxx"), QStringLiteral("*.c++"), QStringLiteral("*.h"),
    QStringLiteral("*.hh"),  QStringLiteral("*.hpp"), QStringLiteral("*.hxx"),
    QStringLiteral("*.h++"), QStringLiteral("*.inl"), QStringLiteral("*.ipp"),
    QStringLiteral("*.tpp"),
};

/// Build the --init payload.
///
/// Only keys that were actually asked for are inserted. ccls merges this with
/// the project's .ccls file, and an empty key would override the project's
/// own setting with nothing — the opposite of what a fallback should do.
QString initJson(const LanguageServerContext& context)
{
    QJsonObject init;

    if (!context.projectDatabaseDirectory.isEmpty()) {
        // ccls looks in the working directory by default; a CMake build tree
        // is elsewhere, and this is the one key that says so.
        init.insert(QStringLiteral("compilationDatabaseDirectory"),
                    context.projectDatabaseDirectory);
    }

    if (!context.toolchainArguments.isEmpty()) {
        // The selected kit's headers. ccls takes them as clang driver
        // arguments, which is exactly what the host already resolved —
        // -isystem / --target / extra flags, in order.
        QJsonObject clang;
        QJsonArray extra;
        for (const QString& argument : context.toolchainArguments) {
            extra.append(argument);
        }
        clang.insert(QStringLiteral("extraArgs"), extra);
        init.insert(QStringLiteral("clang"), clang);
    }

    if (init.isEmpty()) {
        return {};
    }
    return QString::fromUtf8(
        QJsonDocument(init).toJson(QJsonDocument::Compact));
}

}  // namespace

QString CclsLanguageServer::id() const
{
    return QStringLiteral("ccls");
}

QString CclsLanguageServer::languageId() const
{
    return QStringLiteral("cpp");
}

QStringList CclsLanguageServer::filePatterns() const
{
    return kServerPatterns;
}

int CclsLanguageServer::priority() const
{
    // Same rank as clangd on purpose: both are first-class C/C++ engines and
    // the user's choice picks between them. Making one win by priority would
    // turn "switch engine" into a setting that does nothing.
    return 10;
}

QString CclsLanguageServer::resolveProgram(const QString& toolPath)
{
    if (!toolPath.isEmpty()) {
        // Trusted as written, like clangd's override: a stale path should be
        // reported, not silently replaced by another binary.
        return toolPath;
    }
    const QString onPath = QStandardPaths::findExecutable(
        QStringLiteral("ccls"));
    if (!onPath.isEmpty()) {
        return onPath;
    }
    return QStandardPaths::findExecutable(QStringLiteral("ccls.exe"));
}

bool CclsLanguageServer::isAvailable() const
{
    const QString program = resolveProgram(QString());
    if (program.isEmpty()) {
        return false;
    }
    const QFileInfo info(program);
    return info.exists() && info.isExecutable();
}

LanguageServerLaunch
CclsLanguageServer::launch(const LanguageServerContext& context) const
{
    LanguageServerLaunch result;
    result.id = id();
    result.program = resolveProgram(context.toolPath);
    result.languageId = languageId();
    result.settings = context.settings;

    // No flags besides --init: ccls exits on anything it does not recognise,
    // including flags clangd accepts. The JSON is passed as a single argument
    // because QProcess does not go through a shell — quoting it would hand
    // ccls the quotes as part of the value.
    const QString init = initJson(context);
    if (!init.isEmpty()) {
        result.arguments.append(QStringLiteral("--init=") + init);
    }
    return result;
}

}  // namespace LightCpp::Plugin::Ccls
