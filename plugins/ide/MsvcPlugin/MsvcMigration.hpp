// MsvcMigration — read Visual Studio solutions on any platform, and migrate.
//
// The MsvcProject model already parses a .vcxproj/.vcproj without MSBuild.
// What is still Windows-only is the *solution* around it and the surrounding
// ecosystem: project dependencies, the startup project, property sheets,
// NuGet/vcpkg packages. All of that is XML/text, so it can be read anywhere —
// which is what makes a read-only solution view and a CMake export possible
// on Linux and macOS.
//
// Nothing here runs MSBuild. The build path stays Windows-only; this module
// only answers "what is in this solution" and "what would the CMake project
// look like".

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "LightCpp/Project/MsvcProject.hpp"

namespace LightCpp::Plugins::Msvc {

struct MsvcSolutionProject {
    QString name;
    QString path;  ///< absolute path to the .vcxproj/.vcproj
    QString guid;  ///< including braces, as written
    QString typeGuid;
    QStringList dependencies;  ///< GUIDs from ProjectDependencies

    [[nodiscard]] bool isFolder() const;
};

struct MsvcSolution {
    QString path;
    QString name;
    QString directory;
    QList<MsvcSolutionProject> projects;
    /// Visual Studio stores the startup project in the binary .suo, not in
    /// the .sln. The first non-folder project is the best available default;
    /// the host can let the user override it.
    QString startupProject;

    [[nodiscard]] const MsvcSolutionProject* projectByName(
        const QString& name) const;
};

/// Parse a `.sln` file. Missing/unreadable files return an empty solution.
[[nodiscard]] MsvcSolution readSolution(const QString& path);

/// Local property sheets imported by `projectPath`, recursively, in import
/// order. System sheets (Microsoft.Cpp.*) are skipped: they do not exist on
/// this machine and carry nothing a CMake export can use.
[[nodiscard]] QStringList propertySheetChain(const QString& projectPath);

struct MsvcPackage {
    QString id;
    QString version;
    QString manager;  ///< "nuget" / "vcpkg"
};

/// Packages declared by the project: `packages.config`, `PackageReference`
/// items and a `vcpkg.json` next to (or above) the project.
[[nodiscard]] QList<MsvcPackage> packagesFor(const QString& projectPath);

/// One-way export of a parsed project to CMakeLists.txt text. `solutionDir`
/// expands $(SolutionDir) in the output path.
[[nodiscard]] QString msvcProjectToCMake(
    const LightCpp::Project::MsvcProject& project,
    const QString& solutionDir = {});

}  // namespace LightCpp::Plugins::Msvc
