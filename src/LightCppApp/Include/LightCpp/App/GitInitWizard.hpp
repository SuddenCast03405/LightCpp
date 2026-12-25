// GitInitWizard — the guided "Initialise Repository" flow.
//
// Four pages: target folder, local init vs remote clone, options (URL,
// initial branch, optional first files/commit) and a final summary. The
// wizard only collects the choices; MainWindow queues the git commands.

#pragma once

#include <QString>
#include <QWizard>

class QCheckBox;
class QLineEdit;
class QRadioButton;

namespace LightCpp::App {

struct GitInitResult {
    enum class Mode { InitLocal, CloneRemote };

    Mode mode = Mode::InitLocal;
    QString directory;
    QString remoteUrl;
    QString branch;
    bool initialCommit = false;
    bool createReadme = false;
    bool createGitignore = false;
};

class DirectoryPage;
class ModePage;
class OptionsPage;
class SummaryPage;

class GitInitWizard : public QWizard {
    Q_OBJECT
public:
    explicit GitInitWizard(const QString& workingDirectory,
                           QWidget* parent = nullptr);

    /// Pre-select "clone a remote repository" (the File > Clone action).
    void setCloneMode(bool clone);

    [[nodiscard]] GitInitResult result() const;

protected:
    bool validateCurrentPage() override;

private:
    DirectoryPage* directoryPage_ = nullptr;
    ModePage* modePage_ = nullptr;
    OptionsPage* optionsPage_ = nullptr;
    SummaryPage* summaryPage_ = nullptr;
};

}  // namespace LightCpp::App
