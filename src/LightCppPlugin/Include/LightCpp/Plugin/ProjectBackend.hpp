// ProjectBackend — the extension point plugins use to teach the IDE a new
// project format.
//
// The IDE asks every loaded backend whether it can open a file; the first
// that claims it owns the open, and from then on answers for the build steps.
// Dev-C++ .dev support is the reference implementation and lives in its own
// plugin — the IDE core knows no concrete project format besides CMake.

#pragma once

#include "LightCpp/Plugin/PluginTypes.hpp"

#include <QList>
#include <QString>

namespace LightCpp::Plugin {

class ProjectBackend {
public:
    virtual ~ProjectBackend() = default;

    /// Cheap name-based check, no disk access: called for every candidate
    /// project file.
    [[nodiscard]] virtual bool canOpenProject(const QString& filePath) const = 0;

    /// The file-dialog filter this backend contributes to Open Project,
    /// e.g. "Dev-C++ (*.dev)".
    [[nodiscard]] virtual QString projectFilter() const = 0;

    /// How strongly this format should win when several descriptors share a
    /// directory (a folder holding both a `.dev` and a `.vcxproj`). Higher
    /// wins; equal ranks fall back to alphabetical order within the same
    /// format.
    ///
    /// The rank is the plugin's own statement of precedence, which is why it
    /// lives here and not in the IDE: a table of format names inside the host
    /// is exactly the kind of per-format knowledge the plugin split removed
    /// (and it silently rotted — `dsw` and `dsp` ranked above `dev` long
    /// after nothing could open them). The default sits below every format
    /// that bothers to declare one, so a plugin that does not care still
    /// loses predictably to one that does.
    [[nodiscard]] virtual int descriptorPriority() const { return 0; }

    /// Read and parse the descriptor. On success fills `summary` and keeps
    /// enough internal state to answer buildSteps() for this project — the
    /// backend holds the most recently opened project, which matches the
    /// IDE's one-open-project-at-a-time model.
    virtual bool openProject(const QString& filePath, ProjectSummary* summary,
                             QString* error) = 0;

    /// Steps to run for "Build Project". May include a configure step first.
    [[nodiscard]] virtual QList<BuildStep>
    buildSteps(const BuildRequest& request) = 0;

    /// Steps to run for "Configure Project" (empty for self-configured
    /// formats like .dev).
    [[nodiscard]] virtual QList<BuildStep>
    configureSteps(const BuildRequest& request) = 0;

    /// Steps to run for "Clean Project". The default is empty: a format that
    /// cannot clean its output says so by offering nothing, and the IDE then
    /// disables the action instead of running a command that does nothing.
    [[nodiscard]] virtual QList<BuildStep>
    cleanSteps(const BuildRequest& request)
    {
        (void)request;
        return {};
    }

    /// Steps to run for "Install Project". Empty when the format has no
    /// install step.
    [[nodiscard]] virtual QList<BuildStep>
    installSteps(const BuildRequest& request)
    {
        (void)request;
        return {};
    }

    /// Steps to run for "Deploy Project" (packaging / publishing the build
    /// output). Empty when the format has no deploy step.
    [[nodiscard]] virtual QList<BuildStep>
    deploySteps(const BuildRequest& request)
    {
        (void)request;
        return {};
    }

    /// Names of the build targets the project offers (for example the
    /// executables of a multi-target CMake project). Empty means "no target
    /// choice", which is the common case for single-output formats.
    [[nodiscard]] virtual QStringList buildTargets() const { return {}; }

    /// The file a build in `configuration` produces, or empty when the
    /// backend cannot name one. The summary's outputPath is a snapshot taken
    /// at open time; this answers for the configuration the user actually
    /// built, so Run Project never starts a stale binary from another profile.
    /// The default suits backends whose output does not depend on the
    /// configuration.
    [[nodiscard]] virtual QString outputPath(const QString& configuration) const
    {
        (void)configuration;
        return {};
    }
};

}  // namespace LightCpp::Plugin

Q_DECLARE_INTERFACE(LightCpp::Plugin::ProjectBackend,
                    "org.lightcpp.ProjectBackend/1.0")
