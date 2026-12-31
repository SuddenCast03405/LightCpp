// CompileCommandsPlugin — compile_commands.json as a project backend.
//
// Opening a compile_commands.json previously gave a read-only view: the IDE
// indexed the file list but had no way to produce the database. This plugin
// opens the file as a project, owns a settings page (generator, build
// directory, output path, extra generator arguments) and registers the
// "Generate compile_commands.json" command, which runs CMake or Ninja through
// IdeServices::runProcess() and writes the result to the configured path.

#include "CompileCommandsFormat.hpp"

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"
#include "LanguageToolSettings.hpp"
#include "PluginSettingsIo.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QPointer>

namespace LightCpp::Plugins::CompileCommands {

namespace {
constexpr const char* kPluginId = "compile-commands";
constexpr const char* kCommandId = "compileCommands.generate";
}  // namespace

class CompileCommandsPlugin final : public QObject,
                                    public LightCpp::Plugin::Plugin,
                                    public LightCpp::Plugin::ProjectBackend,
                                    public LightCpp::Plugin::SettingsSchemaProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ProjectBackend
                     LightCpp::Plugin::SettingsSchemaProvider)

public:
    QString name() const override { return QStringLiteral("CompileCommandsPlugin"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ == nullptr) {
            return true;
        }
        services_->registerCommand(
            name(), QString::fromLatin1(kCommandId),
            tr("Generate compile_commands.json"), QString(),
            [this]() { generate(); });
        services_->log(tr("compile_commands.json support ready "
                          "(open, settings, generate command)."));
        return true;
    }

    void shutdown() override
    {
        if (services_ != nullptr) {
            services_->removePluginCommands(name());
        }
        services_ = nullptr;
        open_ = false;
        sourceDir_.clear();
    }

    // --- ProjectBackend ----------------------------------------------------
    bool canOpenProject(const QString& filePath) const override
    {
        return QFileInfo(filePath).fileName().compare(
                   QLatin1String("compile_commands.json"),
                   Qt::CaseInsensitive)
               == 0;
    }

    QString projectFilter() const override
    {
        return tr("Compilation database (compile_commands.json)");
    }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        const QFileInfo info(filePath);
        if (!info.isFile()) {
            if (error != nullptr) {
                *error = tr("compile_commands.json not found: %1")
                             .arg(QDir::toNativeSeparators(filePath));
            }
            return false;
        }
        QString readError;
        const QString text = Support::readTextFile(info.absoluteFilePath(), &readError);
        if (text.isEmpty()) {
            if (error != nullptr) {
                *error = readError.isEmpty()
                             ? tr("compile_commands.json is empty.")
                             : readError;
            }
            return false;
        }
        const DatabaseSummary database = parseCompileDatabase(text.toUtf8());
        if (!database.ok) {
            if (error != nullptr) {
                *error = database.error;
            }
            return false;
        }
        open_ = true;
        sourceDir_ = info.absolutePath();
        if (summary != nullptr) {
            *summary = {};
            summary->filePath = info.absoluteFilePath();
            summary->projectDir = sourceDir_;
            summary->name = QFileInfo(sourceDir_).fileName();
            summary->formatName = tr("compile_commands.json");
            summary->targetLabel =
                tr("Compilation database (%1 entries)").arg(database.entryCount);
            summary->unitCount = database.entryCount;
            summary->buildUnitCount = database.entryCount;
            summary->producesExecutable = false;
        }
        if (services_ != nullptr) {
            services_->log(tr("Opened compilation database %1 (%2 entries).")
                               .arg(QDir::toNativeSeparators(info.absoluteFilePath()))
                               .arg(database.entryCount));
        }
        return true;
    }

    QList<LightCpp::Plugin::BuildStep>
    configureSteps(const LightCpp::Plugin::BuildRequest&) override
    {
        // A compilation database describes how each file is compiled; there
        // is nothing to configure. Generation goes through the command.
        return {};
    }

    QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest&) override
    {
        return {};
    }

    // --- SettingsSchemaProvider -------------------------------------------
    [[nodiscard]] LightCpp::Plugin::PluginSettingsSchema
    settingsSchema() const override
    {
        namespace S = LightCpp::Plugins::Support;
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("compile_commands.json");
        schema.category = tr("Build");
        schema.order = 130;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup database;
        database.title = tr("Database generation");
        database.description = tr(
            "How \"Generate compile_commands.json\" produces the database. "
            "Auto uses CMake when the project has a CMakeLists.txt, otherwise "
            "Ninja when the build directory has a build.ninja.");
        database.fields = {
            S::choiceField("database.generator", tr("Generator"),
                           {QStringLiteral("auto"), QStringLiteral("cmake"),
                            QStringLiteral("ninja")},
                           QStringLiteral("auto"),
                           tr("Generator used to export the compilation "
                              "database")),
            S::pathField("database.buildDir", tr("Build directory"),
                         tr("CMake build tree / directory holding build.ninja; "
                            "empty = the project folder"),
                         QStringLiteral("build")),
            S::textField("database.output", tr("Output file"),
                         QString(),
                         tr("Where the database is written; relative to the "
                            "project folder, empty = compile_commands.json"),
                         QStringLiteral("compile_commands.json")),
            S::multilineField("generate.args", tr("Extra generator arguments"),
                              QString(),
                              tr("One argument per line, appended to cmake or "
                                 "ninja.")),
        };
        schema.groups.append(database);
        return schema;
    }

private:
    /// Runs the generation plan and writes the database. Every failure path
    /// reports to the "Compile Commands" output channel and the Plugins log,
    /// because the command itself has no other UI surface.
    void generate()
    {
        if (services_ == nullptr) {
            return;
        }
        QString projectDir = services_->activeProjectPath().trimmed();
        if (projectDir.isEmpty()) {
            projectDir = sourceDir_;
        }
        const QString channel = tr("Compile Commands");
        const auto report = [this, &channel](const QString& message) {
            if (services_ == nullptr) {
                return;
            }
            services_->log(QStringLiteral("[compile-commands] ") + message);
            services_->appendOutput(channel, message + QStringLiteral("\n"));
        };
        if (projectDir.isEmpty()) {
            report(tr("Open a compile_commands.json project (or a project "
                      "folder) before generating."));
            return;
        }

        const QJsonObject values = Support::readPluginSettings(
            services_, QString::fromLatin1(kPluginId));
        const GenerationPlan plan = planGeneration(
            projectDir,
            parseGenerator(Support::settingsText(values, "database.generator")),
            Support::settingsText(values, "database.buildDir"),
            Support::settingsText(values, "database.output"),
            Support::settingsLines(values, "generate.args"));
        if (!plan.error.isEmpty()) {
            report(plan.error);
            return;
        }

        LightCpp::Plugin::ProcessRequest request;
        request.program = plan.program;
        request.arguments = plan.arguments;
        request.workingDirectory = plan.workingDirectory;
        request.timeoutMs = 10 * 60 * 1000;
        report(tr("Running: %1 %2").arg(plan.program,
                                        plan.arguments.join(QLatin1Char(' '))));

        QPointer<CompileCommandsPlugin> self(this);
        services_->runProcess(
            name(), request,
            [self, plan, channel](const LightCpp::Plugin::ProcessResult& result) {
                if (self.isNull() || self->services_ == nullptr) {
                    return;
                }
                auto* services = self->services_;
                const auto say = [services, &channel](const QString& message) {
                    services->log(QStringLiteral("[compile-commands] ") + message);
                    services->appendOutput(channel, message + QStringLiteral("\n"));
                };
                if (!result.started) {
                    say(self->tr("Could not start %1: %2")
                            .arg(plan.program, result.error));
                    return;
                }
                if (result.timedOut) {
                    say(self->tr("%1 timed out while generating the database.")
                            .arg(plan.program));
                    return;
                }
                if (result.exitCode != 0) {
                    say(self->tr("%1 failed (exit %2).")
                            .arg(plan.program)
                            .arg(result.exitCode));
                    const QString stderrText =
                        QString::fromUtf8(result.standardError).trimmed();
                    if (!stderrText.isEmpty()) {
                        services->appendOutput(channel,
                                               stderrText + QStringLiteral("\n"));
                    }
                    return;
                }

                QByteArray data;
                const bool writesData = plan.captureStdout || !plan.copyFrom.isEmpty();
                if (plan.captureStdout) {
                    data = result.standardOutput;
                } else if (!plan.copyFrom.isEmpty()) {
                    QString readError;
                    if (!services->readFile(plan.copyFrom, &data, &readError)) {
                        say(self->tr("Generation succeeded but %1 could not be "
                                     "read: %2")
                                .arg(QDir::toNativeSeparators(plan.copyFrom),
                                     readError));
                        return;
                    }
                }
                if (writesData) {
                    QString writeError;
                    if (!services->writeFile(plan.outputPath, data, &writeError)) {
                        say(self->tr("Could not write %1: %2")
                                .arg(QDir::toNativeSeparators(plan.outputPath),
                                     writeError));
                        return;
                    }
                }
                const DatabaseSummary database = parseCompileDatabase(data);
                if (writesData && !database.ok) {
                    say(self->tr("Wrote %1 but it is not a usable compilation "
                                 "database: %2")
                            .arg(QDir::toNativeSeparators(plan.outputPath),
                                 database.error));
                    return;
                }
                say(database.ok
                        ? self->tr("Wrote %1 (%2 entries).")
                              .arg(QDir::toNativeSeparators(plan.outputPath))
                              .arg(database.entryCount)
                        : self->tr("Generated %1 in the build directory.")
                              .arg(QStringLiteral("compile_commands.json")));
            });
    }

    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    QString sourceDir_;
};

}  // namespace LightCpp::Plugins::CompileCommands

#include "CompileCommandsPlugin.moc"
