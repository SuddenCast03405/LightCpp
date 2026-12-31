// RustBackend — Cargo support for LightC++.
//
// The descriptor is Cargo.toml. The backend reads the handful of keys that
// decide what to build and what to run ([package] name, [[bin]] names,
// [lib], [workspace]); everything else (profiles, dependencies, build
// scripts) is Cargo's business, so the build step is plain `cargo build`.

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
#include <QStandardPaths>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextDocument>

namespace LightCpp::Plugins::Rust {

class RustBackend final : public QObject,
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
    static constexpr const char* kPluginId = "rust";

public:
    QString name() const override { return QStringLiteral("RustProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("Rust/Cargo project support ready (Cargo.toml)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    bool canOpenProject(const QString& filePath) const override
    {
        return QFileInfo(filePath).fileName().compare(QLatin1String("Cargo.toml"),
                                                      Qt::CaseInsensitive)
               == 0;
    }

    QString projectFilter() const override
    {
        return tr("Rust package (Cargo.toml)");
    }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        reset();

        const QString absolute = QFileInfo(filePath).absoluteFilePath();
        QString readError;
        const QString text = Support::readTextFile(absolute, &readError);
        if (text.isEmpty()) {
            if (error != nullptr) {
                *error = readError.isEmpty() ? tr("Cargo.toml is empty.") : readError;
            }
            return false;
        }

        ParsedCargo parsed = parseCargoToml(text);
        const QString dir = QFileInfo(absolute).absolutePath();
        const QString dirName = QFileInfo(dir).fileName();
        if (parsed.packageName.isEmpty()) {
            parsed.packageName = dirName;
        }
        if (parsed.packageName.isEmpty()) {
            if (error != nullptr) {
                *error = tr("Cargo.toml names neither a package nor a usable directory.");
            }
            return false;
        }

        const bool hasSrcMain = QFileInfo(QDir(dir).filePath(QStringLiteral("src/main.rs"))).isFile();
        const bool hasBin = !parsed.binNames.isEmpty()
                            || (parsed.hasPackage && hasSrcMain);
        QString binName;
        if (!parsed.binNames.isEmpty()) {
            binName = parsed.binNames.first();
        } else if (hasSrcMain) {
            binName = parsed.packageName;
        }
        if (binName.isEmpty()) {
            binName = parsed.packageName;
        }

        const bool virtualWorkspace = parsed.hasWorkspace && !parsed.hasPackage;
        projectDir_ = dir;
        projectFile_ = absolute;
        packageName_ = parsed.packageName;
        binName_ = binName;
        hasBinary_ = hasBin && !virtualWorkspace;
        virtualWorkspace_ = virtualWorkspace;
        sourceCount_ = Support::countFilesWithSuffix(
            parsed.hasPackage ? QDir(dir).filePath(QStringLiteral("src")) : dir,
            {QStringLiteral("rs")});
        open_ = true;

        if (summary != nullptr) {
            *summary = {};
            summary->filePath = absolute;
            summary->projectDir = dir;
            summary->name = virtualWorkspace ? dirName : parsed.packageName;
            summary->formatName = tr("Rust (Cargo)");
            if (virtualWorkspace) {
                summary->targetLabel = tr("Cargo workspace");
            } else if (hasBinary_) {
                summary->targetLabel = tr("Rust binary");
            } else {
                summary->targetLabel = tr("Rust library");
            }
            summary->outputPath = hasBinary_ ? binaryPath(QStringLiteral("Debug")) : QString();
            summary->unitCount = sourceCount_;
            summary->buildUnitCount = sourceCount_;
            summary->producesExecutable = hasBinary_;
        }

        log(tr("Opened Cargo %1 \"%2\".")
                .arg(virtualWorkspace ? tr("workspace") : tr("package"),
                     summary != nullptr ? summary->name : parsed.packageName));
        return true;
    }

    // --- SettingsSchemaProvider -------------------------------------------
    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Rust Tools");
        schema.category = tr("Languages");
        schema.order = 200;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup tools;
        tools.title = tr("Tools");
        tools.description = tr("Executables this plugin starts. Empty means "
                                "the plugin resolves the tool from PATH.");
        tools.fields = {
            Support::pathField(Support::ToolKeys::Compiler, tr("Cargo"),
                               tr("cargo executable used for builds; empty = PATH")),
            Support::pathField(Support::ToolKeys::Formatter,
                               tr("Formatter (rustfmt)"),
                               tr("rustfmt executable; empty = PATH")),
            Support::pathField(Support::ToolKeys::LanguageServer,
                               tr("Language server (rust-analyzer)"),
                               tr("rust-analyzer executable; empty = PATH")),
        };
        schema.groups.append(tools);

        LightCpp::Plugin::PluginSettingGroup build;
        build.title = tr("Build");
        build.fields = {
            Support::choiceField(
                Support::ToolKeys::BuildOptimize, tr("Profile"),
                {QStringLiteral("auto"), QStringLiteral("debug"),
                 QStringLiteral("release")},
                QStringLiteral("auto"),
                tr("auto follows the selected build configuration")),
            Support::textField(Support::ToolKeys::BuildFeatures,
                               tr("Features"), QString(),
                               tr("Comma-separated Cargo features")),
            Support::boolField(Support::ToolKeys::BuildNoDefaultFeatures,
                               tr("No default features"),
                               tr("Pass --no-default-features")),
            Support::textField(Support::ToolKeys::BuildTarget,
                               tr("Target triple"), QString(),
                               tr("Passed as --target; empty = host")),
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
        return hasBinary_ ? binaryPath(configuration) : QString();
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
        const QString cargo =
            Support::resolveTool(tool.compiler, {QStringLiteral("cargo")});
        if (cargo.isEmpty()) {
            log(tr("Cannot build: cargo was not found on PATH."));
            return {};
        }

        const bool release =
            Support::wantsRelease(tool.optimize, request.configuration);
        QStringList arguments;
        arguments << QStringLiteral("build");
        if (release) {
            arguments << QStringLiteral("--release");
        }
        if (virtualWorkspace_) {
            arguments << QStringLiteral("--workspace");
        }
        if (!tool.features.isEmpty()) {
            arguments << QStringLiteral("--features")
                      << tool.features.join(QLatin1Char(','));
        }
        if (tool.noDefaultFeatures) {
            arguments << QStringLiteral("--no-default-features");
        }
        if (!tool.target.isEmpty()) {
            arguments << QStringLiteral("--target") << tool.target;
        }
        arguments << tool.buildArgs;

        LightCpp::Plugin::BuildStep step;
        step.program = cargo;
        step.arguments = arguments;
        step.environment = tool.environment;
        step.workingDirectory = projectDir_;
        step.label = virtualWorkspace_
                         ? tr("cargo build --workspace (%1)").arg(request.configuration)
                         : tr("cargo build %1 (%2)")
                               .arg(release ? QStringLiteral("--release") : QString(),
                                    request.configuration)
                               .trimmed();
        return {step};
    }

    // --- SyntaxHighlighterProvider -----------------------------------------
    QString languageId() const override { return QStringLiteral("rust"); }
    QString displayName() const override { return QStringLiteral("Rust"); }
    QStringList filePatterns() const override
    {
        return {QStringLiteral("*.rs")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        Support::KeywordHighlighter::Spec spec;
        spec.keywords = {
            QStringLiteral("as"), QStringLiteral("async"),
            QStringLiteral("await"), QStringLiteral("break"),
            QStringLiteral("const"), QStringLiteral("continue"),
            QStringLiteral("crate"), QStringLiteral("dyn"),
            QStringLiteral("else"), QStringLiteral("enum"),
            QStringLiteral("extern"), QStringLiteral("false"),
            QStringLiteral("fn"), QStringLiteral("for"),
            QStringLiteral("if"), QStringLiteral("impl"),
            QStringLiteral("in"), QStringLiteral("let"),
            QStringLiteral("loop"), QStringLiteral("match"),
            QStringLiteral("mod"), QStringLiteral("move"),
            QStringLiteral("mut"), QStringLiteral("pub"),
            QStringLiteral("ref"), QStringLiteral("return"),
            QStringLiteral("self"), QStringLiteral("Self"),
            QStringLiteral("static"), QStringLiteral("struct"),
            QStringLiteral("super"), QStringLiteral("trait"),
            QStringLiteral("true"), QStringLiteral("type"),
            QStringLiteral("unsafe"), QStringLiteral("use"),
            QStringLiteral("where"), QStringLiteral("while"),
            QStringLiteral("macro_rules")};
        spec.types = {QStringLiteral("i8"), QStringLiteral("i16"),
                      QStringLiteral("i32"), QStringLiteral("i64"),
                      QStringLiteral("i128"), QStringLiteral("isize"),
                      QStringLiteral("u8"), QStringLiteral("u16"),
                      QStringLiteral("u32"), QStringLiteral("u64"),
                      QStringLiteral("u128"), QStringLiteral("usize"),
                      QStringLiteral("f32"), QStringLiteral("f64"),
                      QStringLiteral("bool"), QStringLiteral("char"),
                      QStringLiteral("str"), QStringLiteral("String"),
                      QStringLiteral("Option"), QStringLiteral("Result"),
                      QStringLiteral("Vec"), QStringLiteral("Box")};
        spec.lineComment = QStringLiteral("//");
        spec.blockCommentStart = QStringLiteral("/*");
        spec.blockCommentEnd = QStringLiteral("*/");
        return new Support::KeywordHighlighter(document, spec);
    }

    // --- LanguageServerProvider -------------------------------------------
    QString id() const override { return QStringLiteral("rust-analyzer"); }
    int priority() const override { return 10; }
    bool isAvailable() const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        return Support::configuredToolAvailable(
            tool.languageServer, {QStringLiteral("rust-analyzer")});
    }
    LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext& context) const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        LightCpp::Plugin::LanguageServerLaunch out;
        out.id = id();
        // Resolve the plugin's own server: context.toolPath carries the
        // host's C/C++ clangd/ccls choice and must never override rust-analyzer.
        out.program = Support::resolveTool(tool.languageServer,
                                           {QStringLiteral("rust-analyzer")});
        out.arguments = tool.serverArgs;
        out.languageId = languageId();
        out.settings = context.settings;
        return out;
    }

    // --- ProjectCreator ----------------------------------------------------
    QList<LightCpp::Plugin::ProjectTemplate> templates() const override
    {
        LightCpp::Plugin::ProjectTemplate item;
        item.id = QStringLiteral("cargo-bin");
        item.name = tr("Rust (Cargo binary)");
        item.description = tr("A Cargo package with src/main.rs and a "
                              "Cargo.toml ready to build.");
        item.defaultProjectName = QStringLiteral("rust-app");
        item.descriptorFileName = QStringLiteral("Cargo.toml");
        return {item};
    }
    QString createProject(const QString& targetDirectory,
                          const QString& templateId, const QString& projectName,
                          QString* error) override
    {
        Q_UNUSED(templateId);
        const QString name = Support::normalizedName(projectName,
                                                     QStringLiteral("rust-app"));
        const QString cargo =
            QStringLiteral("[package]\nname = \"%1\"\nversion = \"0.1.0\"\n"
                           "edition = \"2021\"\n\n[dependencies]\n")
                .arg(name);
        const QString main =
            QStringLiteral("fn main() {\n    println!(\"Hello, world!\");\n}\n");
        QString writeError;
        if (!Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("Cargo.toml")),
                cargo, &writeError)
            || !Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("src/main.rs")),
                main, &writeError)) {
            if (error != nullptr) {
                *error = writeError;
            }
            return {};
        }
        return QFileInfo(QDir(targetDirectory)
                             .filePath(QStringLiteral("Cargo.toml")))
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
    struct ParsedCargo {
        QString packageName;
        QStringList binNames;
        bool hasPackage = false;
        bool hasLib = false;
        bool hasWorkspace = false;
    };

    [[nodiscard]] static ParsedCargo parseCargoToml(const QString& text)
    {
        ParsedCargo parsed;
        QString section;
        for (const QString& rawLine : Support::splitLines(text)) {
            const QString line =
                Support::stripHashComment(rawLine).trimmed();
            if (line.isEmpty()) {
                continue;
            }
            if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
                section = line;
                if (section == QLatin1String("[package]")) {
                    parsed.hasPackage = true;
                } else if (section == QLatin1String("[lib]")) {
                    parsed.hasLib = true;
                } else if (section == QLatin1String("[workspace]")) {
                    parsed.hasWorkspace = true;
                }
                continue;
            }
            const qsizetype equals = line.indexOf(QLatin1Char('='));
            if (equals <= 0) {
                continue;
            }
            const QString key = line.left(equals).trimmed();
            const QString value = Support::unquote(line.mid(equals + 1).trimmed());
            if (key != QLatin1String("name")) {
                continue;
            }
            if (section == QLatin1String("[package]") && parsed.packageName.isEmpty()) {
                parsed.packageName = value;
            } else if (section == QLatin1String("[[bin]]")) {
                parsed.binNames.append(value);
            }
        }
        return parsed;
    }

    [[nodiscard]] QString binaryPath(const QString& configuration) const
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        const bool release = Support::wantsRelease(tool.optimize, configuration);
        const QString profile = release ? QStringLiteral("release") : QStringLiteral("debug");
        return QDir(projectDir_).filePath(QStringLiteral("target/") + profile
                                          + QLatin1Char('/') + binName_
                                          + Support::hostExecutableSuffix());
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
        projectDir_.clear();
        projectFile_.clear();
        packageName_.clear();
        binName_.clear();
        hasBinary_ = false;
        virtualWorkspace_ = false;
        sourceCount_ = 0;
    }

    // Formatting and diagnostics are data tables (Support/Language*.hpp);
    // this plugin only contributes the entries for its language.
    Support::ToolFormatter formatter_{
        QStringLiteral("rust"), Support::rustFormatterSpecs(), [this] {
            return Support::loadLanguageToolSettings(
                       services_, QString::fromLatin1(kPluginId))
                .formatter;
        }};
    Support::ToolDiagnosticsParser diagnostics_{
        QStringLiteral("rust"), Support::rustDiagnosticGrammars()};
    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    QString projectFile_;
    QString projectDir_;
    QString packageName_;
    QString binName_;
    bool hasBinary_ = false;
    bool virtualWorkspace_ = false;
    int sourceCount_ = 0;
};

}  // namespace LightCpp::Plugins::Rust

#include "RustBackend.moc"
