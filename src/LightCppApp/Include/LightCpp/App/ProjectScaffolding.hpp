// ProjectScaffolding — write a plugin template or a generated Qt class to
// disk. Kept out of MainWindow so the file layout can be tested without a
// window.

#pragma once

#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"

#include <QString>

namespace LightCpp::App {

struct ProjectWizardResult;

/// A CMake target/namespace-safe spelling of the user's project name.
[[nodiscard]] QString sanitizedProjectName(const QString& name);

/// Write a declarative project template under `root`. Returns the descriptor
/// path (or `root` when the template has none) and fills `error` on failure.
[[nodiscard]] QString writeProjectTemplate(
    const QString& root,
    const LightCpp::Plugin::ProjectTemplateDefinition& definition,
    const QString& projectName, QString* error);

/// Generate the Qt class skeleton described on the class-information page.
/// Only the widget bases the wizard offers are accepted; the generated files
/// are written beside the template's CMakeLists.txt.
[[nodiscard]] bool writeGeneratedQtClass(const QString& root,
                                         const ProjectWizardResult& info,
                                         QString* error);

/// Synchronously run `git init` in a freshly created project.
/// GUI callers should prefer asynchronous `GitClient::run({"init"}, ...)`
/// so slow or missing git installations cannot stall the UI thread.
[[nodiscard]] bool initializeGitRepository(const QString& root,
                                           const QString& gitPath,
                                           QString* error);

/// Register `projectRoot` as a subproject of `parentRoot`. The parent's
/// descriptor gains one directory-relative `add_subdirectory(...)` line (or
/// the equivalent for formats whose descriptor is not CMake), and calling it
/// twice with the same directory is a no-op so a retried create cannot add
/// the same entry twice. Formats this function does not know how to register
/// return false with `error` set — the caller then tells the user instead of
/// pretending the choice did something.
[[nodiscard]] bool addSubproject(const QString& parentRoot,
                                 const QString& projectRoot, QString* error);

/// Remove `projectRoot` from `parentRoot`'s registration. Used to undo a
/// registration when the new project could not be created after all.
[[nodiscard]] bool removeSubproject(const QString& parentRoot,
                                    const QString& projectRoot, QString* error);

}  // namespace LightCpp::App
