// ZigBackend — Zig build support for LightC++.
//
// build.zig is a program, not a declarative project file, so the backend
// reads just enough of it to know whether a runnable artifact is declared
// and what it is called. The build itself always runs `zig build`; the
// standard optimize option maps Debug/Release onto -Doptimize.

#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"
#include "KeywordHighlighter.hpp"
#include "LanguageDiagnostics.hpp"
#include "LanguageFormatting.hpp"
#include "LanguageToolSettings.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextDocument>

namespace LightCpp::Plugins::Zig {

class ZigBackend final : public QObject,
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
    Q_INTERFACES(LightCpp::Plugin::Plugin
                 LightCpp::Plugin::ProjectBackend
                 LightCpp::Plugin::SyntaxHighlighterProvider
                 LightCpp::Plugin::LanguageServerProvider
                 LightCpp::Plugin::ProjectCreator
                 LightCpp::Plugin::SettingsSchemaProvider
                 LightCpp::Plugin::DocumentFormatter
                 LightCpp::Plugin::DiagnosticsParser)

    /// The id the IDE files this plugin's settings under.
    static constexpr const char* kPluginId = "zig";

public:
    QString name() const override { return QStringLiteral("ZigProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("Zig project support ready (build.zig / build.zig.zon)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    bool canOpenProject(const QString& filePath) const override
    {
        const QString fileName = QFileInfo(filePath).fileName();
        return fileName.compare(QLatin1String("build.zig"),
                                Qt::CaseInsensitive)
                   == 0
               || fileName.compare(QLatin1String("build.zig.zon"),
                                   Qt::CaseInsensitive)
                      == 0;
    }

    QString projectFilter() const override
    {
        return tr("Zig project (build.zig build.zig.zon)");
    }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        reset();

        const QString absolute = QFileInfo(filePath).absoluteFilePath();
        const QString fileName = QFileInfo(absolute).fileName();
        const QString dir = QFileInfo(absolute).absolutePath();
        const bool manifest =
            fileName.compare(QLatin1String("build.zig.zon"),
                             Qt::CaseInsensitive) == 0;
        QString readError;
        const QString text = Support::readTextFile(absolute, &readError);
        if (text.isEmpty()) {
            if (error != nullptr) {
                *error = readError.isEmpty()
                             ? (manifest ? tr("build.zig.zon is empty.")
                                         : tr("build.zig is empty."))
                             : readError;
            }
            return false;
        }

        // A package manifest does not declare artifacts; the build script
        // next to it does. Read that when it exists, otherwise open the
        // package as a non-runnable Zig project.
        QString buildText;
        if (manifest) {
            QString buildError;
            buildText = Support::readTextFile(
                QDir(dir).filePath(QStringLiteral("build.zig")), &buildError);
        } else {
            buildText = text;
        }

        const QString dirName = QFileInfo(dir).fileName();

        QString artifactName;
        bool executable = false;
        bool library = false;
        parseArtifacts(buildText, &artifactName, &executable, &library);
        if (artifactName.isEmpty()) {
            artifactName = dirName.isEmpty() ? QStringLiteral("app") : dirName;
        }

        projectDir_ = dir;
        projectFile_ = absolute;
        artifactName_ = artifactName;
        hasExecutable_ = executable;
        sourceCount_ = Support::countFilesWithSuffix(dir, {QStringLiteral("zig")});
        open_ = true;

        if (summary != nullptr) {
            *summary = {};
            summary->filePath = absolute;
            summary->projectDir = dir;
            summary->name = artifactName;
            summary->formatName = tr("Zig");
            summary->targetLabel = executable ? tr("Zig executable")
                                              : (library ? tr("Zig library")
                                                         : tr("Zig project"));
            summary->outputPath = executable ? outputPath(QStringLiteral("Debug"))
                                             : QString();
            summary->unitCount = sourceCount_;
            summary->buildUnitCount = sourceCount_;
            summary->producesExecutable = executable;
        }

        log(tr("Opened Zig project \"%1\" (%2).")
                .arg(artifactName,
                     executable ? tr("executable") : tr("no executable declared")));
        return true;
    }

    // --- SettingsSchemaProvider -------------------------------------------
    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Zig Tools");
        schema.category = tr("Languages");
        schema.order = 200;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup tools;
        tools.title = tr("Tools");
        tools.description = tr("Executables this plugin starts. Empty means "
                                "the plugin resolves the tool from PATH.");
        tools.fields = {
            Support::pathField(Support::ToolKeys::Compiler,
                               tr("Zig compiler (zig)"),
                               tr("zig executable used for builds; empty = PATH")),
            Support::pathField(Support::ToolKeys::Formatter,
                               tr("Formatter (zig fmt)"),
                               tr("zig executable used by Format Document; empty = PATH")),
            Support::pathField(Support::ToolKeys::LanguageServer,
                               tr("Language server (zls)"),
                               tr("zls executable; empty = PATH")),
        };
        schema.groups.append(tools);

        LightCpp::Plugin::PluginSettingGroup build;
        build.title = tr("Build");
        build.fields = {
            Support::choiceField(
                Support::ToolKeys::BuildOptimize, tr("Optimization"),
                {QStringLiteral("auto"), QStringLiteral("Debug"),
                 QStringLiteral("ReleaseSafe"), QStringLiteral("ReleaseFast"),
                 QStringLiteral("ReleaseSmall")},
                QStringLiteral("auto"),
                tr("auto picks ReleaseFast for a Release build, Debug otherwise")),
            Support::textField(Support::ToolKeys::BuildTarget,
                               tr("Target platform"), QString(),
                               tr("Passed as -Dtarget; empty = host")),
            Support::multilineField(
                Support::ToolKeys::BuildArgs, tr("Extra build arguments"),
                QString(), tr("One argument per line")),
            Support::multilineField(Support::ToolKeys::BuildEnv,
                                    tr("Environment variables"), QString(),
                                    tr("NAME=value per line")),
        };
        schema.groups.append(build);

        LightCpp::Plugin::PluginSettingGroup server;
        server.title = tr("Language server");
        server.fields = {Support::multilineField(
            Support::ToolKeys::ServerArgs, tr("Extra arguments"), QString(),
            tr("One argument per line"))};
        schema.groups.append(server);
        return schema;
    }

    QList<LightCpp::Plugin::BuildStep>
    configureSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        Q_UNUSED(request);
        return {};
    }

    [[nodiscard]] QString outputPath(const QString& configuration) const override
    {
        Q_UNUSED(configuration);  // zig-out/bin is shared by all optimize modes.
        if (!open_ || !hasExecutable_) {
            return {};
        }
        return QDir(projectDir_).filePath(QStringLiteral("zig-out/bin/") + artifactName_
                                          + Support::hostExecutableSuffix());
    }

    QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        if (!open_) {
            return {};
        }
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));
        const QString zig =
            Support::resolveTool(tool.compiler, {QStringLiteral("zig")});
        if (zig.isEmpty()) {
            log(tr("Cannot build: the Zig compiler (zig) was not found on PATH."));
            return {};
        }

        QString optimize = tool.optimize;
        if (optimize.isEmpty()
            || optimize.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0) {
            optimize = request.configuration.contains(QLatin1String("release"),
                                                      Qt::CaseInsensitive)
                           ? QStringLiteral("ReleaseFast")
                           : QStringLiteral("Debug");
        }
        QStringList arguments;
        arguments << QStringLiteral("build")
                  << (QStringLiteral("-Doptimize=") + optimize);
        if (!tool.target.isEmpty()) {
            arguments << (QStringLiteral("-Dtarget=") + tool.target);
        }
        arguments << tool.buildArgs;

        LightCpp::Plugin::BuildStep step;
        step.program = zig;
        step.arguments = arguments;
        step.environment = tool.environment;
        step.workingDirectory = projectDir_;
        step.label = tr("zig build (%1)").arg(request.configuration);
        return {step};
    }

    // --- SyntaxHighlighterProvider -----------------------------------------
    QString languageId() const override { return QStringLiteral("zig"); }
    QString displayName() const override { return QStringLiteral("Zig"); }
    QStringList filePatterns() const override
    {
        // .zon is Zig's package manifest: the formatter claims it, so the
        // highlighter must too — one provider answers both questions.
        return {QStringLiteral("*.zig"), QStringLiteral("*.zon")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        Support::KeywordHighlighter::Spec spec;
        spec.keywords = {
            QStringLiteral("align"), QStringLiteral("and"),
            QStringLiteral("anytype"), QStringLiteral("asm"),
            QStringLiteral("async"), QStringLiteral("await"),
            QStringLiteral("break"), QStringLiteral("catch"),
            QStringLiteral("comptime"), QStringLiteral("const"),
            QStringLiteral("continue"), QStringLiteral("defer"),
            QStringLiteral("else"), QStringLiteral("enum"),
            QStringLiteral("errdefer"), QStringLiteral("error"),
            QStringLiteral("export"), QStringLiteral("extern"),
            QStringLiteral("fn"), QStringLiteral("for"),
            QStringLiteral("if"), QStringLiteral("inline"),
            QStringLiteral("noalias"), QStringLiteral("nosuspend"),
            QStringLiteral("opaque"), QStringLiteral("or"),
            QStringLiteral("orelse"), QStringLiteral("packed"),
            QStringLiteral("pub"), QStringLiteral("resume"),
            QStringLiteral("return"), QStringLiteral("struct"),
            QStringLiteral("suspend"), QStringLiteral("switch"),
            QStringLiteral("test"), QStringLiteral("threadlocal"),
            QStringLiteral("try"), QStringLiteral("union"),
            QStringLiteral("unreachable"), QStringLiteral("usingnamespace"),
            QStringLiteral("var"), QStringLiteral("while")};
        spec.types = {QStringLiteral("bool"), QStringLiteral("void"),
                      QStringLiteral("noreturn"), QStringLiteral("type"),
                      QStringLiteral("anyerror"), QStringLiteral("comptime_int"),
                      QStringLiteral("comptime_float"), QStringLiteral("usize"),
                      QStringLiteral("isize"), QStringLiteral("u8"),
                      QStringLiteral("u16"), QStringLiteral("u32"),
                      QStringLiteral("u64"), QStringLiteral("i8"),
                      QStringLiteral("i16"), QStringLiteral("i32"),
                      QStringLiteral("i64"), QStringLiteral("f16"),
                      QStringLiteral("f32"), QStringLiteral("f64"),
                      QStringLiteral("f128")};
        spec.lineComment = QStringLiteral("//");
        return new Support::KeywordHighlighter(document, spec);
    }

    // --- LanguageServerProvider -------------------------------------------
    QString id() const override { return QStringLiteral("zls"); }
    int priority() const override { return 10; }
    bool isAvailable() const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        return Support::configuredToolAvailable(tool.languageServer,
                                                {QStringLiteral("zls")});
    }
    LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext& context) const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        LightCpp::Plugin::LanguageServerLaunch out;
        out.id = id();
        // Resolve the plugin's own server: context.toolPath carries the
        // host's C/C++ clangd/ccls choice and must never override zls.
        out.program = Support::resolveTool(tool.languageServer,
                                           {QStringLiteral("zls")});
        out.arguments = tool.serverArgs;
        out.languageId = languageId();
        out.settings = context.settings;
        return out;
    }

    // --- ProjectCreator ----------------------------------------------------
    QList<LightCpp::Plugin::ProjectTemplate> templates() const override
    {
        LightCpp::Plugin::ProjectTemplate item;
        item.id = QStringLiteral("zig-exe");
        item.name = tr("Zig executable");
        item.description = tr("A build.zig project with src/main.zig.");
        item.defaultProjectName = QStringLiteral("zig-app");
        item.descriptorFileName = QStringLiteral("build.zig");
        return {item};
    }
    QString createProject(const QString& targetDirectory,
                          const QString& templateId, const QString& projectName,
                          QString* error) override
    {
        Q_UNUSED(templateId);
        const QString name = Support::normalizedName(projectName,
                                                     QStringLiteral("zig-app"));
        const QString build =
            QStringLiteral(
                "const std = @import(\"std\");\n\n"
                "pub fn build(b: *std.Build) void {\n"
                "    const target = b.standardTargetOptions(.{});\n"
                "    const optimize = b.standardOptimizeOption(.{});\n\n"
                "    const exe = b.addExecutable(.{\n"
                "        .name = \"%1\",\n"
                "        .root_source_file = b.path(\"src/main.zig\"),\n"
                "        .target = target,\n"
                "        .optimize = optimize,\n"
                "    });\n"
                "    b.installArtifact(exe);\n\n"
                "    const run_cmd = b.addRunArtifact(exe);\n"
                "    run_cmd.step.dependOn(b.getInstallStep());\n"
                "    const run_step = b.step(\"run\", \"Run the app\");\n"
                "    run_step.dependOn(&run_cmd.step);\n"
                "}\n")
                .arg(name);
        const QString main =
            QStringLiteral(
                "const std = @import(\"std\");\n\n"
                "pub fn main() !void {\n"
                "    std.debug.print(\"Hello, world!\\n\", .{});\n"
                "}\n");
        QString writeError;
        if (!Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("build.zig")),
                build, &writeError)
            || !Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("src/main.zig")),
                main, &writeError)) {
            if (error != nullptr) {
                *error = writeError;
            }
            return {};
        }
        return QFileInfo(
                   QDir(targetDirectory).filePath(QStringLiteral("build.zig")))
            .absoluteFilePath();
    }

    // --- DocumentFormatter -------------------------------------------------
    [[nodiscard]] bool isAvailable(
        const LightCpp::Plugin::FormatOptions& options) const override
    {
        return formatter_.isAvailable(options);
    }
    [[nodiscard]] LightCpp::Plugin::FormatCommand commandForBuffer(
        const QString& filePath,
        const LightCpp::Plugin::FormatOptions& options) const override
    {
        return formatter_.commandForBuffer(filePath, options);
    }
    [[nodiscard]] LightCpp::Plugin::FormatCommand commandForFile(
        const QString& filePath,
        const LightCpp::Plugin::FormatOptions& options) const override
    {
        return formatter_.commandForFile(filePath, options);
    }
    [[nodiscard]] bool supportsFormatOnSave() const override
    {
        return formatter_.supportsFormatOnSave();
    }

    // --- DiagnosticsParser -------------------------------------------------
    bool parseLine(const QString& line,
                   LightCpp::Plugin::PluginDiagnostic* out) const override
    {
        return diagnostics_.parseLine(line, out);
    }

private:
    /// Finds the first addExecutable/addStaticLibrary/addSharedLibrary call and
    /// the artifact name it declares. Both the current struct-literal API and
    /// the older positional API are recognised.
    static void parseArtifacts(const QString& text, QString* name, bool* executable,
                               bool* library)
    {
        const QString newExecutable = QStringLiteral(
            "addExecutable\\s*\\([\\s\\S]{0,600}?\\.name\\s*=\\s*\"([^\"]+)\"");
        const QString oldExecutable =
            QStringLiteral("addExecutable\\s*\\(\\s*\"([^\"]+)\"");
        const QString newLibrary = QStringLiteral(
            "add(?:Static|Shared)?Library\\s*\\([\\s\\S]{0,600}?\\.name\\s*=\\s*\"([^\"]+)\"");
        const QString oldLibrary = QStringLiteral(
            "add(?:Static|Shared)?Library\\s*\\(\\s*\"([^\"]+)\"");

        const QRegularExpression::PatternOptions options =
            QRegularExpression::DotMatchesEverythingOption;

        for (const QString& patternText : {newExecutable, oldExecutable}) {
            const QRegularExpression pattern(patternText, options);
            const QRegularExpressionMatch match = pattern.match(text);
            if (match.hasMatch()) {
                *name = match.captured(1);
                *executable = true;
                return;
            }
        }
        for (const QString& patternText : {newLibrary, oldLibrary}) {
            const QRegularExpression pattern(patternText, options);
            const QRegularExpressionMatch match = pattern.match(text);
            if (match.hasMatch()) {
                *name = match.captured(1);
                *library = true;
                return;
            }
        }
    }

    void log(const QString& message)
    {
        if (services_ != nullptr) {
            services_->log(message);
        }
    }

    void reset()
    {
        open_ = false;
        projectFile_.clear();
        projectDir_.clear();
        artifactName_.clear();
        hasExecutable_ = false;
        sourceCount_ = 0;
    }

    // Formatting and diagnostics are data tables (Support/Language*.hpp);
    // this plugin only contributes the entries for its language.
    Support::ToolFormatter formatter_{
        QStringLiteral("zig"), Support::zigFormatterSpecs(), [this] {
            return Support::loadLanguageToolSettings(
                       services_, QString::fromLatin1(kPluginId))
                .formatter;
        }};
    Support::ToolDiagnosticsParser diagnostics_{
        QStringLiteral("zig"), Support::zigDiagnosticGrammars()};
    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    QString projectFile_;
    QString projectDir_;
    QString artifactName_;
    bool hasExecutable_ = false;
    int sourceCount_ = 0;
};

}  // namespace LightCpp::Plugins::Zig

#include "ZigBackend.moc"
