#include "CMakeProjectPlugin.hpp"

#include "LightCpp/Project/BuildConfiguration.hpp"
#include "LightCpp/Project/CMakeProject.hpp"
#include "LanguageToolSettings.hpp"
#include "PluginSettingsIo.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

namespace LightCpp::Plugin::CMakeBackend {

namespace {

constexpr const char* kPluginId = "cmake";

/// Canonical configuration name → BuildConfiguration.
///
/// Only Debug and Release exist as BuildConfiguration, and the mapping is
/// deliberately conservative: `Release` and `RelWithDebInfo` are both
/// relocatable optimised builds that belong in the Release tree, everything
/// else (including an empty or misspelled name) is Debug. A backend must never
/// refuse a build over a spelling it does not recognise.
LightCpp::Project::BuildConfiguration toConfiguration(const QString& name)
{
    using LightCpp::Project::BuildConfiguration;
    if (name.compare(QLatin1String("Release"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("RelWithDebInfo"), Qt::CaseInsensitive) == 0
        || name.compare(QLatin1String("MinSizeRel"), Qt::CaseInsensitive) == 0) {
        return BuildConfiguration::Release;
    }
    return BuildConfiguration::Debug;
}

/// The CMake executable the host resolved, else PATH.
QString cmakeProgram(const BuildRequest& request)
{
    return request.cmake.trimmed().isEmpty() ? QStringLiteral("cmake")
                                             : request.cmake;
}

bool ninjaLooksAvailable(const QString& ninja)
{
    const QString trimmed = ninja.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    if (trimmed.contains(QLatin1Char('/')) || trimmed.contains(QLatin1Char('\\'))) {
        return true;
    }
    return QFileInfo::exists(trimmed)
           || !QStandardPaths::findExecutable(trimmed).isEmpty();
}

/// Resolve the CMake generator: keep an existing tree's cached generator to
/// avoid conflicts, otherwise honour the kit's preference, else use Ninja only
/// when it is actually available (falling back to CMake's default otherwise).
QString resolveGenerator(const QString& buildTree, const BuildRequest& request)
{
    const QString cached = LightCpp::Project::readCacheValue(
        buildTree, QStringLiteral("CMAKE_GENERATOR"));
    if (!cached.isEmpty()) {
        return cached;
    }
    const QString requested = request.cmakeGenerator.trimmed();
    if (!requested.isEmpty()) {
        return requested;
    }
    if (ninjaLooksAvailable(request.ninja)) {
        return QStringLiteral("Ninja");
    }
    return {};
}

QStringList buildToolArgsForGenerator(const QString& generator,
                                      const BuildRequest& request)
{
    if (generator.contains(QLatin1String("Ninja"), Qt::CaseInsensitive)
        && !request.extraNinjaArgs.isEmpty()) {
        return request.extraNinjaArgs;
    }
    if (generator.contains(QLatin1String("Visual Studio"), Qt::CaseInsensitive)
        && !request.extraMsbuildArgs.isEmpty()) {
        return request.extraMsbuildArgs;
    }
    return request.extraMakeArgs;
}

/// A target name is passed on a command line, so only accept the plain CMake
/// target spelling. Anything else (an option-like "--config", whitespace,
/// a path) is ignored and the default target is built instead.
QString safeTarget(const QString& target)
{
    const QString trimmed = target.trimmed();
    static const QRegularExpression safe(
        QStringLiteral("^[A-Za-z0-9_][A-Za-z0-9_.+-]*$"));
    if (trimmed.size() > 200 || !safe.match(trimmed).hasMatch()) {
        return {};
    }
    return trimmed;
}

bool treeConfigured(const QString& buildTree)
{
    return QFileInfo(QDir(buildTree).filePath(QStringLiteral("CMakeCache.txt")))
        .isFile();
}

struct PresetFileData {
    QList<QPair<QString, QString>> configure;  // name, binaryDir
    QList<QPair<QString, QString>> build;      // name, configurePreset
};

void replaceOrAppend(QList<QPair<QString, QString>>& list, const QString& name,
                     const QString& value)
{
    for (auto& entry : list) {
        if (entry.first == name) {
            entry.second = value;
            return;
        }
    }
    list.append({name, value});
}

/// Reads one CMakePresets file. Only the fields this backend acts on are
/// read (preset names, binaryDir, a build preset's configurePreset);
/// conditions (`hostSystemName`, `condition`), inheritance and cache
/// variables stay CMake's job when it evaluates the preset itself.
void readPresetFile(const QString& path, PresetFileData* data)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        return;
    }
    const QJsonObject root = document.object();
    for (const QJsonValue& entry :
         root.value(QStringLiteral("configurePresets")).toArray()) {
        const QJsonObject object = entry.toObject();
        const QString name =
            object.value(QStringLiteral("name")).toString().trimmed();
        if (!name.isEmpty()) {
            replaceOrAppend(
                data->configure, name,
                object.value(QStringLiteral("binaryDir")).toString());
        }
    }
    for (const QJsonValue& entry :
         root.value(QStringLiteral("buildPresets")).toArray()) {
        const QJsonObject object = entry.toObject();
        const QString name =
            object.value(QStringLiteral("name")).toString().trimmed();
        if (!name.isEmpty()) {
            replaceOrAppend(
                data->build, name,
                object.value(QStringLiteral("configurePreset")).toString());
        }
    }
}

PresetFileData readPresets(const QString& sourceDir)
{
    PresetFileData data;
    const QDir dir(sourceDir);
    readPresetFile(dir.filePath(QStringLiteral("CMakePresets.json")), &data);
    // CMakeUserPresets.json is the personal overlay and wins on a name clash.
    readPresetFile(dir.filePath(QStringLiteral("CMakeUserPresets.json")), &data);
    return data;
}

/// Expands the one variable a preset binaryDir almost always uses. Anything
/// else (`$env{...}`, `${presetName}`) cannot be resolved without evaluating
/// the preset, so the caller treats the tree as unknown instead of guessing.
QString expandPresetBinaryDir(const QString& sourceDir, const QString& raw)
{
    QString value = raw.trimmed();
    if (value.isEmpty()) {
        return {};
    }
    value.replace(QLatin1String("${sourceDir}"), sourceDir);
    if (value.contains(QLatin1String("${"))
        || value.contains(QLatin1String("$env{"))) {
        return {};
    }
    if (!QDir::isAbsolutePath(value)) {
        value = QDir(sourceDir).filePath(value);
    }
    return QDir::cleanPath(value);
}

void appendUnique(QStringList& arguments, const QStringList& extra)
{
    for (const QString& argument : extra) {
        if (!argument.isEmpty() && !arguments.contains(argument)) {
            arguments.append(argument);
        }
    }
}

/// The settings-driven arguments every configure command carries, whether it
/// is a plain `-S/-B` configure or `cmake --preset`.
void appendConfigureOptions(QStringList& arguments,
                            const CMakeUserOptions& options,
                            const QStringList& requestExtraArgs)
{
    appendUnique(arguments, cacheVariableArguments(options.cacheVariables));
    const QString prefix = options.installPrefix.trimmed();
    if (!prefix.isEmpty()) {
        // The dedicated field is the explicit answer; a cache variable with
        // the same name (from an older settings file) must not win over it.
        const QString prefixArg = QStringLiteral("-DCMAKE_INSTALL_PREFIX=") + prefix;
        for (qsizetype i = arguments.size(); i > 0; --i) {
            if (arguments.at(i - 1).startsWith(
                    QLatin1String("-DCMAKE_INSTALL_PREFIX="))) {
                arguments.removeAt(i - 1);
            }
        }
        arguments.append(prefixArg);
    }
    appendUnique(arguments, options.extraArguments);
    appendUnique(arguments, requestExtraArgs);
}

}  // namespace

QString buildTreeFor(const QString& sourceDir, const QString& configuration)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
    return LightCpp::Project::buildDirectory(project, toConfiguration(configuration));
}

QStringList cacheVariableArguments(const QStringList& lines)
{
    static const QRegularExpression variable(
        QStringLiteral("^[A-Za-z_][A-Za-z0-9_.-]*(?::[A-Za-z]+)?=.+$"));
    QStringList arguments;
    for (const QString& raw : lines) {
        QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (line.startsWith(QLatin1String("-D"))) {
            line = line.mid(2).trimmed();
        }
        if (!variable.match(line).hasMatch()) {
            continue;
        }
        const QString argument = QStringLiteral("-D") + line;
        if (!arguments.contains(argument)) {
            arguments.append(argument);
        }
    }
    return arguments;
}

CMakePresetSelection selectPresets(const QString& sourceDir,
                                   const CMakeUserOptions& options)
{
    CMakePresetSelection selection;
    const QString requestedConfigure = options.configurePreset.trimmed();
    const QString requestedBuild = options.buildPreset.trimmed();
    if (!options.usePresets && requestedConfigure.isEmpty()
        && requestedBuild.isEmpty()) {
        return selection;
    }
    selection.active = true;

    const PresetFileData presets = readPresets(sourceDir);
    QString configure = requestedConfigure;
    QString binaryDirRaw;
    if (configure.isEmpty()) {
        if (!presets.configure.isEmpty()) {
            configure = presets.configure.first().first;
            binaryDirRaw = presets.configure.first().second;
        }
    } else {
        for (const auto& entry : presets.configure) {
            if (entry.first == configure) {
                binaryDirRaw = entry.second;
                break;
            }
        }
    }
    selection.configurePreset = configure;
    selection.binaryDir = expandPresetBinaryDir(sourceDir, binaryDirRaw);

    if (!requestedBuild.isEmpty()) {
        // An explicitly typed preset name is passed through as typed; CMake
        // reports it when the file does not define it.
        selection.buildPreset = requestedBuild;
        return selection;
    }
    QString build;
    for (const auto& entry : presets.build) {
        if (!configure.isEmpty()
            && entry.second.compare(configure, Qt::CaseInsensitive) == 0) {
            build = entry.first;
            break;
        }
    }
    if (build.isEmpty() && !presets.build.isEmpty()) {
        build = presets.build.first().first;
    }
    selection.buildPreset = build;
    return selection;
}

QString effectiveBuildTree(const QString& sourceDir, const QString& configuration,
                           const CMakeUserOptions& options)
{
    const CMakePresetSelection presets = selectPresets(sourceDir, options);
    if (presets.active && !presets.binaryDir.isEmpty()) {
        return presets.binaryDir;
    }
    return buildTreeFor(sourceDir, configuration);
}

CMakeUserOptions readCMakeUserOptions(const IdeServices* services,
                                      const QString& pluginId)
{
    CMakeUserOptions options;
    const QJsonObject values =
        LightCpp::Plugins::Support::readPluginSettings(services, pluginId);
    options.installPrefix =
        LightCpp::Plugins::Support::settingsText(values, "build.installPrefix");
    options.cacheVariables =
        LightCpp::Plugins::Support::settingsLines(values, "build.cacheVariables");
    options.extraArguments =
        LightCpp::Plugins::Support::settingsLines(values, "build.extraArgs");
    options.usePresets = LightCpp::Plugins::Support::settingsBool(
        values, "presets.enabled", false);
    options.configurePreset =
        LightCpp::Plugins::Support::settingsText(values, "presets.configure");
    options.buildPreset =
        LightCpp::Plugins::Support::settingsText(values, "presets.build");
    return options;
}

QList<BuildStep> configureStepsFor(const QString& sourceDir,
                                   const QString& generator,
                                   const BuildRequest& request,
                                   const CMakeUserOptions& options)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
    const CMakePresetSelection presets = selectPresets(sourceDir, options);
    if (presets.active && !presets.configurePreset.isEmpty()) {
        BuildStep step;
        step.program = cmakeProgram(request);
        step.arguments = {QStringLiteral("--preset"), presets.configurePreset,
                          QStringLiteral("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")};
        appendConfigureOptions(step.arguments, options, request.extraCmakeArgs);
        step.workingDirectory = sourceDir;
        step.label = QStringLiteral("cmake --preset %1 (%2)")
                         .arg(presets.configurePreset, request.configuration);
        return {step};
    }

    const QString effectiveGenerator =
        generator.trimmed().isEmpty()
            ? resolveGenerator(buildTreeFor(sourceDir, request.configuration),
                               request)
            : generator.trimmed();
    BuildStep step;
    step.program = cmakeProgram(request);
    step.arguments = LightCpp::Project::configureArguments(
        project, toConfiguration(request.configuration), effectiveGenerator,
        /*exportCompileCommands=*/true);
    if (effectiveGenerator.contains(QLatin1String("Ninja"), Qt::CaseInsensitive)
        && !request.ninja.trimmed().isEmpty()) {
        step.arguments.append(
            QStringLiteral("-DCMAKE_MAKE_PROGRAM=%1").arg(request.ninja));
    } else if (effectiveGenerator.contains(QLatin1String("Makefiles"),
                                           Qt::CaseInsensitive)
               && !request.make.trimmed().isEmpty()) {
        step.arguments.append(
            QStringLiteral("-DCMAKE_MAKE_PROGRAM=%1").arg(request.make));
    }
    appendConfigureOptions(step.arguments, options, request.extraCmakeArgs);
    step.workingDirectory = sourceDir;
    step.label = QStringLiteral("cmake configure (%1)").arg(request.configuration);
    return {step};
}

QList<BuildStep> buildStepsFor(const QString& sourceDir,
                               const BuildRequest& request,
                               const CMakeUserOptions& options)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
    const CMakePresetSelection presets = selectPresets(sourceDir, options);
    const QString tree = effectiveBuildTree(sourceDir, request.configuration, options);
    const QString generator = resolveGenerator(tree, request);
    BuildStep step;
    step.program = cmakeProgram(request);
    const QString target = safeTarget(request.target);
    if (presets.active && !presets.buildPreset.isEmpty()) {
        // CMakePresets carries the build tree, configuration and generator;
        // repeating them on the command line conflicts with the preset.
        step.arguments = {QStringLiteral("--build"), QStringLiteral("--preset"),
                          presets.buildPreset};
        if (!target.isEmpty()) {
            step.arguments << QStringLiteral("--target") << target;
        }
        step.label = QStringLiteral("cmake --build --preset %1 (%2)")
                         .arg(presets.buildPreset, request.configuration);
    } else {
        step.arguments = LightCpp::Project::buildArguments(
            project, toConfiguration(request.configuration));
        // A selected target narrows the build to that target; empty keeps
        // CMake's default (all targets).
        if (!target.isEmpty()) {
            step.arguments << QStringLiteral("--target") << target;
        }
        step.label = QStringLiteral("cmake --build (%1)").arg(request.configuration);
    }
    // Forward the kit's extra arguments matching the active generator after
    // "--" so cmake passes them through to Ninja / Make / MSBuild.
    const QStringList extraArgs = buildToolArgsForGenerator(generator, request);
    if (!extraArgs.isEmpty()) {
        step.arguments.append(QStringLiteral("--"));
        step.arguments.append(extraArgs);
    }
    step.workingDirectory = sourceDir;
    return {step};
}

QList<BuildStep> cleanStepsFor(const QString& sourceDir,
                               const BuildRequest& request,
                               const CMakeUserOptions& options)
{
    const QString tree = effectiveBuildTree(sourceDir, request.configuration, options);
    if (!treeConfigured(tree)) {
        return {};
    }
    BuildStep step;
    step.program = cmakeProgram(request);
    step.arguments = {QStringLiteral("--build"), tree,
                      QStringLiteral("--config"),
                      toString(toConfiguration(request.configuration)),
                      QStringLiteral("--target"), QStringLiteral("clean")};
    const QString target = safeTarget(request.target);
    if (!target.isEmpty()) {
        // Cleaning one target only makes sense when the generator supports it;
        // a build-tool clean of a specific target is not portable, so the
        // whole tree is cleaned. The log line says so.
        step.label = QStringLiteral("cmake --build --target clean (%1, all targets)")
                         .arg(request.configuration);
    } else {
        step.label = QStringLiteral("cmake --build --target clean (%1)")
                         .arg(request.configuration);
    }
    step.workingDirectory = sourceDir;
    return {step};
}

QList<BuildStep> installStepsFor(const QString& sourceDir,
                                 const BuildRequest& request,
                                 const CMakeUserOptions& options)
{
    const QString tree = effectiveBuildTree(sourceDir, request.configuration, options);
    if (!treeConfigured(tree)) {
        return {};
    }
    BuildStep step;
    step.program = cmakeProgram(request);
    step.arguments = {QStringLiteral("--install"), tree,
                      QStringLiteral("--config"),
                      toString(toConfiguration(request.configuration))};
    // `cmake --install --prefix` overrides the cached CMAKE_INSTALL_PREFIX at
    // install time, so editing the prefix takes effect without reconfiguring.
    const QString prefix = options.installPrefix.trimmed();
    if (!prefix.isEmpty()) {
        step.arguments << QStringLiteral("--prefix") << prefix;
    }
    step.workingDirectory = sourceDir;
    step.label = QStringLiteral("cmake --install (%1)").arg(request.configuration);
    return {step};
}

QList<BuildStep> deployStepsFor(const QString& sourceDir,
                                const BuildRequest& request,
                                const CMakeUserOptions& options)
{
    const QString tree = effectiveBuildTree(sourceDir, request.configuration, options);
    const QString cpackConfig = QDir(tree).filePath(QStringLiteral("CPackConfig.cmake"));
    if (!QFileInfo(cpackConfig).isFile()) {
        return {};
    }
    BuildStep step;
    step.program = QStringLiteral("cpack");
    step.arguments = {QStringLiteral("--config"), cpackConfig,
                      QStringLiteral("-C"),
                      toString(toConfiguration(request.configuration))};
    step.workingDirectory = sourceDir;
    step.label = QStringLiteral("cpack (%1)").arg(request.configuration);
    return {step};
}

}  // namespace LightCpp::Plugin::CMakeBackend

namespace LightCpp::Plugin {

using namespace LightCpp::Plugin::CMakeBackend;

CMakeProjectPlugin::CMakeProjectPlugin(QObject* parent) : QObject(parent) {}

CMakeProjectPlugin::~CMakeProjectPlugin() = default;

QString CMakeProjectPlugin::name() const
{
    return QStringLiteral("CMake");
}

QString CMakeProjectPlugin::version() const
{
    return QStringLiteral("0.2.0");
}

QString CMakeProjectPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool CMakeProjectPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral("CMake: ProjectBackend registered "
                                      "(CMakeLists.txt, priority 100)"));
    }
    return true;
}

void CMakeProjectPlugin::shutdown()
{
    services_ = nullptr;
    open_ = false;
    sourceDir_.clear();
}

CMakeUserOptions CMakeProjectPlugin::userOptions() const
{
    return readCMakeUserOptions(services_, QLatin1String(kPluginId));
}

PluginSettingsSchema CMakeProjectPlugin::settingsSchema() const
{
    using namespace LightCpp::Plugins::Support;
    PluginSettingsSchema schema;
    schema.title = tr("CMake");
    schema.category = tr("Build");
    schema.order = 110;
    schema.fileName = QStringLiteral("settings.json");

    PluginSettingGroup configure;
    configure.title = tr("Configure");
    configure.description =
        tr("Extra arguments the configure step carries. Empty leaves CMake "
           "with the kit's toolchain and the project's own defaults.");
    PluginSettingField installPrefix;
    installPrefix.key = QStringLiteral("build.installPrefix");
    installPrefix.label = tr("Install prefix");
    installPrefix.kind = QStringLiteral("dir");
    installPrefix.tooltip =
        tr("CMAKE_INSTALL_PREFIX for configure; cmake --install also receives "
           "--prefix so a configured tree re-installs to the new location.");
    configure.fields = {
        installPrefix,
        multilineField(
            "build.cacheVariables", tr("Cache variables"), QString(),
            tr("One NAME=VALUE (or NAME:TYPE=VALUE) per line; passed as -D "
               "to the configure step. Lines without '=' are ignored."),
            QStringLiteral("CMAKE_CXX_STANDARD=20")),
        multilineField(
            "build.extraArgs", tr("Extra configure arguments"), QString(),
            tr("One argument per line, appended to cmake configure."),
            QStringLiteral("--fresh")),
    };
    schema.groups.append(configure);

    PluginSettingGroup presets;
    presets.title = tr("Presets");
    presets.description =
        tr("Drive configure and build through CMakePresets.json / "
           "CMakeUserPresets.json instead of the per-configuration build "
           "tree. Preset names left empty pick the first listed preset.");
    PluginSettingField enabled =
        boolField("presets.enabled", tr("Use CMakePresets.json"),
                  tr("When off, non-empty preset names still turn presets on."));
    presets.fields = {
        enabled,
        textField("presets.configure", tr("Configure preset"), QString(),
                  tr("Configure preset name; empty = first configure preset")),
        textField("presets.build", tr("Build preset"), QString(),
                  tr("Build preset name; empty = first build preset for the "
                     "configure preset")),
    };
    schema.groups.append(presets);
    return schema;
}

bool CMakeProjectPlugin::canOpenProject(const QString& filePath) const
{
    return QFileInfo(filePath).fileName().compare(QLatin1String("CMakeLists.txt"),
                                                  Qt::CaseInsensitive)
           == 0;
}

QString CMakeProjectPlugin::projectFilter() const
{
    return QStringLiteral("CMake (CMakeLists.txt)");
}

bool CMakeProjectPlugin::openProject(const QString& filePath,
                                     ProjectSummary* summary, QString* error)
{
    if (summary == nullptr) {
        if (error != nullptr) {
            *error = QStringLiteral("internal: no summary to fill");
        }
        return false;
    }
    const QFileInfo info(filePath);
    if (!info.isFile()) {
        if (error != nullptr) {
            *error = QStringLiteral("CMakeLists.txt not found: %1")
                         .arg(QDir::toNativeSeparators(filePath));
        }
        return false;
    }
    sourceDir_ = info.absolutePath();
    open_ = true;
    const CMakeUserOptions options = userOptions();

    summary->filePath = info.absoluteFilePath();
    summary->projectDir = sourceDir_;
    // The window title uses the directory name for CMake, so the summary keeps
    // the directory's own name rather than inventing a project name CMake has
    // not told us yet (that lands in the cache only after configure).
    summary->name = QFileInfo(sourceDir_).fileName();
    summary->formatName = QStringLiteral("CMake");
    summary->targetLabel = QStringLiteral("CMake build tree");
    const QString debugTree =
        effectiveBuildTree(sourceDir_, QStringLiteral("Debug"), options);
    summary->producesExecutable =
        LightCpp::Project::hasExecutableTarget(sourceDir_, debugTree);
    summary->outputPath =
        summary->producesExecutable
            ? LightCpp::Project::preferredExecutable(debugTree)
            : QString();

    if (services_ != nullptr) {
        services_->log(QStringLiteral("CMake project opened: %1").arg(sourceDir_));
    }
    return true;
}

QList<BuildStep> CMakeProjectPlugin::buildSteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    const CMakeUserOptions options = userOptions();
    QList<BuildStep> steps;
    const QString tree = effectiveBuildTree(sourceDir_, request.configuration, options);
    // CMake refuses to build an unconfigured tree with a one-line error the
    // user cannot act on; configuring first is what the IDE did implicitly and
    // what every other backend's "may include a configure step" contract
    // allows. A tree that is already configured skips it, so incremental
    // builds stay one command.
    if (!QFileInfo(QDir(tree).filePath(QStringLiteral("CMakeCache.txt"))).isFile()) {
        steps.append(configureStepsFor(
            sourceDir_, resolveGenerator(tree, request), request, options));
    }
    steps.append(buildStepsFor(sourceDir_, request, options));
    return steps;
}

QList<BuildStep> CMakeProjectPlugin::configureSteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    const CMakeUserOptions options = userOptions();
    const QString tree = effectiveBuildTree(sourceDir_, request.configuration, options);
    return configureStepsFor(
        sourceDir_, resolveGenerator(tree, request), request, options);
}

QList<BuildStep> CMakeProjectPlugin::cleanSteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    return cleanStepsFor(sourceDir_, request, userOptions());
}

QList<BuildStep> CMakeProjectPlugin::installSteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    return installStepsFor(sourceDir_, request, userOptions());
}

QList<BuildStep> CMakeProjectPlugin::deploySteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    return deployStepsFor(sourceDir_, request, userOptions());
}

QStringList CMakeProjectPlugin::buildTargets() const
{
    if (!open_) {
        return {};
    }
    return LightCpp::Project::declaredExecutableTargets(sourceDir_);
}

QString CMakeProjectPlugin::outputPath(const QString& configuration) const
{
    if (!open_) {
        return {};
    }
    // Ask the build tree rather than remembering: the user may have built
    // outside the IDE, or switched configuration in between.
    return LightCpp::Project::preferredExecutable(
        effectiveBuildTree(sourceDir_, configuration, userOptions()));
}

}  // namespace LightCpp::Plugin
