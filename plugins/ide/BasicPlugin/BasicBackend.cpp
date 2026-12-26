// BasicBackend — BASIC / FreeBASIC support for LightC++.
//
// FreeBASIC has no project descriptor, so the entry `.bas` file is the
// project. fbc compiles it to an executable in the project directory; the
// compiler is also the source of the build diagnostics and the same command
// line is what Run Project starts. freebasicd provides the language server
// and fbformat the formatter, both through the same interfaces the C/C++
// plugins use.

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

#include "BasicDiagnosticsParser.hpp"
#include "BasicFormatter.hpp"
#include "BasicProject.hpp"
#include "BasicSyntaxHighlighter.hpp"

namespace LightCpp::Plugin::Basic {

namespace Support = LightCpp::Plugins::Support;

class BasicBackend final : public QObject,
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

    static constexpr const char* kPluginId = "basic";

public:
    QString name() const override { return QStringLiteral("BasicProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("BASIC/FreeBASIC support ready "
                              "(*.bas / *.bi / *.fbas, fbc)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    // --- ProjectBackend ---------------------------------------------------
    bool canOpenProject(const QString& filePath) const override
    {
        return BasicProject::canOpen(filePath);
    }

    QString projectFilter() const override
    {
        return tr("FreeBASIC program (*.bas *.fbas)");
    }

    int descriptorPriority() const override { return 55; }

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
            summary->formatName = tr("FreeBASIC");
            summary->targetLabel = tr("FreeBASIC program");
            summary->outputPath = project_.outputFile;
            summary->unitCount = project_.sourceCount;
            summary->buildUnitCount = project_.sourceCount;
            summary->producesExecutable = project_.executable;
            summary->runArguments = tool.runArgs;
        }

        if (services_ != nullptr) {
            const QString fbc = Support::resolveTool(
                tool.compiler, {QStringLiteral("fbc"), QStringLiteral("fbc64"),
                                QStringLiteral("fbc32")});
            services_->log(
                fbc.isEmpty()
                    ? tr("Opened FreeBASIC program \"%1\", but fbc was not "
                         "found on PATH; Build and Run stay unavailable.")
                          .arg(project_.name)
                    : tr("Opened FreeBASIC program \"%1\" (entry: %2).")
                          .arg(project_.name,
                               QFileInfo(project_.entryFile).fileName()));
        }
        return true;
    }

    QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        if (!project_.executable || project_.projectDir.isEmpty()) {
            return {};
        }
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));
        const QString fbc = Support::resolveTool(
            tool.compiler, {QStringLiteral("fbc"), QStringLiteral("fbc64"),
                            QStringLiteral("fbc32")});
        if (fbc.isEmpty()) {
            log(tr("Cannot build: the FreeBASIC compiler (fbc) was not found "
                   "on PATH."));
            return {};
        }

        LightCpp::Plugin::BuildStep step;
        step.program = fbc;
        step.arguments = project_.buildArguments(tool, request.configuration);
        step.environment = tool.environment;
        step.workingDirectory = project_.projectDir;
        step.label = tr("fbc %1 (%2)")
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
    QString languageId() const override { return QStringLiteral("basic"); }
    QString displayName() const override { return tr("BASIC"); }
    QString displayNameForFile(const QString& path) const override
    {
        const QString suffix = QFileInfo(path).suffix().toLower();
        if (suffix == QLatin1String("bi")) {
            return tr("BASIC header");
        }
        return displayName();
    }
    QStringList filePatterns() const override
    {
        return {QStringLiteral("*.bas"), QStringLiteral("*.bi"),
                QStringLiteral("*.fbas")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        if (document == nullptr) {
            return nullptr;
        }
        return new BasicSyntaxHighlighter(document);
    }

    // --- LanguageServerProvider -------------------------------------------
    QString id() const override { return QStringLiteral("freebasicd"); }
    int priority() const override { return 10; }
    bool isAvailable() const override
    {
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));
        return Support::configuredToolAvailable(
            tool.languageServer, {QStringLiteral("freebasicd")});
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
                                 {QStringLiteral("freebasicd")});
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
        schema.title = tr("BASIC Toolchains");
        schema.category = tr("Languages");
        schema.order = 200;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup tools;
        tools.title = tr("Toolchains");
        tools.description = tr("Executables this plugin starts. Empty means "
                               "the plugin resolves the tool from PATH.");
        tools.fields = {
            Support::pathField(Support::ToolKeys::Compiler,
                               tr("FreeBASIC compiler (fbc)"),
                               tr("fbc executable used for builds; empty = PATH")),
            Support::pathField(Support::ToolKeys::LanguageServer,
                               tr("Language server (freebasicd)"),
                               tr("freebasicd executable; empty = PATH")),
            Support::pathField(Support::ToolKeys::Formatter,
                               tr("Formatter (fbformat)"),
                               tr("fbformat executable; empty = PATH")),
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
                Support::ToolKeys::BuildStandard, tr("Dialect"),
                {QStringLiteral("default"), QStringLiteral("fb"),
                 QStringLiteral("fblite"), QStringLiteral("qb"),
                 QStringLiteral("deprecated")},
                QStringLiteral("default"),
                tr("fbc -lang; default follows a #lang directive or fb")),
            Support::textField(Support::ToolKeys::BuildTarget,
                               tr("Target platform"), QString(),
                               tr("fbc -target, for example linux-x86_64; "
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
        item.id = QStringLiteral("freebasic-console");
        item.name = tr("FreeBASIC console program");
        item.description = tr("A main.bas that prints a greeting and builds "
                              "with fbc.");
        item.defaultProjectName = QStringLiteral("basic-app");
        item.descriptorFileName = QStringLiteral("main.bas");
        return {item};
    }

    QString createProject(const QString& targetDirectory,
                          const QString& templateId,
                          const QString& projectName, QString* error) override
    {
        Q_UNUSED(templateId);
        Q_UNUSED(projectName);  // BASIC programs carry no project name.
        const QString main =
            QStringLiteral("/' FreeBASIC console application '/\n"
                           "print \"Hello, world!\"\n"
                           "sleep\n");
        QString writeError;
        const QString path =
            QDir(targetDirectory).filePath(QStringLiteral("main.bas"));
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
    BasicProject project_;
    BasicFormatter formatter_;
    BasicDiagnosticsParser diagnostics_;
};

}  // namespace LightCpp::Plugin::Basic

#include "BasicBackend.moc"
