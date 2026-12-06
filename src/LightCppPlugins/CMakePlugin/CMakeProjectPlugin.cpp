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

/// `cmake` as the kit named it, else PATH.
QString cmakeProgram(const BuildRequest& request)
{
    // BuildRequest::compiler carries the C compiler for GNU-family projects;
    // CMake's own executable has no kit slot, so it is always looked up. A
    // future kit field can override this without touching the plugin.
    Q_UNUSED(request)
    return QStringLiteral("cmake");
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
    BuildStep step;
    step.program = cmakeProgram(request);
    step.arguments = LightCpp::Project::configureArguments(
        project, toConfiguration(request.configuration), generator,
        /*exportCompileCommands=*/true);
    step.workingDirectory = sourceDir;
    step.label = QStringLiteral("cmake configure (%1)").arg(request.configuration);
    return {step};
}

QList<BuildStep> buildStepsFor(const QString& sourceDir,
                               const BuildRequest& request)
{
    const LightCpp::Project::CMakeProject project{sourceDir};
    BuildStep step;
    step.program = cmakeProgram(request);
    step.arguments =
        LightCpp::Project::buildArguments(project, toConfiguration(request.configuration));
    // The kit's extra build-tool arguments (e.g. -j8) are appended the same way
    // the IDE appended them to a direct make call: cmake forwards them to the
    // underlying build tool after "--".
    if (!request.extraMakeArgs.isEmpty()) {
        step.arguments.append(QStringLiteral("--"));
        step.arguments.append(request.extraMakeArgs);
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
    return QStringLiteral("0.1.0");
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
    summary->producesExecutable = true;
    summary->outputPath =
        LightCpp::Project::preferredExecutable(buildTreeFor(sourceDir_, "Debug"));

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
        steps.append(configureStepsFor(sourceDir_, configuredGenerator(), request));
    }
    steps.append(buildStepsFor(sourceDir_, request));
    return steps;
}

QList<BuildStep> CMakeProjectPlugin::configureSteps(const BuildRequest& request)
{
    if (!open_) {
        return {};
    }
    return configureStepsFor(sourceDir_, configuredGenerator(), request);
}

QString CMakeProjectPlugin::configuredGenerator() const
{
    const QString configured =
        services_ != nullptr
            ? services_
                  ->pluginSetting(QStringLiteral("lightcpp.cmake.generator"))
                  .toString()
                  .trimmed()
            : QString();
    return configured.isEmpty() ? QStringLiteral("Ninja") : configured;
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
