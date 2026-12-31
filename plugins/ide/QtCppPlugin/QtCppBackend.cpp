// QtCppBackend — Qt for C++ (qmake .pro) support for LightC++.
//
// qmake turns a .pro file into a Makefile; this backend runs it in a
// per-configuration shadow-build directory, then runs make/nmake there.
// The output path follows qmake's layout (Debug/Release subdirectories on
// Windows, a bundle on macOS, plain build directory elsewhere), and the
// backend reports it per configuration so Run Project picks the binary that
// was actually built.
//
// `include(other.pri)` is resolved recursively while parsing, so the sources
// and CONFIG flags a shared .pri contributes land in the project summary and
// the build plan. The plugin also owns the small qmake settings page (qmake
// executable, Qt kit directory, extra arguments/CONFIG) and the `.pro` /
// `.pri` highlighter, because both describe this format and nothing else.

#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"
#include "KeywordHighlighter.hpp"
#include "LanguageToolSettings.hpp"
#include "PluginSettingsIo.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QTextDocument>

namespace LightCpp::Plugins::QtCpp {

namespace {

constexpr const char* kPluginId = "qmake";

/// The values the Qt QMake settings page saves.
struct QmakeSettings {
    QString qmake;          ///< explicit qmake executable; empty = kit/PATH
    QString kitPath;        ///< Qt kit installation directory (…/6.8.3/gcc_64)
    QString kitName;        ///< display label for the kit
    QStringList extraArgs;  ///< extra arguments appended to qmake
    QStringList config;     ///< extra CONFIG tokens (CONFIG+=<token>)
};

QmakeSettings loadSettings(const LightCpp::Plugin::IdeServices* services)
{
    namespace Support = LightCpp::Plugins::Support;
    QmakeSettings settings;
    const QJsonObject values = Support::readPluginSettings(
        services, QString::fromLatin1(kPluginId));
    settings.qmake = Support::settingsText(values, "tool.qmake");
    settings.kitPath = Support::settingsText(values, "qt.kitPath");
    settings.kitName = Support::settingsText(values, "qt.kit");
    settings.extraArgs = Support::settingsLines(values, "build.extraArgs");
    const QString config = Support::settingsText(values, "build.config");
    for (const QString& token :
         config.split(QRegularExpression(QStringLiteral("[\\s,]+")),
                      Qt::SkipEmptyParts)) {
        if (!settings.config.contains(token)) {
            settings.config.append(token);
        }
    }
    return settings;
}

/// The qmake to run: the explicit path first, then bin/qmake under the Qt kit
/// directory, then PATH. A configured path is returned as typed even when it
/// does not exist so the build log shows what the user asked for.
QString resolveQmake(const QmakeSettings& settings)
{
    namespace Support = LightCpp::Plugins::Support;
    if (!settings.qmake.isEmpty()) {
        return settings.qmake;
    }
    if (!settings.kitPath.isEmpty()) {
        const QDir kit(settings.kitPath);
        const QStringList candidates = {
            kit.filePath(QStringLiteral("bin/")
                         + Support::hostExecutableName(QStringLiteral("qmake"))),
            kit.filePath(QStringLiteral("bin/")
                         + Support::hostExecutableName(QStringLiteral("qmake6"))),
        };
        for (const QString& candidate : candidates) {
            if (QFileInfo(candidate).isExecutable()) {
                return candidate;
            }
        }
    }
    return Support::findTool({QStringLiteral("qmake6"), QStringLiteral("qmake-qt6"),
                              QStringLiteral("qmake")});
}

/// `qmake -query QT_VERSION`, or empty when qmake is missing or does not
/// answer. Used only to label the project and the log; a slow or broken
/// qmake must not block opening a project, hence the short timeouts.
QString queryQtVersion(const QString& qmake)
{
    if (qmake.isEmpty() || !QFileInfo(qmake).isExecutable()) {
        return {};
    }
    QProcess process;
    process.start(qmake, {QStringLiteral("-query"), QStringLiteral("QT_VERSION")});
    if (!process.waitForStarted(1500) || !process.waitForFinished(1500)) {
        process.kill();
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        return {};
    }
    QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (output.contains(QLatin1Char('\n'))) {
        output = output.section(QLatin1Char('\n'), 0, 0).trimmed();
    }
    // A version string is short ("6.8.3"); anything longer is an error banner.
    return output.size() > 40 ? QString() : output;
}

}  // namespace

class QtCppBackend final : public QObject,
                           public LightCpp::Plugin::Plugin,
                           public LightCpp::Plugin::ProjectBackend,
                           public LightCpp::Plugin::SyntaxHighlighterProvider,
                           public LightCpp::Plugin::SettingsSchemaProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ProjectBackend
                     LightCpp::Plugin::SyntaxHighlighterProvider
                         LightCpp::Plugin::SettingsSchemaProvider)

public:
    QString name() const override { return QStringLiteral("QtCppProject"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("Qt for C++ support ready (qmake .pro)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    bool canOpenProject(const QString& filePath) const override
    {
        return QFileInfo(filePath).suffix().compare(QLatin1String("pro"),
                                                    Qt::CaseInsensitive)
               == 0;
    }

    QString projectFilter() const override { return tr("Qt C++ project (*.pro)"); }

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
                *error = readError.isEmpty() ? tr("The .pro file is empty.") : readError;
            }
            return false;
        }

        const QString dir = QFileInfo(absolute).absolutePath();
        const QString stem = QFileInfo(absolute).completeBaseName();
        QSet<QString> visited;
        const QString canonical = QFileInfo(absolute).canonicalFilePath();
        visited.insert(canonical.isEmpty() ? QDir::cleanPath(absolute) : canonical);
        ProFile parsed = parseProFile(text, dir, 0, visited);
        if (parsed.target.isEmpty()) {
            parsed.target = stem;
        }
        if (parsed.target.contains(QLatin1String("$$")) || parsed.target.isEmpty()) {
            parsed.target = stem;
        }
        if (parsed.target.isEmpty()) {
            if (error != nullptr) {
                *error = tr("The .pro file has no usable TARGET and no file name.");
            }
            return false;
        }

        projectDir_ = dir;
        projectFile_ = absolute;
        target_ = parsed.target;
        destDir_ = parsed.destDir;
        template_ = parsed.templateName;
        config_ = parsed.config;
        appBundle_ = parsed.appBundle;
        staticLib_ = parsed.staticLib;
        sourceCount_ = parsed.sourceCount;
        open_ = true;

        // Qt version / kit management: the configured qmake is queried once
        // when the project opens so the banner and the Plugins log name the Qt
        // the project will actually build against.
        const QmakeSettings settings = loadSettings(services_);
        const QString qmake = resolveQmake(settings);
        const QString qtVersion = queryQtVersion(qmake);
        const QString kitLabel = settings.kitName;
        if (services_ != nullptr && (!qtVersion.isEmpty() || !kitLabel.isEmpty())) {
            log(tr("Qt kit%1: %2%3")
                    .arg(kitLabel.isEmpty() ? QString() : QStringLiteral(" ") + kitLabel,
                         qtVersion.isEmpty() ? tr("version unknown") : qtVersion,
                         settings.kitPath.isEmpty()
                             ? QString()
                             : QStringLiteral(" (") + settings.kitPath
                                   + QStringLiteral(")")));
        }

        const bool subdirs = template_ == QLatin1String("subdirs");
        const bool executable = template_ == QLatin1String("app");
        if (summary != nullptr) {
            *summary = {};
            summary->filePath = absolute;
            summary->projectDir = dir;
            summary->name = target_;
            summary->formatName =
                qtVersion.isEmpty() ? tr("Qt (qmake)")
                                    : tr("Qt %1 (qmake)").arg(qtVersion);
            if (subdirs) {
                summary->targetLabel = tr("Qt subdirs project");
            } else if (executable) {
                summary->targetLabel = tr("Qt C++ application");
            } else if (template_ == QLatin1String("lib")) {
                summary->targetLabel = staticLib_ ? tr("Qt static library")
                                                  : tr("Qt shared library");
            } else {
                summary->targetLabel = tr("Qt project");
            }
            summary->outputPath = executable ? outputPath(currentConfiguration())
                                             : QString();
            summary->unitCount = sourceCount_;
            summary->buildUnitCount = sourceCount_;
            summary->producesExecutable = executable && !subdirs;
        }

        log(tr("Opened Qt project \"%1\" (TEMPLATE=%2, CONFIG=%3).")
                .arg(target_, template_, config_.join(QLatin1Char(' '))));
        return true;
    }

    QList<LightCpp::Plugin::BuildStep>
    configureSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        if (!open_) {
            return {};
        }
        const QmakeSettings settings = loadSettings(services_);
        const QString qmake = resolveQmake(settings);
        if (qmake.isEmpty()) {
            log(tr("Cannot configure: qmake was not found on PATH. Add the Qt "
                   "bin directory to PATH, select a Qt kit or set the qmake "
                   "path in the Qt QMake settings page."));
            return {};
        }
        return {qmakeStep(qmake, request.configuration, settings)};
    }

    [[nodiscard]] QString outputPath(const QString& configuration) const override
    {
        if (!open_ || template_ != QLatin1String("app")) {
            return {};
        }
        const QString buildDir = buildDirectory(configuration);
        QString outputDir;
        if (!destDir_.isEmpty()) {
            const QString dest = expandForProject(destDir_, buildDir);
            outputDir = QDir::isAbsolutePath(dest) ? dest : QDir(buildDir).filePath(dest);
        } else {
#ifdef Q_OS_WIN
            // qmake's Windows specs place a single-config build in
            // debug/ or release/ under the build directory.
            outputDir = QDir(buildDir).filePath(configuration.toLower());
#else
            outputDir = buildDir;
#endif
        }

#ifdef Q_OS_MACOS
        if (appBundle_) {
            return QDir(outputDir).filePath(target_ + QStringLiteral(".app/Contents/MacOS/")
                                            + target_);
        }
#endif
        return QDir(outputDir).filePath(target_ + Support::hostExecutableSuffix());
    }

    QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        if (!open_) {
            return {};
        }
        const QmakeSettings settings = loadSettings(services_);
        const QString qmake = resolveQmake(settings);
        if (qmake.isEmpty()) {
            log(tr("Cannot build: qmake was not found on PATH."));
            return {};
        }
        const QString make = findMake(request);
        if (make.isEmpty()) {
            log(tr("Cannot build: make/nmake was not found on PATH."));
            return {};
        }

        QList<LightCpp::Plugin::BuildStep> steps;
        steps.append(qmakeStep(qmake, request.configuration, settings));

        LightCpp::Plugin::BuildStep makeStep;
        makeStep.program = make;
        makeStep.arguments = request.extraMakeArgs;
        makeStep.workingDirectory = buildDirectory(request.configuration);
        makeStep.label = tr("make in %1 (%2)")
                             .arg(QDir::toNativeSeparators(makeStep.workingDirectory),
                                  request.configuration);
        steps.append(makeStep);
        return steps;
    }

    // --- SyntaxHighlighterProvider -----------------------------------------
    QString languageId() const override { return QStringLiteral("qmake"); }
    QString displayName() const override { return QStringLiteral("QMake"); }
    QStringList filePatterns() const override
    {
        return {QStringLiteral("*.pro"), QStringLiteral("*.pri")};
    }
    QSyntaxHighlighter* createHighlighter(QTextDocument* document) const override
    {
        Support::KeywordHighlighter::Spec spec;
        spec.keywords = {
            QStringLiteral("TEMPLATE"), QStringLiteral("TARGET"),
            QStringLiteral("DESTDIR"), QStringLiteral("CONFIG"),
            QStringLiteral("QT"), QStringLiteral("SOURCES"),
            QStringLiteral("HEADERS"), QStringLiteral("FORMS"),
            QStringLiteral("RESOURCES"), QStringLiteral("INCLUDEPATH"),
            QStringLiteral("DEPENDPATH"), QStringLiteral("DEFINES"),
            QStringLiteral("LIBS"), QStringLiteral("SUBDIRS"),
            QStringLiteral("TRANSLATIONS"), QStringLiteral("VERSION"),
            QStringLiteral("TARGET_EXT"), QStringLiteral("QMAKE_CXXFLAGS"),
            QStringLiteral("QMAKE_CFLAGS"), QStringLiteral("QMAKE_LFLAGS"),
            QStringLiteral("QMAKE_LIBDIR"), QStringLiteral("PRECOMPILED_HEADER"),
            QStringLiteral("include"), QStringLiteral("error"),
            QStringLiteral("warning"), QStringLiteral("message"),
            QStringLiteral("contains"), QStringLiteral("equals"),
            QStringLiteral("greaterThan"), QStringLiteral("lessThan"),
            QStringLiteral("isEmpty"), QStringLiteral("exists"),
            QStringLiteral("unix"), QStringLiteral("win32"),
            QStringLiteral("macx"), QStringLiteral("linux"),
            QStringLiteral("android"), QStringLiteral("ios")};
        spec.lineComment = QStringLiteral("#");
        spec.strings = {{QChar('"'), QChar('"')}};
        return new Support::KeywordHighlighter(document, spec);
    }

    // --- SettingsSchemaProvider -------------------------------------------
    [[nodiscard]] LightCpp::Plugin::PluginSettingsSchema
    settingsSchema() const override
    {
        namespace Support = LightCpp::Plugins::Support;
        LightCpp::Plugin::PluginSettingsSchema schema;
        schema.title = tr("Qt QMake");
        schema.category = tr("Build");
        schema.order = 118;
        schema.fileName = QStringLiteral("settings.json");

        LightCpp::Plugin::PluginSettingGroup kit;
        kit.title = tr("Qt kit");
        kit.description = tr(
            "Which qmake (and therefore which Qt version) builds .pro "
            "projects. An empty qmake path lets the kit directory supply it.");
        LightCpp::Plugin::PluginSettingField qmake =
            Support::pathField("tool.qmake", tr("qmake executable"),
                               tr("qmake to run; empty = bin/qmake under the "
                                  "Qt kit directory, then PATH"));
        qmake.toolRole = QStringLiteral("qmake");
        qmake.toolGroup = QStringLiteral("build");
        LightCpp::Plugin::PluginSettingField kitPath;
        kitPath.key = QStringLiteral("qt.kitPath");
        kitPath.label = tr("Qt kit directory");
        kitPath.kind = QStringLiteral("dir");
        kitPath.tooltip = tr("Qt installation prefix (the directory holding "
                             "bin/qmake), e.g. C:/Qt/6.8.3/mingw_64");
        kit.fields = {
            qmake,
            kitPath,
            Support::textField("qt.kit", tr("Kit name"), QString(),
                               tr("Label shown in the Plugins log and the "
                                  "project banner")),
        };
        schema.groups.append(kit);

        LightCpp::Plugin::PluginSettingGroup build;
        build.title = tr("Build");
        build.fields = {
            Support::multilineField(
                "build.extraArgs", tr("Extra qmake arguments"), QString(),
                tr("One argument per line, appended to qmake."),
                QStringLiteral("-after")),
            Support::textField(
                "build.config", tr("Extra CONFIG values"), QString(),
                tr("Space- or comma-separated CONFIG tokens passed as "
                   "CONFIG+=<token>, e.g. \"c++20 release\""),
                QStringLiteral("c++20")),
        };
        schema.groups.append(build);
        return schema;
    }

private:
    struct ProFile {
        QString target;
        QString destDir;
        QString templateName = QStringLiteral("app");
        bool hasTemplate = false;
        QStringList config;
        int sourceCount = 0;
        bool appBundle = false;
        bool staticLib = false;
    };

    [[nodiscard]] static QStringList tokenizeValues(const QString& value)
    {
        static const QRegularExpression pattern(
            QStringLiteral("(\"[^\"]*\"|'[^']*'|[^\\s]+)"));
        QStringList tokens;
        QRegularExpressionMatchIterator it = pattern.globalMatch(value);
        while (it.hasNext()) {
            tokens.append(Support::unquote(it.next().captured(1)));
        }
        return tokens;
    }

    /// Expands the qmake path variables an include() path commonly carries.
    [[nodiscard]] static QString expandIncludePath(QString value,
                                                   const QString& fileDir)
    {
        value.replace(QLatin1String("$$_PRO_FILE_PWD_"), fileDir);
        value.replace(QLatin1String("$${_PRO_FILE_PWD_}"), fileDir);
        value.replace(QLatin1String("$$PWD"), fileDir);
        value.replace(QLatin1String("$${PWD}"), fileDir);
        return value;
    }

    [[nodiscard]] static ProFile parseProFile(const QString& text,
                                              const QString& fileDir,
                                              int depth, QSet<QString>& visited)
    {
        ProFile parsed;
        static const QRegularExpression assignment(
            QStringLiteral("^\\s*([A-Za-z_][A-Za-z0-9_.]*)\\s*(\\+=|-=|\\*=|~=|\\|=|=)\\s*(.*)$"));
        static const QRegularExpression includePattern(
            QStringLiteral("^include\\s*\\(\\s*([^,)]+)"));

        QString logicalLine;
        const QStringList physical = Support::splitLines(text);
        for (const QString& raw : physical) {
            QString line = Support::stripHashComment(raw);
            // qmake folds a backslash continuation into one logical line, and a
            // logical line is exactly one statement. Gluing a complete line to
            // the next one would turn `TARGET = hello` into the prefix of
            // whatever follows, dropping the target.
            const bool continued = line.trimmed().endsWith(QLatin1Char('\\'));
            if (continued) {
                line = line.trimmed();
                line.chop(1);
            }
            logicalLine += line;
            if (continued) {
                continue;
            }
            const QString statement = logicalLine.trimmed();
            logicalLine.clear();
            if (statement.isEmpty()) {
                continue;
            }

            // include(other.pri) / include($$PWD/common.pri): qmake pastes
            // the included file in place. The included file is parsed with
            // the same rules and its values are merged into this project, so
            // SOURCES/CONFIG/TARGET contributed by a .pri count as if typed
            // here. A visited set (plus a depth cap) makes include cycles
            // finite; the cap also stops absurd nesting.
            if (const QRegularExpressionMatch includeMatch =
                    includePattern.match(statement);
                includeMatch.hasMatch()) {
                QString relative =
                    Support::unquote(includeMatch.captured(1).trimmed());
                relative = expandIncludePath(relative, fileDir);
                if (relative.contains(QLatin1String("$$"))) {
                    continue;  // an expression this reader cannot evaluate
                }
                const QString path =
                    QDir::cleanPath(QDir::isAbsolutePath(relative)
                                        ? relative
                                        : QDir(fileDir).filePath(relative));
                const QString canonical = QFileInfo(path).canonicalFilePath();
                const QString key = canonical.isEmpty() ? path : canonical;
                if (depth >= 8 || visited.contains(key)) {
                    continue;
                }
                visited.insert(key);
                const ProFile nested =
                    parseProFile(Support::readTextFile(path),
                                 QFileInfo(path).absolutePath(), depth + 1,
                                 visited);
                if (parsed.target.isEmpty()) {
                    parsed.target = nested.target;
                }
                if (parsed.destDir.isEmpty()) {
                    parsed.destDir = nested.destDir;
                }
                if (!parsed.hasTemplate && nested.hasTemplate) {
                    parsed.templateName = nested.templateName;
                    parsed.hasTemplate = true;
                }
                for (const QString& value : nested.config) {
                    if (!parsed.config.contains(value)) {
                        parsed.config.append(value);
                    }
                }
                parsed.sourceCount += nested.sourceCount;
                continue;
            }

            const QRegularExpressionMatch match = assignment.match(statement);
            if (!match.hasMatch()) {
                continue;
            }
            const QString variable = match.captured(1);
            const QString op = match.captured(2);
            const QStringList values = tokenizeValues(match.captured(3));

            if (variable == QLatin1String("TARGET") && op == QLatin1String("=")) {
                parsed.target = values.isEmpty() ? QString() : values.first();
            } else if (variable == QLatin1String("DESTDIR")
                       && (op == QLatin1String("=") || op == QLatin1String("+="))) {
                if (!values.isEmpty()) {
                    parsed.destDir = values.first();
                }
            } else if (variable == QLatin1String("TEMPLATE")
                       && op == QLatin1String("=")) {
                if (!values.isEmpty()) {
                    parsed.templateName = values.first().toLower();
                    parsed.hasTemplate = true;
                }
            } else if (variable == QLatin1String("CONFIG")) {
                if (op == QLatin1String("=")) {
                    parsed.config = values;
                } else if (op == QLatin1String("-=")) {
                    for (const QString& value : values) {
                        // QList::removeAll has no case-sensitivity overload in Qt 6.
                        // Remove matching CONFIG entries explicitly, from the end so
                        // duplicate values are handled without invalidating indices.
                        for (qsizetype index = parsed.config.size(); index > 0; --index) {
                            const qsizetype current = index - 1;
                            if (parsed.config.at(current).compare(
                                    value, Qt::CaseInsensitive) == 0) {
                                parsed.config.removeAt(current);
                            }
                        }
                    }
                } else {
                    parsed.config.append(values);
                }
            } else if (variable == QLatin1String("SOURCES")
                       && (op == QLatin1String("+=") || op == QLatin1String("="))) {
                for (const QString& value : values) {
                    if (value.contains(QLatin1String("$$"))
                        || value.contains(QLatin1Char('*'))) {
                        continue;
                    }
                    const QString path = QDir(fileDir).filePath(value);
                    if (QFileInfo(path).isFile()) {
                        ++parsed.sourceCount;
                    }
                }
            }
        }

        if (parsed.sourceCount == 0) {
            parsed.sourceCount = Support::countFilesWithSuffix(
                fileDir, {QStringLiteral("cpp"), QStringLiteral("c"),
                          QStringLiteral("cc"), QStringLiteral("cxx")});
        }
        parsed.config.removeDuplicates();
        for (QString& value : parsed.config) {
            value = value.toLower();
        }
        parsed.appBundle = parsed.config.contains(QStringLiteral("app_bundle"));
        parsed.staticLib = parsed.config.contains(QStringLiteral("staticlib"));
        return parsed;
    }

    /// Expands the qmake path variables that commonly appear in DESTDIR.
    [[nodiscard]] QString expandForProject(const QString& value,
                                           const QString& buildDir) const
    {
        QString expanded = value;
        expanded.replace(QLatin1String("$$_PRO_FILE_PWD_"), projectDir_);
        expanded.replace(QLatin1String("$${_PRO_FILE_PWD_}"), projectDir_);
        expanded.replace(QLatin1String("$$PWD"), projectDir_);
        expanded.replace(QLatin1String("$${PWD}"), projectDir_);
        expanded.replace(QLatin1String("$$OUT_PWD"), buildDir);
        expanded.replace(QLatin1String("$${OUT_PWD}"), buildDir);
        return expanded;
    }

    [[nodiscard]] QString buildDirectory(const QString& configuration) const
    {
        return QDir(projectDir_).filePath(QStringLiteral("build/")
                                          + configuration.toLower());
    }

    [[nodiscard]] static QString findMake(
        const LightCpp::Plugin::BuildRequest& request)
    {
        const QString compilerName = QFileInfo(request.compiler).fileName().toLower();
        if (compilerName == QLatin1String("cl.exe") || compilerName == QLatin1String("cl")) {
            const QString nmake = Support::findTool({QStringLiteral("nmake")});
            if (!nmake.isEmpty()) {
                return nmake;
            }
        }
        if (!request.make.trimmed().isEmpty()
            && QFileInfo::exists(request.make)) {
            return request.make;
        }
        return Support::findTool({QStringLiteral("make"), QStringLiteral("gmake"),
                                  QStringLiteral("mingw32-make")});
    }

    [[nodiscard]] QString currentConfiguration() const { return QStringLiteral("Debug"); }

    [[nodiscard]] LightCpp::Plugin::BuildStep
    qmakeStep(const QString& qmake, const QString& configuration,
              const QmakeSettings& settings) const
    {
        const QString config = configuration.toLower();
        const QString other = config == QLatin1String("release")
                                  ? QStringLiteral("debug")
                                  : QStringLiteral("release");
        LightCpp::Plugin::BuildStep step;
        step.program = qmake;
        step.arguments = {QStringLiteral("-o"), QStringLiteral("Makefile"),
                          projectFile_, QStringLiteral("CONFIG+=") + config,
                          QStringLiteral("CONFIG-=") + other,
                          QStringLiteral("CONFIG-=debug_and_release")};
        // The settings page's CONFIG values are appended after the
        // configuration switch, so a page token can override the default.
        for (const QString& token : settings.config) {
            const QString argument = QStringLiteral("CONFIG+=") + token;
            if (!step.arguments.contains(argument)) {
                step.arguments.append(argument);
            }
        }
        for (const QString& extra : settings.extraArgs) {
            if (!step.arguments.contains(extra)) {
                step.arguments.append(extra);
            }
        }
        step.workingDirectory = buildDirectory(configuration);
        step.label = tr("qmake (%1)").arg(configuration);
        return step;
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
        target_.clear();
        destDir_.clear();
        template_ = QStringLiteral("app");
        config_.clear();
        appBundle_ = false;
        staticLib_ = false;
        sourceCount_ = 0;
    }

    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    QString projectFile_;
    QString projectDir_;
    QString target_;
    QString destDir_;
    QString template_;
    QStringList config_;
    bool appBundle_ = false;
    bool staticLib_ = false;
    int sourceCount_ = 0;
};

}  // namespace LightCpp::Plugins::QtCpp

#include "QtCppBackend.moc"
