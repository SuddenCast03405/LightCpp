// CustomCommandPlugin — a user-defined build command outside any standard
// build system.
//
// The settings page holds the shell command line, working directory, timeout
// and extra environment variables. The plugin registers the
// "customCommand.run" command, which runs the configured line through the
// host's process service: /bin/sh -c on POSIX, cmd.exe /c on Windows. The
// manifest declares process.execute so the host's permission gate lets the
// call through.

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LanguageToolSettings.hpp"
#include "PluginSettingsIo.hpp"

#include <QDir>
#include <QJsonObject>
#include <QPointer>

namespace LightCpp::Plugins::CustomCommand {

namespace {
constexpr const char* kPluginId = "custom-command";
constexpr const char* kCommandId = "customCommand.run";
constexpr int kDefaultTimeoutSeconds = 600;
constexpr int kMinTimeoutSeconds = 1;
constexpr int kMaxTimeoutSeconds = 3600;
}  // namespace

class CustomCommandPlugin final : public QObject,
                                  public LightCpp::Plugin::Plugin,
                                  public LightCpp::Plugin::SettingsSchemaProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SettingsSchemaProvider)

public:
    QString name() const override { return QStringLiteral("CustomCommandPlugin"); }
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
            tr("Run custom build command"), QString(),
            [this]() { run(); });
        services_->log(tr("Custom command support ready "
                          "(settings page + customCommand.run)."));
        return true;
    }

    void shutdown() override
    {
        if (services_ != nullptr) {
            services_->removePluginCommands(name());
        }
        services_ = nullptr;
    }

    // --- SettingsSchemaProvider -------------------------------------------
    [[nodiscard]] LightCpp::Plugin::PluginSettingsSchema
    settingsSchema() const override
    {
        namespace S = LightCpp::Plugins::Support;
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Custom Command");
        schema.category = tr("Build");
        schema.order = 135;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup command;
        command.title = tr("Build command");
        command.description = tr(
            "Shell command run by the \"Run custom build command\" plugin "
            "command. POSIX runs it with /bin/sh -c; Windows with cmd.exe /c. "
            "Multiple lines run in order.");
        command.fields = {
            S::multilineField("command.build", tr("Command"), QString(),
                              tr("Shell command line, e.g. make -j4 or "
                                 "cmake --build build"),
                              QStringLiteral("make -j4")),
            S::pathField("command.workingDir", tr("Working directory"),
                         tr("Empty = the active project folder (or this "
                            "project's folder)")),
            S::textField("command.timeoutSeconds", tr("Timeout (seconds)"),
                         QStringLiteral("600"),
                         tr("1 to 3600 seconds; the process is killed when it "
                            "runs longer")),
            S::multilineField("command.env", tr("Environment variables"),
                              QString(),
                              tr("NAME=value per line, added to the inherited "
                                 "environment"),
                              QStringLiteral("CC=gcc")),
        };
        schema.groups.append(command);
        return schema;
    }

private:
    /// Builds the shell invocation for the configured command lines.
    [[nodiscard]] static QString joinForShell(const QStringList& lines)
    {
#ifdef Q_OS_WIN
        // cmd.exe /c takes one command string; chaining with && stops at the
        // first failing line, matching the POSIX "set -e"-like expectation of
        // a build script.
        return lines.join(QStringLiteral(" && "));
#else
        return lines.join(QLatin1Char('\n'));
#endif
    }

    void run()
    {
        if (services_ == nullptr) {
            return;
        }
        const QString channel = tr("Custom Command");
        const auto report = [this, &channel](const QString& message) {
            if (services_ == nullptr) {
                return;
            }
            services_->log(QStringLiteral("[custom-command] ") + message);
            services_->appendOutput(channel, message + QStringLiteral("\n"));
        };

        const QJsonObject values = Support::readPluginSettings(
            services_, QString::fromLatin1(kPluginId));
        const QStringList lines = Support::settingsLines(values, "command.build");
        if (lines.isEmpty()) {
            report(tr("No build command configured. Open Settings -> "
                      "Custom Command and enter the shell command to run."));
            return;
        }

        const QString projectDir = [&]() {
            const QString active = services_->activeProjectPath().trimmed();
            if (!active.isEmpty()) {
                return active;
            }
            const QStringList folders = services_->workspaceFolders();
            return folders.isEmpty() ? QString() : folders.first();
        }();

        const QString workingDirSetting =
            Support::settingsText(values, "command.workingDir");
        QString workingDir;
        if (workingDirSetting.isEmpty()) {
            workingDir = projectDir;
        } else if (QDir::isAbsolutePath(workingDirSetting)) {
            workingDir = QDir::cleanPath(workingDirSetting);
        } else if (!projectDir.isEmpty()) {
            workingDir = QDir::cleanPath(
                QDir(projectDir).filePath(workingDirSetting));
        } else {
            report(tr("Working directory \"%1\" is relative but no project "
                      "folder is open.")
                       .arg(workingDirSetting));
            return;
        }
        if (!workingDir.isEmpty() && !QDir(workingDir).exists()) {
            report(tr("Working directory does not exist: %1")
                       .arg(QDir::toNativeSeparators(workingDir)));
            return;
        }

        int timeoutSeconds = Support::settingsInt(
            values, "command.timeoutSeconds", kDefaultTimeoutSeconds);
        if (timeoutSeconds < kMinTimeoutSeconds) {
            timeoutSeconds = kMinTimeoutSeconds;
        } else if (timeoutSeconds > kMaxTimeoutSeconds) {
            timeoutSeconds = kMaxTimeoutSeconds;
        }

        LightCpp::Plugin::ProcessRequest request;
#ifdef Q_OS_WIN
        request.program = QStringLiteral("cmd.exe");
        request.arguments = {QStringLiteral("/c"), joinForShell(lines)};
#else
        request.program = QStringLiteral("/bin/sh");
        request.arguments = {QStringLiteral("-c"), joinForShell(lines)};
#endif
        request.workingDirectory = workingDir;
        request.timeoutMs = timeoutSeconds * 1000;
        for (const QString& line : Support::settingsLines(values, "command.env")) {
            const qsizetype equals = line.indexOf(QLatin1Char('='));
            if (equals <= 0) {
                continue;
            }
            const QString key = line.left(equals).trimmed();
            if (key.isEmpty()) {
                continue;
            }
            request.environment.append({key, line.mid(equals + 1)});
        }

        report(tr("Running: %1").arg(joinForShell(lines)));
        QPointer<CustomCommandPlugin> self(this);
        services_->runProcess(
            name(), request,
            [self, channel](const LightCpp::Plugin::ProcessResult& result) {
                if (self.isNull() || self->services_ == nullptr) {
                    return;
                }
                auto* services = self->services_;
                const auto say = [services, &channel](const QString& message) {
                    services->log(QStringLiteral("[custom-command] ") + message);
                    services->appendOutput(channel, message + QStringLiteral("\n"));
                };
                if (!result.started) {
                    say(self->tr("Could not start the build command: %1")
                            .arg(result.error));
                    return;
                }
                const QString stdoutText =
                    QString::fromUtf8(result.standardOutput).trimmed();
                const QString stderrText =
                    QString::fromUtf8(result.standardError).trimmed();
                if (!stdoutText.isEmpty()) {
                    services->appendOutput(channel,
                                           stdoutText + QStringLiteral("\n"));
                }
                if (!stderrText.isEmpty()) {
                    services->appendOutput(channel,
                                           stderrText + QStringLiteral("\n"));
                }
                if (result.timedOut) {
                    say(self->tr("Build command timed out and was stopped."));
                    return;
                }
                if (result.exitCode != 0) {
                    say(self->tr("Build command failed (exit %1).")
                            .arg(result.exitCode));
                    return;
                }
                say(self->tr("Build command finished successfully."));
            });
    }

    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::CustomCommand

#include "CustomCommandPlugin.moc"
