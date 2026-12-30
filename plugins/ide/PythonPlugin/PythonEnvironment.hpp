// PythonEnvironment — which interpreter a project actually uses.
//
// Python projects keep their environment in a directory next to the source
// (`.venv`, `venv`, `env`, `ENV`) or in a tool-managed location (Conda,
// Poetry, uv). The backend already recognises the descriptor files; this
// module turns them into a concrete interpreter path and the commands the
// IDE needs: package listing, linting, formatting and test discovery.
//
// Discovery is filesystem-only. Poetry's environment location is the one
// thing that normally needs `poetry env info`; when the tool is not run, the
// project is still usable through `poetry run`, which is what the commands
// below use.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Python {

struct PythonEnvironment {
    QString kind;        ///< "venv" / "conda" / "poetry" / "uv" / "system"
    QString root;        ///< environment directory, empty for system
    QString interpreter; ///< python executable
    QString manager;     ///< "pip" / "poetry" / "uv" / "conda"
};

/// Environments visible from `projectDir`, best first.
[[nodiscard]] QList<PythonEnvironment> discoverEnvironments(
    const QString& projectDir);

/// The interpreter to run: the first discovered environment, else the
/// `python3`/`python` found on PATH.
[[nodiscard]] PythonEnvironment preferredEnvironment(const QString& projectDir);

struct PythonPackage {
    QString name;
    QString version;
};

/// Parse `pip list --format=json`.
[[nodiscard]] QList<PythonPackage> parsePackageList(const QString& json);

/// `ruff check .` / `black --check .` (or `ruff format --check .`).
[[nodiscard]] QStringList lintCommand(const PythonEnvironment& environment,
                                      const QString& projectDir,
                                      const QString& tool);
[[nodiscard]] QStringList formatCommand(const PythonEnvironment& environment,
                                        const QString& projectDir,
                                        const QString& tool);

}  // namespace LightCpp::Plugins::Python
