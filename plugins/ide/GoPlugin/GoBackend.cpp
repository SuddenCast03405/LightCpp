// GoBackend — Go module support for LightC++.
//
// A Go project is a directory with go.mod. There is no IDE-side build model
// for Go, so this backend parses only what it needs: the module path (for a
// display name and the output file) and the packages that declare
// `package main` (there is nothing to run otherwise). The build step is the
// real `go build`, with Release mapped to a stripped, trimpath binary.

#include "DebuggerProfileSupport.hpp"
#include "LightCpp/Plugin/Debugger.hpp"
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
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextDocument>

namespace LightCpp::Plugins::Go {

class GoBackend final : public QObject,
                        public LightCpp::Plugin::Plugin,
                        public LightCpp::Plugin::ProjectBackend,
                        public LightCpp::Plugin::SyntaxHighlighterProvider,
                        public LightCpp::Plugin::LanguageServerProvider,
                        public LightCpp::Plugin::ProjectCreator,
                        public LightCpp::Plugin::SettingsSchemaProvider,
                        public LightCpp::Plugin::DebuggerSupportProvider,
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
                 LightCpp::Plugin::DebuggerSupportProvider
                 LightCpp::Plugin::DocumentFormatter
                 LightCpp::Plugin::DiagnosticsParser)

    /// The id the IDE files this plugin's settings under.
    static constexpr const char* kPluginId = "go";
    [[nodiscard]] static LightCpp::Plugin::DebuggerProfile delveProfile()
    {
        LightCpp::Plugin::DebuggerProfile profile;
        profile.id = QStringLiteral("delve");
        profile.displayName = QStringLiteral("Go (Delve DAP)");
        profile.executableNames = {QStringLiteral("dlv"),
                                   QStringLiteral("dlv.exe")};
        profile.launchArguments = {
            QStringLiteral("dap"),
            QStringLiteral("--listen=127.0.0.1:{dapPort}")};
        profile.priority = 50;
        profile.transport = LightCpp::Plugin::DebugAdapterTransport::Tcp;
        profile.launchRequestDefaults =
            QJsonObject{{QStringLiteral("type"), QStringLiteral("go")},
                        {QStringLiteral("mode"), QStringLiteral("debug")}};
        return profile;
    }

public:
    QString name() const override { return QStringLiteral("GoProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("Go project support ready (go.mod / go.work)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }
    // --- DebuggerSupportProvider ------------------------------------------
    [[nodiscard]] QList<LightCpp::Plugin::DebuggerProfile>
    debuggerProfiles() const override
    {
        return {delveProfile()};
    }
    [[nodiscard]] QString identify(const QString& program) const override
    {
        return LightCpp::Plugin::Support::identifyDebugger(program,
                                                           debuggerProfiles());
    }
    [[nodiscard]] QString
    resolveExecutable(const QString& profileId,
                      const QStringList& searchDirectories) const override
    {
        if (profileId.compare(QStringLiteral("delve"),
                              Qt::CaseInsensitive)
            != 0) {
            return {};
        }
        return LightCpp::Plugin::Support::resolveDebugger(delveProfile(),
                                                          searchDirectories);
    }
    [[nodiscard]] LightCpp::Plugin::DebugProtocolKind
    protocolKind(const QString& profileId) const override
    {
        return profileId.compare(QStringLiteral("delve"),
                                 Qt::CaseInsensitive)
                       == 0
                   ? LightCpp::Plugin::DebugProtocolKind::Dap
                   : LightCpp::Plugin::DebugProtocolKind::GdbMi;
    }

    // --- ProjectBackend ---------------------------------------------------

    bool canOpenProject(const QString& filePath) const override
    {
        const QString fileName = QFileInfo(filePath).fileName();
        return fileName.compare(QLatin1String("go.mod"),
                                Qt::CaseInsensitive)
                   == 0
               || fileName.compare(QLatin1String("go.work"),
                                   Qt::CaseInsensitive)
                      == 0;
    }

    QString projectFilter() const override
    {
        // A literal file name is a valid wildcard pattern: Open Project then
        // only offers the descriptor this backend can actually read.
        return tr("Go module (go.mod go.work)");
    }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        reset();

        const QString absolute = QFileInfo(filePath).absoluteFilePath();
        const QString fileName = QFileInfo(absolute).fileName();
        const QString dir = QFileInfo(absolute).absolutePath();
        const bool workspace =
            fileName.compare(QLatin1String("go.work"), Qt::CaseInsensitive) == 0;
        QString readError;
        const QString text = Support::readTextFile(absolute, &readError);
        if (text.isEmpty()) {
            if (error != nullptr) {
                *error = readError.isEmpty()
                             ? (workspace
                                    ? tr("go.work is empty; a workspace needs a use directive.")
                                    : tr("go.mod is empty; a Go module needs a module directive."))
                             : readError;
            }
            return false;
        }

        QString modulePath;
        int sourceCount = 0;
        QStringList mainPackages = mainPackageDirectories(absolute, text, &sourceCount);
        if (workspace) {
            // A workspace has no module directive of its own; its name is the
            // folder the user opened, and the modules below it are scanned
            // like any other Go tree.
            modulePath = QFileInfo(dir).fileName();
        } else {
            for (const QString& line : Support::splitLines(text)) {
                const QString trimmed = line.trimmed();
                if (trimmed.startsWith(QLatin1String("module "))) {
                    modulePath = Support::unquote(trimmed.mid(7).trimmed());
                    break;
                }
            }
            if (modulePath.isEmpty()) {
                if (error != nullptr) {
                    *error = tr("go.mod has no module directive.");
                }
                return false;
            }
        }

        const QString fallbackName = QFileInfo(dir).fileName();
        QString baseName = Support::lastPathSegment(modulePath);
        if (baseName.isEmpty()) {
            baseName = fallbackName;
        }
        if (baseName.isEmpty()) {
            baseName = QStringLiteral("main");
        }

        // Prefer the module root when it is itself a main package — that is
        // the ordinary `go build .` layout. Otherwise take the first main
        // package directory (sorted, so the choice is stable) and build that;
        // several mains in one module are legitimate but only one can be the
        // Run target.
        QString mainPackage;
        if (mainPackages.contains(QStringLiteral("."))) {
            mainPackage = QStringLiteral(".");
        } else if (!mainPackages.isEmpty()) {
            mainPackage = mainPackages.first();
        }

        projectDir_ = dir;
        projectFile_ = absolute;
        modulePath_ = modulePath;
        baseName_ = baseName;
        mainPackage_ = mainPackage;
        sourceCount_ = sourceCount;
        open_ = true;

        const bool executable = !mainPackage_.isEmpty();
        const QString output = executable
                                   ? QDir(dir).filePath(baseName_
                                          + Support::hostExecutableSuffix())
                                   : QString();

        if (summary != nullptr) {
            *summary = {};
            summary->filePath = absolute;
            summary->projectDir = dir;
            summary->name = baseName;
            summary->formatName = tr("Go");
            summary->targetLabel = executable ? tr("Go executable") : tr("Go package");
            summary->outputPath = output;
            summary->unitCount = sourceCount;
            summary->buildUnitCount = sourceCount;
            summary->producesExecutable = executable;
        }

        if (services_ != nullptr) {
            const QString kind = workspace ? tr("workspace") : tr("module");
            services_->log(executable
                               ? tr("Opened Go %1 \"%2\" (main package %3).")
                                     .arg(kind, modulePath_, mainPackage_)
                               : tr("Opened Go %1 \"%2\" (no main package; "
                                    "it builds as a library).")
                                     .arg(kind, modulePath_));
        }
        return true;
    }

    // --- SettingsSchemaProvider -------------------------------------------
    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Go Tools");
        schema.category = tr("Languages");
        schema.order = 200;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup tools;
        tools.title = tr("Tools");
        tools.description = tr("Executables this plugin starts. Empty means "
                                "the plugin resolves the tool from PATH.");
        tools.fields = {
            Support::pathField(Support::ToolKeys::Compiler,
                               tr("Go toolchain (go)"),
                               tr("go executable used for builds; empty = PATH")),
            Support::pathField(Support::ToolKeys::Formatter,
                               tr("Formatter (gofmt)"),
                               tr("gofmt executable; empty = PATH")),
            Support::pathField(Support::ToolKeys::LanguageServer,
                               tr("Language server (gopls)"),
                               tr("gopls executable; empty = PATH")),
        };
        schema.groups.append(tools);

        LightCpp::Plugin::PluginSettingGroup build;
        build.title = tr("Build");
        build.fields = {
            Support::choiceField(
                Support::ToolKeys::BuildOptimize, tr("Optimization"),
                {QStringLiteral("auto"), QStringLiteral("debug"),
                 QStringLiteral("release")},
                QStringLiteral("auto"),
                tr("auto follows the selected build configuration")),
            Support::textField(Support::ToolKeys::BuildTarget,
                               tr("Target platform"), QString(),
                               tr("GOOS/GOARCH, for example linux/amd64; "
                                  "empty = host")),
            Support::multilineField(
                Support::ToolKeys::BuildArgs, tr("Extra build arguments"),
                QString(),
                tr("One argument per line, for example -tags=prod")),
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
        // `go build` resolves and downloads module dependencies itself, so
        // there is no separate configure action.
        Q_UNUSED(request);
        return {};
    }

    [[nodiscard]] QString outputPath(const QString& configuration) const override
    {
        Q_UNUSED(configuration);  // Go has no debug/release output layout.
        if (!open_ || mainPackage_.isEmpty()) {
            return {};
        }
        return QDir(projectDir_).filePath(baseName_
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
        const QString go =
            Support::resolveTool(tool.compiler, {QStringLiteral("go")});
        if (go.isEmpty()) {
            log(tr("Cannot build: the Go toolchain (go) was not found on PATH."));
            return {};
        }

        const bool release =
            Support::wantsRelease(tool.optimize, request.configuration);
        QStringList arguments;
        arguments << QStringLiteral("build");
        QString output;
        if (mainPackage_.isEmpty()) {
            // Compile every package without producing one linked binary —
            // the honest equivalent of building a library module.
            arguments << tool.buildArgs;
            arguments << QStringLiteral("./...");
        } else {
            output = QDir(projectDir_).filePath(baseName_
                                                + Support::hostExecutableSuffix());
            if (release) {
                arguments << QStringLiteral("-trimpath")
                          << QStringLiteral("-ldflags=-s -w");
            }
            // Extra arguments stay before the package: go stops parsing its
            // flags at the first non-flag argument.
            arguments << tool.buildArgs;
            arguments << QStringLiteral("-o") << output;
            arguments << mainPackage_;
        }

        LightCpp::Plugin::BuildStep step;
        step.program = go;
        step.arguments = arguments;
        step.environment = tool.environment;
        const QStringList targetParts =
            tool.target.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (!targetParts.isEmpty()) {
            step.environment.append(QStringLiteral("GOOS=") + targetParts.first().trimmed());
        }
        if (targetParts.size() > 1) {
            step.environment.append(QStringLiteral("GOARCH=") + targetParts.at(1).trimmed());
        }
        step.workingDirectory = projectDir_;
        step.label = mainPackage_.isEmpty()
                         ? tr("go build ./... (%1)").arg(request.configuration)
                         : tr("go build -o %1 (%2)")
                               .arg(QFileInfo(output).fileName(), request.configuration);
        return {step};
    }

    // --- SyntaxHighlighterProvider -----------------------------------------
    QString languageId() const override { return QStringLiteral("go"); }
    QString displayName() const override { return QStringLiteral("Go"); }
    QStringList filePatterns() const override
    {
        return {QStringLiteral("*.go")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        Support::KeywordHighlighter::Spec spec;
        spec.keywords = {
            QStringLiteral("break"), QStringLiteral("case"),
            QStringLiteral("chan"), QStringLiteral("const"),
            QStringLiteral("continue"), QStringLiteral("default"),
            QStringLiteral("defer"), QStringLiteral("else"),
            QStringLiteral("fallthrough"), QStringLiteral("for"),
            QStringLiteral("func"), QStringLiteral("go"),
            QStringLiteral("goto"), QStringLiteral("if"),
            QStringLiteral("import"), QStringLiteral("interface"),
            QStringLiteral("map"), QStringLiteral("package"),
            QStringLiteral("range"), QStringLiteral("return"),
            QStringLiteral("select"), QStringLiteral("struct"),
            QStringLiteral("switch"), QStringLiteral("type"),
            QStringLiteral("var")};
        spec.types = {QStringLiteral("bool"), QStringLiteral("byte"),
                      QStringLiteral("complex64"), QStringLiteral("complex128"),
                      QStringLiteral("error"), QStringLiteral("float32"),
                      QStringLiteral("float64"), QStringLiteral("int"),
                      QStringLiteral("int8"), QStringLiteral("int16"),
                      QStringLiteral("int32"), QStringLiteral("int64"),
                      QStringLiteral("rune"), QStringLiteral("string"),
                      QStringLiteral("uint"), QStringLiteral("uint8"),
                      QStringLiteral("uint16"), QStringLiteral("uint32"),
                      QStringLiteral("uint64"), QStringLiteral("uintptr"),
                      QStringLiteral("any")};
        spec.lineComment = QStringLiteral("//");
        spec.blockCommentStart = QStringLiteral("/*");
        spec.blockCommentEnd = QStringLiteral("*/");
        spec.strings = {{QChar('"'), QChar('"')}, {QChar('\''), QChar('\'')},
                        {QChar('`'), QChar('`')}};
        return new Support::KeywordHighlighter(document, spec);
    }

    // --- LanguageServerProvider -------------------------------------------
    QString id() const override { return QStringLiteral("gopls"); }
    int priority() const override { return 10; }
    bool isAvailable() const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        return Support::configuredToolAvailable(tool.languageServer,
                                                {QStringLiteral("gopls")});
    }
    LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext& context) const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        LightCpp::Plugin::LanguageServerLaunch out;
        out.id = id();
        // Resolve the plugin's own server: context.toolPath carries the
        // host's C/C++ clangd/ccls choice and must never override gopls.
        out.program = Support::resolveTool(tool.languageServer,
                                           {QStringLiteral("gopls")});
        out.arguments = tool.serverArgs;
        out.languageId = languageId();
        out.settings = context.settings;
        return out;
    }

    // --- ProjectCreator ----------------------------------------------------
    QList<LightCpp::Plugin::ProjectTemplate> templates() const override
    {
        LightCpp::Plugin::ProjectTemplate item;
        item.id = QStringLiteral("go-module");
        item.name = tr("Go module");
        item.description = tr("A module with go.mod and a main package.");
        item.defaultProjectName = QStringLiteral("go-app");
        item.descriptorFileName = QStringLiteral("go.mod");
        return {item};
    }
    QString createProject(const QString& targetDirectory,
                          const QString& templateId, const QString& projectName,
                          QString* error) override
    {
        Q_UNUSED(templateId);
        const QString name = Support::normalizedName(projectName,
                                                     QStringLiteral("go-app"));
        const QString module = QStringLiteral("example.com/") + name;
        const QString goMod = QStringLiteral("module %1\n\ngo 1.21\n").arg(module);
        const QString main =
            QStringLiteral("package main\n\nimport \"fmt\"\n\nfunc main() {\n"
                           "    fmt.Println(\"Hello, world!\")\n}\n");
        QString writeError;
        if (!Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("go.mod")), goMod,
                &writeError)
            || !Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("main.go")), main,
                &writeError)) {
            if (error != nullptr) {
                *error = writeError;
            }
            return {};
        }
        return QFileInfo(QDir(targetDirectory).filePath(QStringLiteral("go.mod")))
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
    [[nodiscard]] QStringList mainPackageDirectories(const QString& goModPath,
                                                     const QString& goModText,
                                                     int* sourceCount) const
    {
        Q_UNUSED(goModText);
        QStringList mains;
        const QString root = QFileInfo(goModPath).absolutePath();
        const QRegularExpression mainPattern(
            QStringLiteral("(?m)^\\s*package\\s+main\\b"));

        QDirIterator it(root, QDir::Files,
                        QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            const QString path = it.next();
            if (!path.endsWith(QLatin1String(".go"), Qt::CaseInsensitive)
                || path.endsWith(QLatin1String("_test.go"), Qt::CaseInsensitive)) {
                continue;
            }
            const QString relative =
                QDir(root).relativeFilePath(path).replace(QLatin1Char('\\'),
                                                         QLatin1Char('/'));
            const QStringList parts =
                relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            bool skipped = false;
            for (qsizetype i = 0; i + 1 < parts.size(); ++i) {
                if (Support::isSkippedDirectoryName(parts.at(i))) {
                    skipped = true;
                    break;
                }
            }
            if (skipped) {
                continue;
            }
            ++(*sourceCount);
            const QString text = Support::readTextFile(path);
            if (!mainPattern.match(text).hasMatch()) {
                continue;
            }
            QString packageDir = QFileInfo(path).absolutePath();
            if (packageDir == root) {
                packageDir = QStringLiteral(".");
            } else {
                packageDir = QDir(root).relativeFilePath(packageDir)
                                 .replace(QLatin1Char('\\'), QLatin1Char('/'));
                packageDir.prepend(QStringLiteral("./"));
            }
            if (!mains.contains(packageDir)) {
                mains.append(packageDir);
            }
        }
        mains.sort(Qt::CaseInsensitive);
        return mains;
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
        modulePath_.clear();
        baseName_.clear();
        mainPackage_.clear();
        sourceCount_ = 0;
    }

    // Formatting and diagnostics are data tables (Support/Language*.hpp);
    // this plugin only contributes the entries for its language.
    Support::ToolFormatter formatter_{
        QStringLiteral("go"), Support::goFormatterSpecs(), [this] {
            return Support::loadLanguageToolSettings(
                       services_, QString::fromLatin1(kPluginId))
                .formatter;
        }};
    Support::ToolDiagnosticsParser diagnostics_{
        QStringLiteral("go"), Support::goDiagnosticGrammars()};
    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    QString projectFile_;
    QString projectDir_;
    QString modulePath_;
    QString baseName_;
    QString mainPackage_;
    int sourceCount_ = 0;
};

}  // namespace LightCpp::Plugins::Go

#include "GoBackend.moc"
