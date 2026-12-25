#include "ClangdLanguageServer.hpp"

#include "ClangConfigDiscovery.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonValue>
#include <QStandardPaths>

namespace LightCpp::Plugin::ClangCore {

namespace {

/// C/C++ sources and headers. Headers are included on purpose: clangd parses
/// them too, and a header opened on its own deserves completion and
/// diagnostics as much as a .cpp does.
const QStringList kServerPatterns = {
    QStringLiteral("*.c"),   QStringLiteral("*.cc"),  QStringLiteral("*.cpp"),
    QStringLiteral("*.cxx"), QStringLiteral("*.c++"), QStringLiteral("*.h"),
    QStringLiteral("*.hh"),  QStringLiteral("*.hpp"), QStringLiteral("*.hxx"),
    QStringLiteral("*.h++"), QStringLiteral("*.inl"), QStringLiteral("*.ipp"),
    QStringLiteral("*.tpp"),
};

/// The style passed to --fallback-style. "file" is not a preset — it means
/// "discover a .clang-format", which clangd already does by default — so an
/// explicit "file" or empty setting adds no flag at all.
QString effectiveFallback(const QJsonObject& settings)
{
    const QString style =
        settings.value(QStringLiteral("fallbackStyle")).toString();
    if (style.isEmpty()
        || style.compare(QLatin1String("file"), Qt::CaseInsensitive) == 0) {
        return {};
    }
    return style;
}

/// Write clangd's one-file compilation database.
///
/// compile_flags.txt takes one argument per line and applies it to every
/// file, which is the right granularity here: the flags describe the selected
/// toolchain, not an individual source. Paths therefore must not be quoted —
/// quotes would be read as part of the path.
bool writeFlagsFile(const QString& directory, const QStringList& arguments)
{
    if (!QDir().mkpath(directory)) {
        return false;
    }
    QFile file(QDir(directory).filePath(QStringLiteral("compile_flags.txt")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    QStringList lines;
    for (const QString& argument : arguments) {
        lines.append(QDir::fromNativeSeparators(argument));
    }
    return file.write(lines.join(QLatin1Char('\n')).toUtf8() + '\n') >= 0;
}

/// Where the generated flags file lives when the host did not name a scratch
/// directory. Under the temp directory on purpose: nothing about this is the
/// user's project, and their source tree must not collect build leftovers.
QString defaultScratchDirectory()
{
    return QDir(QDir::tempPath()).filePath(QStringLiteral("lightcpp-clangd"));
}

}  // namespace

QString ClangdLanguageServer::id() const
{
    return QStringLiteral("clangd");
}

QString ClangdLanguageServer::languageId() const
{
    return QStringLiteral("cpp");
}

QStringList ClangdLanguageServer::filePatterns() const
{
    return kServerPatterns;
}

int ClangdLanguageServer::priority() const
{
    // clangd is the default C/C++ engine; ccls declares the same rank, so the
    // user's engine preference — not plugin load order — decides. A higher
    // number here would silently override that choice.
    return 10;
}

QString ClangdLanguageServer::resolveProgram(const QString& toolPath)
{
    if (!toolPath.isEmpty()) {
        // Trusted as written: someone who types a path wants that binary even
        // when PATH has another. A stale path is reported by the host's
        // "language server not found" message, which is more useful than
        // silently substituting a different clangd.
        return toolPath;
    }
    const QString onPath = QStandardPaths::findExecutable(
        QStringLiteral("clangd"));
    if (!onPath.isEmpty()) {
        return onPath;
    }
    // findExecutable() appends the platform suffix itself; the explicit
    // .exe probe covers a PATH entry that only has the suffixed name.
    return QStandardPaths::findExecutable(QStringLiteral("clangd.exe"));
}

bool ClangdLanguageServer::isAvailable() const
{
    const QString program = resolveProgram(QString());
    if (program.isEmpty()) {
        return false;
    }
    const QFileInfo info(program);
    return info.exists() && info.isExecutable();
}

QStringList ClangdLanguageServer::argumentsFor(
    const LanguageServerContext& context, const QString& scratchDirectory)
{
    // Light options: no background indexing (it writes caches into the
    // source tree, which this IDE does not do) and PCH in memory, which keeps
    // the server off the user's disk.
    QStringList args;
    args << QStringLiteral("--background-index=false")
         << QStringLiteral("--pch-storage=memory");

    // clang-tidy is the one expensive toggle the user owns: doubling every
    // parse is the wrong default for a large project, but disabling it
    // outright would make the "clang-tidy live checks" setting a no-op.
    const bool tidy = context.settings.value(QStringLiteral("tidy")).toBool(false);
    args << (tidy ? QStringLiteral("--clang-tidy")
                  : QStringLiteral("--clang-tidy=false"));

    // The project's own configuration wins over the user's preset. clangd
    // walks up from the source file for a .clang-format either way; passing
    // a preset alongside a project file would be misleading in the log and
    // useless on the wire, so the flag is dropped when a file exists.
    const QString startFrom =
        context.filePath.isEmpty() ? context.rootPath : context.filePath;
    const ClangConfigFiles config = ClangConfigDiscovery::discover(startFrom);
    if (!config.hasFormat()) {
        const QString fallback = effectiveFallback(context.settings);
        if (!fallback.isEmpty()) {
            args.append(QStringLiteral("--fallback-style=") + fallback);
        }
    }

    // Include paths reach clangd only through a compilation database. When
    // the project owns one (CMake's CMAKE_EXPORT_COMPILE_COMMANDS output in a
    // build directory), it is authoritative — it carries the per-target -I
    // flags for the project's own headers — so it wins over the synthesized
    // file. The compiler's builtin headers still resolve: clangd queries the
    // compiler named inside the database itself.
    if (!context.projectDatabaseDirectory.isEmpty()) {
        args.append(QStringLiteral("--compile-commands-dir=")
                    + context.projectDatabaseDirectory);
        return args;
    }

    if (!context.toolchainArguments.isEmpty()) {
        const QString directory =
            scratchDirectory.isEmpty() ? defaultScratchDirectory()
                                       : scratchDirectory;
        // A failure here is not fatal: clangd then resolves includes against
        // its own defaults, which is exactly the behaviour of a project with
        // no toolchain selected. The host logs the launch line, so the
        // absence of the flag is visible rather than mysterious.
        if (writeFlagsFile(directory, context.toolchainArguments)) {
            args.append(QStringLiteral("--compile-commands-dir=") + directory);
        }
    }
    return args;
}

LanguageServerLaunch
ClangdLanguageServer::launch(const LanguageServerContext& context) const
{
    LanguageServerLaunch result;
    result.id = id();
    result.program = resolveProgram(context.toolPath);
    result.languageId = languageId();
    result.arguments = argumentsFor(context, context.scratchDirectory);
    result.settings = context.settings;

    // Say what was discovered rather than leaving the user to infer it from
    // the absence of a flag. These lines are the only place the "automatic
    // discovery" promise becomes visible, so they name the exact file.
    const QString startFrom =
        context.filePath.isEmpty() ? context.rootPath : context.filePath;
    const ClangConfigFiles config = ClangConfigDiscovery::discover(startFrom);
    if (config.hasFormat()) {
        result.notes.append(
            QStringLiteral("clang-format: %1").arg(config.clangFormat));
    }
    if (config.hasTidy()) {
        result.notes.append(
            QStringLiteral("clang-tidy config: %1").arg(config.clangTidy));
    }
    if (!config.clangd.isEmpty()) {
        result.notes.append(QStringLiteral(".clangd: %1").arg(config.clangd));
    }
    if (!context.settings.value(QStringLiteral("tidy")).toBool(false)) {
        result.notes.append(QStringLiteral("clang-tidy checks: off"));
    }

    // clangd is configured on the command line; nothing goes into the
    // handshake. Leaving initializationOptions empty also keeps the request
    // identical to what earlier versions sent.
    return result;
}

}  // namespace LightCpp::Plugin::ClangCore
