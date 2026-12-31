// PythonBackend — Python project support for LightC++.
//
// Python has no link step, so "Build" is a source check (compileall) and
// "Run" starts the interpreter with the entry script. The descriptor is one
// of pyproject.toml, setup.py, setup.cfg, requirements.txt, Pipfile,
// poetry.lock or uv.lock; the first three also carry the project name, the
// rest only mark the directory as Python.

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

namespace LightCpp::Plugins::Python {

class PythonBackend final : public QObject,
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
    static constexpr const char* kPluginId = "python";

    [[nodiscard]] static LightCpp::Plugin::DebuggerProfile debugpyProfile()
    {
        LightCpp::Plugin::DebuggerProfile profile;
        profile.id = QStringLiteral("debugpy");
        profile.displayName = QStringLiteral("Python (debugpy)");
        profile.executableNames = {QStringLiteral("python3"),
                                   QStringLiteral("python"),
                                   QStringLiteral("python3.exe"),
                                   QStringLiteral("python.exe")};
        // debugpy.adapter is the DAP side; the CLI front end expects the
        // target on its own command line, which a launch request cannot
        // provide. The adapter takes `program` from the launch body instead.
        profile.launchArguments = {
            QStringLiteral("-m"), QStringLiteral("debugpy.adapter"),
            QStringLiteral("--host"), QStringLiteral("127.0.0.1"),
            QStringLiteral("--port"), QStringLiteral("{dapPort}")};
        profile.priority = 50;
        profile.transport = LightCpp::Plugin::DebugAdapterTransport::Tcp;
        profile.launchRequestDefaults =
            QJsonObject{{QStringLiteral("type"), QStringLiteral("python")},
                        {QStringLiteral("justMyCode"), true}};
        return profile;
    }

public:
    QString name() const override { return QStringLiteral("PythonProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("Python project support ready "
                              "(pyproject.toml / setup.py / setup.cfg / "
                              "requirements.txt / Pipfile / poetry.lock / uv.lock)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    // --- DebuggerSupportProvider ------------------------------------------
    // debugpy is the Python DAP adapter: it listens on TCP, so the host
    // allocates the port and substitutes it into `{dapPort}`. The launch
    // request names the module/script; no console command is involved.
    [[nodiscard]] QList<LightCpp::Plugin::DebuggerProfile>
    debuggerProfiles() const override
    {
        return {debugpyProfile()};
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
        if (profileId.compare(QStringLiteral("debugpy"),
                              Qt::CaseInsensitive)
            != 0) {
            return {};
        }
        return LightCpp::Plugin::Support::resolveDebugger(debugpyProfile(),
                                                          searchDirectories);
    }

    [[nodiscard]] LightCpp::Plugin::DebugProtocolKind
    protocolKind(const QString& profileId) const override
    {
        return profileId.compare(QStringLiteral("debugpy"),
                                 Qt::CaseInsensitive)
                       == 0
                   ? LightCpp::Plugin::DebugProtocolKind::Dap
                   : LightCpp::Plugin::DebugProtocolKind::GdbMi;
    }

    bool canOpenProject(const QString& filePath) const override
    {
        const QString fileName = QFileInfo(filePath).fileName();
        return descriptors().contains(fileName, Qt::CaseInsensitive);
    }

    QString projectFilter() const override
    {
        return tr("Python project (pyproject.toml setup.py setup.cfg "
                  "requirements.txt Pipfile poetry.lock uv.lock)");
    }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        reset();

        const QString absolute = QFileInfo(filePath).absoluteFilePath();
        const QString dir = QFileInfo(absolute).absolutePath();
        const QString fileName = QFileInfo(absolute).fileName();
        QString readError;
        const QString text = Support::readTextFile(absolute, &readError);
        if (text.isEmpty() && !readError.isEmpty()) {
            if (error != nullptr) {
                *error = readError;
            }
            return false;
        }

        QString projectName;
        if (fileName.compare(QLatin1String("pyproject.toml"), Qt::CaseInsensitive) == 0) {
            projectName = nameFromPyProject(text);
        } else if (fileName.compare(QLatin1String("setup.py"), Qt::CaseInsensitive) == 0) {
            const QRegularExpression pattern(
                QStringLiteral("name\\s*=\\s*(?:\"([^\"]+)\"|'([^']+)')"));
            const QRegularExpressionMatch match = pattern.match(text);
            if (match.hasMatch()) {
                projectName = !match.captured(1).isEmpty() ? match.captured(1)
                                                            : match.captured(2);
            }
        } else if (fileName.compare(QLatin1String("setup.cfg"),
                                    Qt::CaseInsensitive)
                   == 0) {
            const QRegularExpression pattern(
                QStringLiteral("(?m)^\\s*name\\s*=\\s*([^\\n#]+)"));
            const QRegularExpressionMatch match = pattern.match(text);
            if (match.hasMatch()) {
                projectName = match.captured(1).trimmed();
            }
        }
        const QString dirName = QFileInfo(dir).fileName();
        if (projectName.isEmpty()) {
            projectName = dirName;
        }

        const QString entry = findEntryScript(dir, projectName);
        const Support::LanguageToolSettings tool =
            Support::loadLanguageToolSettings(services_,
                                              QString::fromLatin1(kPluginId));
        const QString python = Support::resolveTool(
            tool.interpreter, {QStringLiteral("python"),
                               QStringLiteral("python3"),
                               QStringLiteral("py")});

        projectDir_ = dir;
        projectFile_ = absolute;
        projectName_ = projectName;
        entryScript_ = entry;
        pythonProgram_ = python;
        sourceCount_ = Support::countFilesWithSuffix(dir, {QStringLiteral("py")});
        open_ = true;

        const bool runnable = !entryScript_.isEmpty() && !pythonProgram_.isEmpty();
        if (summary != nullptr) {
            *summary = {};
            summary->filePath = absolute;
            summary->projectDir = dir;
            summary->name = projectName;
            summary->formatName = tr("Python");
            summary->targetLabel = entryScript_.isEmpty() ? tr("Python project")
                                                          : tr("Python application");
            summary->outputPath = entryScript_;
            summary->unitCount = sourceCount_;
            summary->buildUnitCount = sourceCount_;
            summary->producesExecutable = runnable;
            summary->runProgram = runnable ? pythonProgram_ : QString();
            if (runnable) {
                summary->runArguments = QStringList{entryScript_} + tool.runArgs;
            }
        }

        if (python.isEmpty()) {
            log(tr("Opened Python project \"%1\", but no python interpreter was "
                   "found on PATH; Run and Build stay unavailable.")
                    .arg(projectName));
        } else {
            log(tr("Opened Python project \"%1\" (entry: %2).")
                    .arg(projectName,
                         entryScript_.isEmpty() ? tr("none found") : entryScript_));
        }
        return true;
    }

    // --- SettingsSchemaProvider -------------------------------------------
    LightCpp::Plugin::PluginSettingsSchema settingsSchema() const override
    {
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Python Tools");
        schema.category = tr("Languages");
        schema.order = 200;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup tools;
        tools.title = tr("Tools");
        tools.description = tr("Executables this plugin starts. Empty means "
                                "the plugin resolves the tool from PATH.");
        tools.fields = {
            Support::pathField(Support::ToolKeys::Interpreter,
                               tr("Python interpreter"),
                               tr("python executable used to run and check sources; "
                                  "empty = PATH")),
            Support::pathField(Support::ToolKeys::Formatter,
                               tr("Formatter (ruff / black)"),
                               tr("ruff or black executable; empty = PATH")),
            Support::pathField(Support::ToolKeys::LanguageServer,
                               tr("Language server (pyright)"),
                               tr("pyright-langserver executable; empty = PATH")),
        };
        schema.groups.append(tools);

        LightCpp::Plugin::PluginSettingGroup build;
        build.title = tr("Build and run");
        build.fields = {
            Support::multilineField(
                Support::ToolKeys::BuildArgs,
                tr("Extra compileall arguments"), QString(),
                tr("One argument per line, for example -f")),
            Support::multilineField(
                Support::ToolKeys::RunArgs, tr("Run arguments"), QString(),
                tr("Arguments appended when the project runs, one per line")),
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
        Q_UNUSED(configuration);
        return entryScript_;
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
        const QString python = !tool.interpreter.isEmpty() ? tool.interpreter
                                                           : pythonProgram_;
        if (python.isEmpty()) {
            log(tr("Cannot check sources: no python interpreter was found "
                   "on PATH (set one on the Python Toolchains page)."));
            return {};
        }

        // compileall writes __pycache__ next to the sources and returns
        // non-zero on the first syntax error, which is exactly the signal a
        // Build action needs. The exclusion keeps virtualenvs, caches and
        // build output out of the check.
        QStringList arguments;
        arguments << QStringLiteral("-m") << QStringLiteral("compileall")
                  << QStringLiteral("-q")
                  << QStringLiteral("-x")
                  << QStringLiteral("(.*__pycache__|.*[.]venv|.*venv|.*node_modules|.*build|.*dist)")
                  << tool.buildArgs << QStringLiteral(".");

        LightCpp::Plugin::BuildStep step;
        step.program = python;
        step.arguments = arguments;
        step.environment = tool.environment;
        step.workingDirectory = projectDir_;
        step.label = tr("python -m compileall (%1)").arg(request.configuration);
        return {step};
    }

    // --- SyntaxHighlighterProvider -----------------------------------------
    QString languageId() const override { return QStringLiteral("python"); }
    QString displayName() const override { return QStringLiteral("Python"); }
    QStringList filePatterns() const override
    {
        return {QStringLiteral("*.py"), QStringLiteral("*.pyi")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        Support::KeywordHighlighter::Spec spec;
        spec.keywords = {
            QStringLiteral("and"), QStringLiteral("as"),
            QStringLiteral("assert"), QStringLiteral("async"),
            QStringLiteral("await"), QStringLiteral("break"),
            QStringLiteral("class"), QStringLiteral("continue"),
            QStringLiteral("def"), QStringLiteral("del"),
            QStringLiteral("elif"), QStringLiteral("else"),
            QStringLiteral("except"), QStringLiteral("False"),
            QStringLiteral("finally"), QStringLiteral("for"),
            QStringLiteral("from"), QStringLiteral("global"),
            QStringLiteral("if"), QStringLiteral("import"),
            QStringLiteral("in"), QStringLiteral("is"),
            QStringLiteral("lambda"), QStringLiteral("None"),
            QStringLiteral("nonlocal"), QStringLiteral("not"),
            QStringLiteral("or"), QStringLiteral("pass"),
            QStringLiteral("raise"), QStringLiteral("return"),
            QStringLiteral("True"), QStringLiteral("try"),
            QStringLiteral("while"), QStringLiteral("with"),
            QStringLiteral("yield"), QStringLiteral("match"),
            QStringLiteral("case")};
        spec.types = {QStringLiteral("int"), QStringLiteral("float"),
                      QStringLiteral("complex"), QStringLiteral("bool"),
                      QStringLiteral("str"), QStringLiteral("bytes"),
                      QStringLiteral("list"), QStringLiteral("dict"),
                      QStringLiteral("set"), QStringLiteral("tuple"),
                      QStringLiteral("object"), QStringLiteral("Any")};
        spec.lineComment = QStringLiteral("#");
        return new Support::KeywordHighlighter(document, spec);
    }

    // --- LanguageServerProvider -------------------------------------------
    QString id() const override { return QStringLiteral("pyright"); }
    int priority() const override { return 10; }
    bool isAvailable() const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        return Support::configuredToolAvailable(
            tool.languageServer,
            {QStringLiteral("pyright-langserver"),
             QStringLiteral("pyright-langserver.exe")});
    }
    LightCpp::Plugin::LanguageServerLaunch
    launch(const LightCpp::Plugin::LanguageServerContext& context) const override
    {
        const Support::LanguageToolSettings tool = Support::loadLanguageToolSettings(
            services_, QString::fromLatin1(kPluginId));
        LightCpp::Plugin::LanguageServerLaunch out;
        out.id = id();
        // Resolve the plugin's own server: context.toolPath carries the
        // host's C/C++ clangd/ccls choice and must never override pyright.
        out.program = Support::resolveTool(
            tool.languageServer,
            {QStringLiteral("pyright-langserver"),
             QStringLiteral("pyright-langserver.exe")});
        out.arguments = QStringList{QStringLiteral("--stdio")} + tool.serverArgs;
        out.languageId = languageId();
        out.settings = context.settings;
        return out;
    }

    // --- ProjectCreator ----------------------------------------------------
    QList<LightCpp::Plugin::ProjectTemplate> templates() const override
    {
        LightCpp::Plugin::ProjectTemplate item;
        item.id = QStringLiteral("python-script");
        item.name = tr("Python script");
        item.description = tr("A pyproject.toml and a runnable main.py.");
        item.defaultProjectName = QStringLiteral("py-app");
        item.descriptorFileName = QStringLiteral("pyproject.toml");
        return {item};
    }
    QString createProject(const QString& targetDirectory,
                          const QString& templateId, const QString& projectName,
                          QString* error) override
    {
        Q_UNUSED(templateId);
        const QString name = Support::normalizedName(projectName,
                                                     QStringLiteral("py-app"));
        const QString pyproject =
            QStringLiteral("[project]\nname = \"%1\"\nversion = \"0.1.0\"\n"
                           "requires-python = \">=3.8\"\n\n"
                           "[project.scripts]\n%1 = \"main:main\"\n")
                .arg(name);
        const QString main =
            QStringLiteral("def main() -> None:\n"
                           "    print(\"Hello, world!\")\n\n\n"
                           "if __name__ == \"__main__\":\n"
                           "    main()\n");
        QString writeError;
        if (!Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("pyproject.toml")),
                pyproject, &writeError)
            || !Support::writeTextFile(
                QDir(targetDirectory).filePath(QStringLiteral("main.py")), main,
                &writeError)) {
            if (error != nullptr) {
                *error = writeError;
            }
            return {};
        }
        return QFileInfo(QDir(targetDirectory)
                             .filePath(QStringLiteral("pyproject.toml")))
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
    [[nodiscard]] static QString nameFromPyProject(const QString& text)
    {
        QString section;
        for (const QString& rawLine : Support::splitLines(text)) {
            const QString line = Support::stripHashComment(rawLine).trimmed();
            if (line.isEmpty()) {
                continue;
            }
            if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
                section = line;
                continue;
            }
            if (section != QLatin1String("[project]")
                && section != QLatin1String("[tool.poetry]")) {
                continue;
            }
            const qsizetype equals = line.indexOf(QLatin1Char('='));
            if (equals <= 0) {
                continue;
            }
            if (line.left(equals).trimmed() == QLatin1String("name")) {
                return Support::unquote(line.mid(equals + 1).trimmed());
            }
        }
        return {};
    }

    [[nodiscard]] static QString findEntryScript(const QString& dir,
                                                 const QString& projectName)
    {
        const QDir root(dir);
        const QStringList directCandidates = {
            QStringLiteral("main.py"), QStringLiteral("__main__.py"),
            QStringLiteral("app.py"), QStringLiteral("run.py"),
        };
        for (const QString& candidate : directCandidates) {
            const QString path = root.filePath(candidate);
            if (QFileInfo(path).isFile()) {
                return path;
            }
        }

        const QString package = Support::normalizedName(projectName, QString());
        if (!package.isEmpty()) {
            const QString packageMain = root.filePath(package + QStringLiteral("/__main__.py"));
            if (QFileInfo(packageMain).isFile()) {
                return packageMain;
            }
        }

        const QString srcMain = root.filePath(QStringLiteral("src/main.py"));
        if (QFileInfo(srcMain).isFile()) {
            return srcMain;
        }
        if (!package.isEmpty()) {
            const QString srcPackageMain =
                root.filePath(QStringLiteral("src/") + package + QStringLiteral("/__main__.py"));
            if (QFileInfo(srcPackageMain).isFile()) {
                return srcPackageMain;
            }
        }
        return {};
    }

    void log(const QString& message)
    {
        if (services_ != nullptr) {
            services_->log(message);
        }
    }

    static QStringList descriptors()
    {
        return {QStringLiteral("pyproject.toml"), QStringLiteral("setup.py"),
                QStringLiteral("setup.cfg"),
                QStringLiteral("requirements.txt"), QStringLiteral("Pipfile"),
                QStringLiteral("poetry.lock"), QStringLiteral("uv.lock")};
    }

    void reset()
    {
        open_ = false;
        projectFile_.clear();
        projectDir_.clear();
        projectName_.clear();
        entryScript_.clear();
        pythonProgram_.clear();
        sourceCount_ = 0;
    }

    // Formatting and diagnostics are data tables (Support/Language*.hpp);
    // this plugin only contributes the entries for its language.
    Support::ToolFormatter formatter_{
        QStringLiteral("python"), Support::pythonFormatterSpecs(), [this] {
            return Support::loadLanguageToolSettings(
                       services_, QString::fromLatin1(kPluginId))
                .formatter;
        }};
    Support::ToolDiagnosticsParser diagnostics_{
        QStringLiteral("python"), Support::pythonDiagnosticGrammars()};
    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    QString projectFile_;
    QString projectDir_;
    QString projectName_;
    QString entryScript_;
    QString pythonProgram_;
    int sourceCount_ = 0;
};

}  // namespace LightCpp::Plugins::Python

#include "PythonBackend.moc"
