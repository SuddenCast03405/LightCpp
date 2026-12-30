// RunConfiguration — the per-project run settings edited in the IDE:
// program arguments, working directory and environment variables.
//
// The settings are stored in one JSON file under the IDE's config directory,
// keyed by the project descriptor's absolute path, so a project keeps its run
// configuration across sessions without adding a file to the user's
// repository.

#pragma once

#include <QDialog>
#include <QHash>
#include <QString>
#include <QStringList>

class QLineEdit;
class QPlainTextEdit;

namespace LightCpp::App {

struct ProjectRunConfiguration {
    QStringList arguments;      // one entry per argument, already split
    QString workingDirectory;   // empty = the project root (backend default)
    QStringList environment;    // "NAME=value" entries
    [[nodiscard]] bool isEmpty() const
    {
        return arguments.isEmpty() && workingDirectory.trimmed().isEmpty()
               && environment.isEmpty();
    }
};

class RunConfigurationStore {
public:
    /// `<config dir>/run-config.json`.
    [[nodiscard]] static QString defaultStorePath();

    /// Read every stored project configuration from `path`. A missing or
    /// unreadable file is an empty map: a broken optional file must never
    /// stop a project from opening.
    [[nodiscard]] static QHash<QString, ProjectRunConfiguration>
    loadFromFile(const QString& path);

    /// Write `configs` to `path` (creating parent directories).
    static bool saveToFile(const QString& path,
                           const QHash<QString, ProjectRunConfiguration>& configs,
                           QString* error = nullptr);

    /// The configuration saved for `projectPath` (keyed by its absolute path).
    [[nodiscard]] static ProjectRunConfiguration
    loadForProject(const QString& projectPath, const QString& storePath = QString());

    /// Save (or remove, when `config` is empty) the configuration for
    /// `projectPath`.
    static bool saveForProject(const QString& projectPath,
                               const ProjectRunConfiguration& config,
                               QString* error = nullptr,
                               const QString& storePath = QString());
};

/// Dialog for editing ProjectRunConfiguration. One argument per line and one
/// NAME=value per line keep values with spaces and '=' unambiguous.
class RunConfigurationDialog : public QDialog {
    Q_OBJECT

public:
    explicit RunConfigurationDialog(const ProjectRunConfiguration& initial,
                                    const QString& projectRoot,
                                    QWidget* parent = nullptr);

    [[nodiscard]] ProjectRunConfiguration configuration() const;

private:
    QPlainTextEdit* argumentsEdit_ = nullptr;
    QLineEdit* workingDirectoryEdit_ = nullptr;
    QPlainTextEdit* environmentEdit_ = nullptr;
    QString projectRoot_;
};

}  // namespace LightCpp::App
