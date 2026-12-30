#include "ClangCorePlugin.hpp"

#include "ClangFormatConfig.hpp"
#include "ClangTidyRunner.hpp"
#include "CompileDatabase.hpp"

#include <QDir>
#include <QFileInfo>

namespace LightCpp::Plugin::ClangCore {

ClangCorePlugin::ClangCorePlugin(QObject* parent) : QObject(parent) {}

ClangCorePlugin::~ClangCorePlugin() = default;

QString ClangCorePlugin::name() const
{
    return QStringLiteral("Clang Core");
}

QString ClangCorePlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString ClangCorePlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool ClangCorePlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        const bool haveFormatter = formatter_.isAvailable(FormatOptions{});
        services_->log(
            haveFormatter
                ? QStringLiteral("Clang Core: clang-format found")
                : QStringLiteral("Clang Core: clang-format not found; "
                                 "formatting commands stay unavailable"));
        // Say which half is missing rather than one combined line: a machine
        // can easily have clang-format without clangd, and the user needs to
        // know which install to fix.
        services_->log(
            server_.isAvailable()
                ? QStringLiteral("Clang Core: clangd found; running as the "
                                 "C/C++ language server")
                : QStringLiteral("Clang Core: clangd not found; syntax "
                                 "checking and completion stay unavailable"));
    }
    return true;
}

void ClangCorePlugin::shutdown()
{
    services_ = nullptr;
}

QString ClangCorePlugin::languageId() const
{
    return formatter_.languageId();
}

QStringList ClangCorePlugin::filePatterns() const
{
    return formatter_.filePatterns();
}

bool ClangCorePlugin::isAvailable(const FormatOptions& options) const
{
    return formatter_.isAvailable(options);
}

FormatCommand
ClangCorePlugin::commandForBuffer(const QString& filePath,
                                  const FormatOptions& options) const
{
    return formatter_.commandForBuffer(filePath, options);
}

FormatCommand
ClangCorePlugin::commandForFile(const QString& filePath,
                                const FormatOptions& options) const
{
    return formatter_.commandForFile(filePath, options);
}

FormatCommand
ClangCorePlugin::commandForRange(const QString& filePath,
                                 const FormatRange& range,
                                 const FormatOptions& options) const
{
    return formatter_.commandForRange(filePath, range, options);
}

FormatConfigInfo
ClangCorePlugin::discoverConfig(const QString& filePath) const
{
    return formatter_.discoverConfig(filePath);
}

bool ClangCorePlugin::supportsFormatOnSave() const
{
    return formatter_.supportsFormatOnSave();
}

QString ClangCorePlugin::id() const
{
    return server_.id();
}

int ClangCorePlugin::priority() const
{
    return server_.priority();
}

bool ClangCorePlugin::isAvailable() const
{
    return server_.isAvailable();
}

LanguageServerLaunch
ClangCorePlugin::launch(const LanguageServerContext& context) const
{
    return server_.launch(context);
}

QList<MenuBarAction> ClangCorePlugin::menuBarActions() const
{
    MenuBarAction tidy;
    tidy.id = QStringLiteral("run-clang-tidy");
    tidy.text = tr("clang-tidy");
    tidy.tooltip =
        tr("Run clang-tidy on the active file and apply its safe fixes");

    MenuBarAction config;
    config.id = QStringLiteral("edit-clang-format");
    config.text = tr(".clang-format");
    config.tooltip = tr("Open (or create) the project's .clang-format");

    return {tidy, config};
}

void ClangCorePlugin::triggerMenuBarAction(const QString& id)
{
    if (id == QLatin1String("run-clang-tidy")) {
        runClangTidy();
    } else if (id == QLatin1String("edit-clang-format")) {
        editClangFormatConfig();
    }
}

void ClangCorePlugin::runClangTidy()
{
    if (services_ == nullptr) {
        return;
    }
    const QString path = services_->activeEditorPath();
    const QString text = services_->editorText();
    if (path.isEmpty() || text.isEmpty()) {
        services_->log(tr("clang-tidy: no active C/C++ buffer."));
        return;
    }

    TidyOptions options;
    options.checks = ClangTidyRunner::checksForProfile(QStringLiteral("default"));
    if (!ClangTidyRunner::isAvailable(options)) {
        services_->log(tr("clang-tidy: not found on PATH."));
        return;
    }
    const QString database = compilationDatabaseDirectory(path);
    if (database.isEmpty()) {
        services_->log(tr("clang-tidy: no compile_commands.json found; "
                          "checking with clang-tidy's default flags."));
    }
    const FormatCommand command =
        ClangTidyRunner::commandFor(path, options, database);
    if (command.program.isEmpty()) {
        return;
    }

    ProcessRequest request;
    request.program = command.program;
    request.arguments = command.arguments;
    request.workingDirectory = QFileInfo(path).absolutePath();
    request.timeoutMs = 120000;
    services_->runProcess(
        name(), request, [this, path, text](const ProcessResult& result) {
            if (services_ == nullptr) {
                return;
            }
            if (!result.started) {
                services_->log(tr("clang-tidy: %1").arg(result.error));
                return;
            }
            const QString output =
                QString::fromLocal8Bit(result.standardOutput
                                       + result.standardError);
            services_->appendOutput(QStringLiteral("clang-tidy"), output);
            const TidyResult parsed = ClangTidyRunner::parse(output);
            services_->log(
                tr("clang-tidy: %1 diagnostic(s), %2 fix(es).")
                    .arg(parsed.diagnostics.size())
                    .arg(parsed.fixIts.size()));
            if (parsed.fixIts.isEmpty()) {
                return;
            }
            const QString updated =
                ClangTidyRunner::applyFixIts(text, path, parsed.fixIts);
            if (updated != text) {
                services_->setEditorText(updated);
                services_->log(tr("clang-tidy: applied fixes to %1.")
                                   .arg(QFileInfo(path).fileName()));
            }
        });
}

void ClangCorePlugin::editClangFormatConfig()
{
    if (services_ == nullptr) {
        return;
    }
    const QString path = services_->activeEditorPath();
    const QString existing = path.isEmpty() ? QString()
                                            : findClangFormatFile(path);
    if (!existing.isEmpty()) {
        services_->openFile(existing);
        services_->log(tr(".clang-format: %1").arg(existing));
        return;
    }

    QString root = services_->activeProjectPath();
    if (root.isEmpty() && !path.isEmpty()) {
        root = QFileInfo(path).absolutePath();
    }
    if (root.isEmpty()) {
        services_->log(tr(".clang-format: no project is open."));
        return;
    }
    ClangFormatConfig config;
    config.setValue(QStringLiteral("BasedOnStyle"), QStringLiteral("LLVM"));
    config.setValue(QStringLiteral("IndentWidth"), QStringLiteral("4"));
    config.setValue(QStringLiteral("ColumnLimit"), QStringLiteral("100"));
    const QString target = QDir(root).filePath(QStringLiteral(".clang-format"));
    QString error;
    if (!services_->createFile(target, serializeClangFormat(config), &error)) {
        services_->log(tr(".clang-format: %1").arg(error));
        return;
    }
    services_->openFile(target);
    services_->log(tr(".clang-format: created %1").arg(target));
}

}  // namespace LightCpp::Plugin::ClangCore
