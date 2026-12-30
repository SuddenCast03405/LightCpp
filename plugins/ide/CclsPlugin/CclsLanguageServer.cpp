#include "CclsLanguageServer.hpp"

#include "CclsIndexConfig.hpp"

#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>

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

/// Read the index settings the host put in `context.settings`. The keys are
/// short on purpose: the host's settings map already strips the plugin
/// prefix, and the same names are accepted by both engines so a project can
/// switch without retyping them.
CclsIndexSettings indexSettings(const QJsonObject& settings)
{
    CclsIndexSettings result;
    result.cacheDirectory =
        settings.value(QStringLiteral("cacheDirectory")).toString();
    result.threads = settings.value(QStringLiteral("threads")).toInt(0);
    result.diagnosticsOnChange =
        settings.value(QStringLiteral("diagnosticsOnChange")).toBool(true);
    result.trackDependency =
        settings.value(QStringLiteral("trackDependency")).toBool(true);
    return result;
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
    const CclsIndexSettings settings = indexSettings(context.settings);
    const QString init =
        initArgument(context, settings, QThread::idealThreadCount());
    if (!init.isEmpty()) {
        result.arguments.append(QStringLiteral("--init=") + init);
    }

    // Say what the status bar would say, so the launch log and the UI agree.
    QString database = context.projectDatabaseDirectory;
    if (database.isEmpty()) {
        const QString found = findCompilationDatabase(context.rootPath);
        if (!found.isEmpty()) {
            database = QFileInfo(found).absolutePath();
        }
    }
    result.notes.append(backendDescription(result.program, settings, database));
    if (database.isEmpty()) {
        result.notes.append(QStringLiteral(
            "ccls: no compile_commands.json; index quality will be limited"));
    }
    return result;
}

}  // namespace LightCpp::Plugin::Ccls
