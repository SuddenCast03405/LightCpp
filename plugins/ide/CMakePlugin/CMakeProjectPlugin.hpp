// CMakeProjectPlugin — CMake as a ProjectBackend, not as a special case.
//
// CMake was the last concrete project format compiled into the IDE: MainWindow
// held a `LightCpp::Project::CMakeProject` member, branched on
// `projectKind_ == CMake` in six places, and called cmake/make by name. Every
// other format went through ProjectBackend. That meant the IDE's "generic"
// project path was only ever exercised by plugins, while the one format most
// users open took a parallel road — and the two roads drifted (configure
// existed only for CMake, output resolution only for plugins).
//
// This plugin takes the CMake road through the same interface everybody else
// uses. What stays in the IDE is what is genuinely format-independent: the
// kit's configured compiler and make, the selected configuration, running the
// resulting binary. What moves here is everything CMake-shaped: where the
// build tree lives, what to invoke, and what the binary is called.
//
// The two things this backend cannot express are configure-only (a step the
// other formats do not have) and the pre-build compile_commands.json refresh.
// Both are still available to the host through the CMakeImport interface
// below, which is the honest way to say "this format has a capability the
// others do not" without teaching the host the format.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

namespace LightCpp::Plugin::CMakeBackend {

/// The build tree CMake configures into for a given source directory and
/// configuration, following the IDE's long-standing layout
/// (`<source>/<Debug|Release|RelWithDebInfo>`).
[[nodiscard]] QString buildTreeFor(const QString& sourceDir,
                                   const QString& configuration);

/// The cmake configure command line for `request`.
/// `projectDirectories` is the source dir; kept as a parameter list so the
/// signature mirrors ProjectBackend's step builders.
[[nodiscard]] QList<BuildStep>
configureStepsFor(const QString& sourceDir, const QString& generator,
                  const BuildRequest& request);

/// The build command line for `request`.
[[nodiscard]] QList<BuildStep> buildStepsFor(const QString& sourceDir,
                                             const BuildRequest& request);

/// The clean command line (`cmake --build <tree> --target clean`). Empty
/// until the build tree has been configured — there is nothing to clean
/// before a cache exists.
[[nodiscard]] QList<BuildStep> cleanStepsFor(const QString& sourceDir,
                                             const BuildRequest& request);

/// The install command line (`cmake --install <tree>`). Empty until the
/// build tree has been configured.
[[nodiscard]] QList<BuildStep> installStepsFor(const QString& sourceDir,
                                              const BuildRequest& request);

/// The packaging command line (`cpack --config <tree>/CPackConfig.cmake`),
/// or empty when the project declares no CPack configuration.
[[nodiscard]] QList<BuildStep> deployStepsFor(const QString& sourceDir,
                                              const BuildRequest& request);

}  // namespace LightCpp::Plugin::CMakeBackend

namespace LightCpp::Plugin {

class CMakeProjectPlugin : public QObject,
                           public Plugin,
                           public ProjectBackend {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ProjectBackend)

public:
    explicit CMakeProjectPlugin(QObject* parent = nullptr);
    ~CMakeProjectPlugin() override;

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    // --- ProjectBackend ----------------------------------------------------
    [[nodiscard]] bool canOpenProject(const QString& filePath) const override;
    [[nodiscard]] QString projectFilter() const override;
    /// CMake sits at the top: a folder holding both a CMakeLists.txt and a
    /// stray project file is a CMake project, and CMake has no plugin
    /// dependency of its own to defer to.
    [[nodiscard]] int descriptorPriority() const override { return 100; }
    bool openProject(const QString& filePath, ProjectSummary* summary,
                     QString* error) override;
    [[nodiscard]] QList<BuildStep>
    buildSteps(const BuildRequest& request) override;
    [[nodiscard]] QList<BuildStep>
    configureSteps(const BuildRequest& request) override;
    [[nodiscard]] QList<BuildStep>
    cleanSteps(const BuildRequest& request) override;
    [[nodiscard]] QList<BuildStep>
    installSteps(const BuildRequest& request) override;
    [[nodiscard]] QList<BuildStep>
    deploySteps(const BuildRequest& request) override;
    [[nodiscard]] QStringList buildTargets() const override;
    [[nodiscard]] QString outputPath(const QString& configuration) const override;

private:
    IdeServices* services_ = nullptr;
    QString sourceDir_;
    bool open_ = false;
};

}  // namespace LightCpp::Plugin
