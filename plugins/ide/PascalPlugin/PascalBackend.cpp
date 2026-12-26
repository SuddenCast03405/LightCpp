// PascalBackend — Free Pascal / Object Pascal / Delphi support for LightC++.
//
// Lazarus `.lpi` projects are built with lazbuild when it is installed and
// fall back to fpc on the project's main source otherwise. Plain `.lpr`,
// `.dpr`, `.pas` and `.pp` programs are built with fpc directly. The same
// interfaces the C/C++ plugins implement are used here: syntax highlighting,
// language server, formatter, build diagnostics and project creation.

#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"
#include "LanguageToolSettings.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSyntaxHighlighter>
#include <QTextDocument>

#include "PascalDiagnosticsParser.hpp"
#include "PascalFormatter.hpp"
#include "PascalProject.hpp"
#include "PascalSyntaxHighlighter.hpp"

namespace LightCpp::Plugin::Pascal {

namespace Support = LightCpp::Plugins::Support;

class PascalBackend final : public QObject,
                            public LightCpp::Plugin::Plugin,
                            public LightCpp::Plugin::ProjectBackend,
                            public LightCpp::Plugin::SyntaxHighlighterProvider,
                            public LightCpp::Plugin::LanguageServerProvider,
                            public LightCpp::Plugin::ProjectCreator,
                            public LightCpp::Plugin::SettingsSchemaProvider,
                            public LightCpp::Plugin::DocumentFormatter,
                            public LightCpp::Plugin::DiagnosticsParser {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ProjectBackend
                     LightCpp::Plugin::SyntaxHighlighterProvider
                         LightCpp::Plugin::LanguageServerProvider
                             LightCpp::Plugin::ProjectCreator
                                 LightCpp::Plugin::SettingsSchemaProvider
                                     LightCpp::Plugin::DocumentFormatter
                                         LightCpp::Plugin::DiagnosticsParser)

    static constexpr const char* kPluginId = "pascal";

public:
    QString name() const override { return QStringLiteral("PascalProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("Pascal/Object Pascal support ready "
                              "(.lpi / .lpr / .dpr / .pas / .pp, fpc)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    // --- ProjectBackend ---------------------------------------------------
    bool canOpenProject(const QString& filePath) const override
    {
        return PascalProject::canOpen(filePath);
    }

    QString projectFilter() const override
    {
        return tr("Pascal project (*.lpi *.lpr *.dpr *.pas *.pp *.dpk)");
    }

    int descriptorPriority() const override { return 75; }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        if (!project_.open(filePath, error)) {
            return false;
        }
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));

        if (summary != nullptr) {
            *summary = {};
            summary->filePath = project_.descriptorPath;
            summary->projectDir = project_.projectDir;
            summary->name = project_.name;
            summary->formatName = project_.lazarusProject
                                      ? tr("Lazarus (Pascal)")
                                      : tr("Pascal");
            if (!project_.executable) {
                summary->targetLabel = project_.unitKind == QLatin1String("package")
                                           ? tr("Pascal package")
                                           : tr("Pascal unit");
            } else if (project_.lazarusProject) {
                summary->targetLabel = tr("Lazarus application");
            } else {
                summary->targetLabel = tr("Pascal program");
            }
            summary->outputPath = project_.outputFile;
            summary->unitCount = project_.sourceCount;
            summary->buildUnitCount = project_.sourceCount;
            summary->producesExecutable = project_.executable;
            summary->runArguments = tool.runArgs;
        }

        if (services_ != nullptr) {
            services_->log(
                tr("Opened %1 \"%2\" (entry: %3).")
                    .arg(project_.lazarusProject ? tr("Lazarus project")
                                                 : tr("Pascal project"),
                         project_.name,
                         project_.entryFile.isEmpty()
                             ? tr("none found")
                             : QFileInfo(project_.entryFile).fileName()));
        }
        return true;
    }

    QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        if (project_.projectDir.isEmpty()) {
            return {};
        }
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));

        if (project_.lazarusProject) {
            const QString lazbuild = Support::findTool({QStringLiteral("lazbuild")});
            if (!lazbuild.isEmpty()) {
                LightCpp::Plugin::BuildStep step;
                step.program = lazbuild;
                step.arguments = project_.lazbuildArguments(tool);
                step.environment = tool.environment;
                step.workingDirectory = project_.projectDir;
                step.label = tr("lazbuild %1")
                                 .arg(QFileInfo(project_.descriptorPath).fileName());
                return {step};
            }
        }

        if (project_.entryFile.isEmpty()) {
            log(tr("Cannot build: the project has no source file."));
            return {};
        }
        const QString fpc = Support::resolveTool(
            tool.compiler, {QStringLiteral("fpc"), QStringLiteral("ppcx64")});
        if (fpc.isEmpty()) {
            log(tr("Cannot build: the Free Pascal compiler (fpc) was not found "
                   "on PATH."));
            return {};
        }

        LightCpp::Plugin::BuildStep step;
        step.program = fpc;
        step.arguments = project_.fpcArguments(tool, request.configuration);
        step.environment = tool.environment;
        step.workingDirectory = project_.projectDir;
        step.label = tr("fpc %1 (%2)")
                         .arg(QFileInfo(project_.entryFile).fileName(),
                              request.configuration);
        return {step};
    }

    QList<LightCpp::Plugin::BuildStep>
    configureSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        Q_UNUSED(request);
        return {};
    }

    QString outputPath(const QString& configuration) const override
    {
        Q_UNUSED(configuration);
        return project_.outputFile;
    }

    // --- SyntaxHighlighterProvider / DocumentFormatter --------------------
    QString languageId() const override { return QStringLiteral("pascal"); }
    QString displayName() const override { return tr("Pascal"); }
    QString displayNameForFile(const QString& path) const override
    {
        const QString suffix = QFileInfo(path).suffix().toLower();
        if (suffix == QLatin1String("lpi") || suffix == QLatin1String("lpr")
            || suffix == QLatin1String("dpr")) {
            return tr("Object Pascal");
        }
        return displayName();
    }
    QStringList filePatterns() const override
    {
        return {QStringLiteral("*.pas"), QStringLiteral("*.pp"),
                QStringLiteral("*.p"),   QStringLiteral("*.lpr"),
                QStringLiteral("*.dpr"), QStringLiteral("*.dpk"),
                QStringLiteral("*.inc")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        if (document == nullptr) {
            return nullptr;
        }
        return new PascalSyntaxHighlighter(document);
    }

    // --- LanguageServerProvider -------------------------------------------
    QString id() const override { return QStringLiteral("pasls"); }
    int priority() const override { return 10; }
    bool isAvailable() const override
    {
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));
        return Support::configuredToolAvailable(
            tool.languageServer,
            {QStringLiteral("pasls"), QStringLiteral("pascal-language-server")});
    }
    LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext& context) const override
    {
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));
        LightCpp::Plugin::LanguageServerLaunch out;
        out.id = id();
        out.program =
            Support::resolveTool(tool.languageServer,
                                 {QStringLiteral("pasls"),
                                  QStringLiteral("pascal-language-server")});
        out.arguments = tool.serverArgs;
        out.languageId = languageId();
        out.settings = context.settings;
        return out;
    }

    // --- DocumentFormatter -------------------------------------------------
    bool isAvailable(const LightCpp::Plugin::FormatOptions& options) const override
    {
        return formatter_.isAvailable(options);
    }
    LightCpp::Plugin::FormatCommand
    commandForBuffer(const QString& filePath,
                     const LightCpp::Plugin::FormatOptions& options) const override
    {
        return formatter_.commandForBuffer(filePath, options);
    }
    LightCpp::Plugin::FormatCommand
    commandForFile(const QString& filePath,
                   const LightCpp::Plugin::FormatOptions& options) const override
    {
        return formatter_.commandForFile(filePath, options);
    }

    // --- DiagnosticsParser -------------------------------------------------
    bool parseLine(const QString& line,
                   LightCpp::Plugin::PluginDiagnostic* out) const override
    {
        return diagnostics_.parseLine(line, out);
    }

    // --- SettingsSchemaProvider -------------------------------------------
    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Pascal Toolchains");
        schema.category = tr("Languages");
        schema.order = 200;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup tools;
        tools.title = tr("Toolchains");
        tools.description = tr("Executables this plugin starts. Empty means "
                               "the plugin resolves the tool from PATH.");
        tools.fields = {
            Support::pathField(Support::ToolKeys::Compiler,
                               tr("Free Pascal compiler (fpc)"),
                               tr("fpc executable used for builds; empty = PATH")),
            Support::pathField(Support::ToolKeys::LanguageServer,
                               tr("Language server (pasls)"),
                               tr("pasls executable; empty = PATH")),
            Support::pathField(Support::ToolKeys::Formatter,
                               tr("Formatter (pasfmt / jcf / ptop)"),
                               tr("Formatter executable; empty = PATH")),
        };
        schema.groups.append(tools);

        LightCpp::Plugin::PluginSettingGroup build;
        build.title = tr("Build and run");
        build.fields = {
            Support::choiceField(
                Support::ToolKeys::BuildOptimize, tr("Optimization"),
                {QStringLiteral("auto"), QStringLiteral("debug"),
                 QStringLiteral("release")},
                QStringLiteral("auto"),
                tr("auto follows the selected build configuration")),
            Support::choiceField(
                Support::ToolKeys::BuildStandard, tr("Compiler mode"),
                {QStringLiteral("default"), QStringLiteral("fpc"),
                 QStringLiteral("objfpc"), QStringLiteral("delphi"),
                 QStringLiteral("tp")},
                QStringLiteral("default"),
                tr("fpc -M; default is objfpc (delphi for .dpr)")),
            Support::textField(Support::ToolKeys::BuildTarget,
                               tr("Target platform"), QString(),
                               tr("OS/CPU, for example linux/x86_64; "
                                  "empty = host")),
            Support::multilineField(
                Support::ToolKeys::BuildArgs, tr("Extra build arguments"),
                QString(), tr("One argument per line")),
            Support::multilineField(Support::ToolKeys::BuildEnv,
                                    tr("Environment variables"), QString(),
                                    tr("NAME=value per line")),
        };
        schema.groups.append(build);

        LightCpp::Plugin::PluginSettingGroup run;
        run.title = tr("Run");
        run.fields = {Support::multilineField(
            Support::ToolKeys::RunArgs, tr("Program arguments"), QString(),
            tr("Arguments passed to the compiled program, one per line"))};
        schema.groups.append(run);

        LightCpp::Plugin::PluginSettingGroup server;
        server.title = tr("Language server");
        server.fields = {Support::multilineField(
            Support::ToolKeys::ServerArgs, tr("Extra arguments"), QString(),
            tr("One argument per line"))};
        schema.groups.append(server);
        return schema;
    }

    // --- ProjectCreator ----------------------------------------------------
    QList<LightCpp::Plugin::ProjectTemplate> templates() const override
    {
        LightCpp::Plugin::ProjectTemplate item;
        item.id = QStringLiteral("pascal-program");
        item.name = tr("Free Pascal / Object Pascal program");
        item.description = tr("A main.lpr program that builds with fpc; add "
                              "units as .pas files.");
        item.defaultProjectName = QStringLiteral("pascal-app");
        item.descriptorFileName = QStringLiteral("main.lpr");
        return {item};
    }

    QString createProject(const QString& targetDirectory,
                          const QString& templateId,
                          const QString& projectName, QString* error) override
    {
        Q_UNUSED(templateId);
        QString name = Support::normalizedName(projectName,
                                               QStringLiteral("pascal-app"));
        for (QChar& c : name) {
            if (!c.isLetterOrNumber() && c != QLatin1Char('_')) {
                c = QLatin1Char('_');
            }
        }
        if (name.isEmpty() || name.front().isDigit()) {
            name.prepend(QLatin1Char('p'));
        }
        const QString main =
            QStringLiteral("program %1;\n"
                           "{$mode objfpc}{$H+}\n\n"
                           "begin\n"
                           "  writeln('Hello, world!');\n"
                           "end.\n")
                .arg(name);
        QString writeError;
        const QString path =
            QDir(targetDirectory).filePath(QStringLiteral("main.lpr"));
        if (!Support::writeTextFile(path, main, &writeError)) {
            if (error != nullptr) {
                *error = writeError;
            }
            return {};
        }
        return QFileInfo(path).absoluteFilePath();
    }

private:
    void log(const QString& message)
    {
        if (services_ != nullptr) {
            services_->log(message);
        }
    }

    LightCpp::Plugin::IdeServices* services_ = nullptr;
    PascalProject project_;
    PascalFormatter formatter_;
    PascalDiagnosticsParser diagnostics_;
};

}  // namespace LightCpp::Plugin::Pascal

#include "PascalBackend.moc"
