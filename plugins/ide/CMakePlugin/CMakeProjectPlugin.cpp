#include "CMakeProjectPlugin.hpp"

#include "LightCpp/Project/BuildConfiguration.hpp"
#include "LightCpp/Project/CMakeProject.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace LightCpp::Plugin::CMakeBackend {

namespace {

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

}  // namespace

QString buildTreeFor(const QString& sourceDir, const QString& configuration)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
    return LightCpp::Project::buildDirectory(project, toConfiguration(configuration));
}

QList<BuildStep> configureStepsFor(const QString& sourceDir,
                                   const QString& generator,
                                   const BuildRequest& request)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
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
    for (const QString& rawArg : request.extraCmakeArgs) {
        const QString arg = rawArg.trimmed();
        if (!arg.isEmpty() && !step.arguments.contains(arg)) {
            step.arguments.append(arg);
        }
    }
    step.workingDirectory = sourceDir;
    step.label = QStringLiteral("cmake configure (%1)").arg(request.configuration);
    return {step};
}

QList<BuildStep> buildStepsFor(const QString& sourceDir,
                               const BuildRequest& request)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
    const QString tree = buildTreeFor(sourceDir, request.configuration);
    const QString generator = resolveGenerator(tree, request);
    BuildStep step;
    step.program = cmakeProgram(request);
    step.arguments =
        LightCpp::Project::buildArguments(project, toConfiguration(request.configuration));
    // Forward the kit's extra arguments matching the active generator after
    // "--" so cmake passes them through to Ninja / Make / MSBuild.
    const QStringList extraArgs = buildToolArgsForGenerator(generator, request);
    if (!extraArgs.isEmpty()) {
        step.arguments.append(QStringLiteral("--"));
        step.arguments.append(extraArgs);
    }
    step.workingDirectory = sourceDir;
    step.label = QStringLiteral("cmake --build (%1)").arg(request.configuration);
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

    summary->filePath = info.absoluteFilePath();
    summary->projectDir = sourceDir_;
    // The window title uses the directory name for CMake, so the summary keeps
    // the directory's own name rather than inventing a project name CMake has
    // not told us yet (that lands in the cache only after configure).
    summary->name = QFileInfo(sourceDir_).fileName();
    summary->formatName = QStringLiteral("CMake");
    summary->targetLabel = QStringLiteral("CMake build tree");
    const QString debugTree = buildTreeFor(sourceDir_, QStringLiteral("Debug"));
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
    QList<BuildStep> steps;
    const QString tree = buildTreeFor(sourceDir_, request.configuration);
    // CMake refuses to build an unconfigured tree with a one-line error the
    // user cannot act on; configuring first is what the IDE did implicitly and
    // what every other backend's "may include a configure step" contract
    // allows. A tree that is already configured skips it, so incremental
    // builds stay one command.
    if (!QFileInfo(QDir(tree).filePath(QStringLiteral("CMakeCache.txt"))).isFile()) {
        steps.append(configureStepsFor(
            sourceDir_, resolveGenerator(tree, request), request));
    }
    steps.append(buildStepsFor(sourceDir_, request));
    return steps;
}

QList<BuildStep> CMakeProjectPlugin::configureSteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    const QString tree = buildTreeFor(sourceDir_, request.configuration);
    return configureStepsFor(
        sourceDir_, resolveGenerator(tree, request), request);
}

QString CMakeProjectPlugin::outputPath(const QString& configuration) const
{
    if (!open_) {
        return {};
    }
    // Ask the build tree rather than remembering: the user may have built
    // outside the IDE, or switched configuration in between.
    return LightCpp::Project::preferredExecutable(
        buildTreeFor(sourceDir_, configuration));
}

}  // namespace LightCpp::Plugin
