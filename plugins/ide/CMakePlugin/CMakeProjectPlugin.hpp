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
//
// The plugin also owns the CMake settings page: install prefix, cache
// variable overrides, extra configure arguments and CMakePresets selection.
// They live here rather than in the IDE's preferences because only this
// backend knows what a CMake cache variable or a configure preset means.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

namespace LightCpp::Plugin::CMakeBackend {

/// The values the CMake settings page saves. Empty members mean "follow the
/// kit / the selected configuration", which is the behaviour the backend had
/// before the page existed.
struct CMakeUserOptions {
    QString installPrefix;          ///< CMAKE_INSTALL_PREFIX / --prefix
    QStringList cacheVariables;     ///< "NAME=VALUE" or "NAME:TYPE=VALUE" lines
    QStringList extraArguments;     ///< extra configure arguments, one per line
    bool usePresets = false;        ///< drive configure/build through presets
    QString configurePreset;        ///< empty = first configure preset
    QString buildPreset;            ///< empty = matching/first build preset
};

/// The build tree CMake configures into for a given source directory and
/// configuration, following the IDE's long-standing layout
/// (`<source>/<Debug|Release|RelWithDebInfo>`).
[[nodiscard]] QString buildTreeFor(const QString& sourceDir,
                                   const QString& configuration);

/// Normalises "KEY=VALUE" / "KEY:TYPE=VALUE" lines into `-D...` arguments.
/// Lines without a valid variable name or without `=` are ignored: a typo
/// must not turn into an option-like argument on CMake's command line.
[[nodiscard]] QStringList cacheVariableArguments(const QStringList& lines);

/// Which CMakePresets.json entry drives configure and build. `active` is
/// true when the settings ask for presets; an empty configurePreset means
/// configure falls back to the plain command line, and an empty buildPreset
/// means build falls back to `cmake --build <tree>`.
struct CMakePresetSelection {
    bool active = false;
    QString configurePreset;
    QString buildPreset;
    QString binaryDir;  ///< absolute configure preset binaryDir, or empty
};

/// Resolves the preset names against CMakePresets.json / CMakeUserPresets.json
/// in `sourceDir`. A requested name that the files do not list is kept as
/// typed (CMake reports the unknown preset itself); an automatic choice only
/// ever picks a preset that is really listed.
[[nodiscard]] CMakePresetSelection
selectPresets(const QString& sourceDir, const CMakeUserOptions& options);

/// The tree for `configuration`: the preset's binaryDir when presets are
/// active and name one, else buildTreeFor().
[[nodiscard]] QString effectiveBuildTree(const QString& sourceDir,
                                         const QString& configuration,
                                         const CMakeUserOptions& options);

/// The options the plugin's settings page saved under `pluginId`.
[[nodiscard]] CMakeUserOptions readCMakeUserOptions(
    const IdeServices* services, const QString& pluginId);

/// The cmake configure command line for `request`.
/// `projectDirectories` is the source dir; kept as a parameter list so the
/// signature mirrors ProjectBackend's step builders.
[[nodiscard]] QList<BuildStep>
configureStepsFor(const QString& sourceDir, const QString& generator,
                  const BuildRequest& request,
                  const CMakeUserOptions& options = {});

/// The build command line for `request`.
[[nodiscard]] QList<BuildStep> buildStepsFor(const QString& sourceDir,
                                             const BuildRequest& request,
                                             const CMakeUserOptions& options = {});

/// The clean command line (`cmake --build <tree> --target clean`). Empty
/// until the build tree has been configured — there is nothing to clean
/// before a cache exists.
[[nodiscard]] QList<BuildStep> cleanStepsFor(const QString& sourceDir,
                                             const BuildRequest& request,
                                             const CMakeUserOptions& options = {});

/// The install command line (`cmake --install <tree>`). Empty until the
/// build tree has been configured.
[[nodiscard]] QList<BuildStep> installStepsFor(const QString& sourceDir,
                                              const BuildRequest& request,
                                              const CMakeUserOptions& options = {});

/// The packaging command line (`cpack --config <tree>/CPackConfig.cmake`),
/// or empty when the project declares no CPack configuration.
[[nodiscard]] QList<BuildStep> deployStepsFor(const QString& sourceDir,
                                              const BuildRequest& request,
                                              const CMakeUserOptions& options = {});

}  // namespace LightCpp::Plugin::CMakeBackend

namespace LightCpp::Plugin {

class CMakeProjectPlugin : public QObject,
                           public Plugin,
                           public ProjectBackend,
                           public SettingsSchemaProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ProjectBackend
                     LightCpp::Plugin::SettingsSchemaProvider)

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

    // --- SettingsSchemaProvider -------------------------------------------
    [[nodiscard]] PluginSettingsSchema settingsSchema() const override;

private:
    [[nodiscard]] CMakeBackend::CMakeUserOptions userOptions() const;

    IdeServices* services_ = nullptr;
    QString sourceDir_;
    bool open_ = false;
};

}  // namespace LightCpp::Plugin
