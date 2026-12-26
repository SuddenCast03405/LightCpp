// ProjectWizard — the multi-page "New Project" flow.
//
// The host owns the pages (template, project, optional class information,
// kit, management); plugins only supply template metadata and, for legacy
// ProjectCreator plugins, the files themselves. Nothing here knows a concrete
// language or build system.

#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWizard>

namespace LightCpp::App {

struct ProjectWizardTemplate {
    QString name;
    QString description;
    QString language;
    QStringList platforms;
    QStringList tags;
    QString icon;
    QString defaultName;
    QStringList files;
    bool requiresQt = false;
    bool classWizard = false;
    QStringList baseClasses;
    bool needsKit = false;
};

struct ProjectWizardKit {
    QString id;
    QString name;
    QString detail;
    bool suitable = false;
    QStringList configurations;
    /// Optional mapping from configuration name to actual build subdirectory
    /// (e.g. "RelWithDebInfo" -> "Release") supplied by the backend/host.
    QHash<QString, QString> buildDirNames;
};

struct ProjectWizardResult {
    int templateIndex = -1;
    QString projectName;
    QString location;
    QString solutionName;
    bool sameDirectory = true;
    QString projectDirectory;
    QString kitId;
    QStringList configurations;
    bool initGit = false;
    /// The open project the new one is registered into as a subproject, or
    /// empty when it is created as a standalone project. Same meaning as the
    /// subproject combo on the management page.
    QString subprojectRoot;
    bool classWizard = false;
    QString className;
    QString baseClass;
    QString headerFile;
    QString sourceFile;
    QString formFile;
    bool generateForm = true;
};

class ProjectWizard : public QWizard {
    Q_OBJECT
public:
    ProjectWizard(QVector<ProjectWizardTemplate> templates,
                  QVector<ProjectWizardKit> kits, QString defaultLocation,
                  QString currentProject, QWidget* parent = nullptr);

    [[nodiscard]] ProjectWizardResult projectResult() const;

private:
    QVector<ProjectWizardTemplate> templates_;
    QVector<ProjectWizardKit> kits_;
    ProjectWizardResult result_;
    QString currentProject_;
};

}  // namespace LightCpp::App
