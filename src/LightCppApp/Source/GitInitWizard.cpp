#include "LightCpp/App/GitInitWizard.hpp"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QRadioButton>
#include <QRegularExpression>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWizardPage>

#include <functional>
#include <utility>

namespace LightCpp::App {

class DirectoryPage : public QWizardPage {
public:
    explicit DirectoryPage(QWidget* parent = nullptr) : QWizardPage(parent)
    {
        setTitle(QCoreApplication::translate("GitInitWizard", "Repository Folder"));
        setSubTitle(QCoreApplication::translate("GitInitWizard", "Choose the folder where the repository will live. "
                          "For a clone, this is the folder to clone into."));
        auto* layout = new QVBoxLayout(this);

        auto* row = new QHBoxLayout;
        directoryEdit_ = new QLineEdit(this);
        directoryEdit_->setObjectName(QStringLiteral("gitWizardDirectory"));
        directoryEdit_->setPlaceholderText(
            QCoreApplication::translate("GitInitWizard", "Folder path — use Browse or Open Project to pick one"));
        auto* browseButton = new QToolButton(this);
        browseButton->setObjectName(QStringLiteral("gitWizardBrowse"));
        browseButton->setText(QCoreApplication::translate("GitInitWizard", "Browse..."));
        auto* projectButton = new QToolButton(this);
        projectButton->setObjectName(QStringLiteral("gitWizardOpenProject"));
        projectButton->setText(QCoreApplication::translate("GitInitWizard", "Open Project..."));
        row->addWidget(directoryEdit_, 1);
        row->addWidget(browseButton);
        row->addWidget(projectButton);
        layout->addLayout(row);

        hint_ = new QLabel(this);
        hint_->setObjectName(QStringLiteral("gitWizardFolderHint"));
        hint_->setWordWrap(true);
        hint_->setStyleSheet(QStringLiteral("color: gray;"));
        layout->addWidget(hint_);
        layout->addStretch(1);
        updateHint();

        connect(directoryEdit_, &QLineEdit::textChanged, this,
                [this](const QString&) {
                    updateHint();
                    emit completeChanged();
                });
        connect(browseButton, &QToolButton::clicked, this, [this] {
            const QString start = directoryEdit_->text().trimmed();
            const QString chosen = QFileDialog::getExistingDirectory(
                this, QCoreApplication::translate("GitInitWizard", "Repository Folder"),
                start.isEmpty() ? QDir::homePath() : start);
            if (!chosen.isEmpty()) {
                directoryEdit_->setText(QDir::toNativeSeparators(chosen));
            }
        });
        connect(projectButton, &QToolButton::clicked, this, [this] {
            const QString start = directoryEdit_->text().trimmed();
            const QString file = QFileDialog::getOpenFileName(
                this, QCoreApplication::translate("GitInitWizard", "Open Project"),
                start.isEmpty() ? QDir::homePath() : start,
                QCoreApplication::translate("GitInitWizard", "Project Files (CMakeLists.txt *.cmake);;All Files (*)"));
            if (!file.isEmpty()) {
                directoryEdit_->setText(
                    QDir::toNativeSeparators(QFileInfo(file).absolutePath()));
            }
        });
    }

    void setDirectory(const QString& path)
    {
        directoryEdit_->setText(QDir::toNativeSeparators(path));
        updateHint();
    }

    /// The subtitle used to say "No folder is open" even when the wizard had
    /// been given the open project's folder. Keep it in step with the field.
    void updateHint()
    {
        const QString path = directoryEdit_->text().trimmed();
        if (path.isEmpty()) {
            hint_->setText(QCoreApplication::translate(
                "GitInitWizard", "No folder is open. Pick a folder, or choose a project file to use its folder."));
        } else {
            hint_->setText(QCoreApplication::translate(
                "GitInitWizard", "Using %1.").arg(QDir::toNativeSeparators(path)));
        }
    }

    QString directory() const
    {
        const QString text = directoryEdit_->text().trimmed();
        return text.isEmpty() ? QString() : QDir(text).absolutePath();
    }

    bool isComplete() const override
    {
        const QString path = directoryEdit_->text().trimmed();
        if (path.isEmpty()) {
            return false;
        }
        const QFileInfo info(path);
        return !info.exists() || info.isDir();
    }

private:
    QLineEdit* directoryEdit_ = nullptr;
    QLabel* hint_ = nullptr;
};

class ModePage : public QWizardPage {
public:
    explicit ModePage(QWidget* parent = nullptr) : QWizardPage(parent)
    {
        setTitle(QCoreApplication::translate("GitInitWizard", "Repository Type"));
        setSubTitle(QCoreApplication::translate("GitInitWizard", "Create a new local repository, or clone an "
                          "existing remote repository."));
        auto* layout = new QVBoxLayout(this);
        initButton_ = new QRadioButton(
            QCoreApplication::translate("GitInitWizard", "Create a new local repository"), this);
        initButton_->setObjectName(QStringLiteral("gitWizardInitMode"));
        initButton_->setChecked(true);
        cloneButton_ = new QRadioButton(
            QCoreApplication::translate("GitInitWizard", "Clone a remote repository"), this);
        cloneButton_->setObjectName(QStringLiteral("gitWizardCloneMode"));
        layout->addWidget(initButton_);
        layout->addWidget(cloneButton_);
        layout->addStretch(1);
    }

    [[nodiscard]] bool isClone() const { return cloneButton_->isChecked(); }

    QRadioButton* initButton() const { return initButton_; }
    QRadioButton* cloneButton() const { return cloneButton_; }

private:
    QRadioButton* initButton_ = nullptr;
    QRadioButton* cloneButton_ = nullptr;
};

class OptionsPage : public QWizardPage {
public:
    explicit OptionsPage(QWidget* parent = nullptr) : QWizardPage(parent)
    {
        setTitle(QCoreApplication::translate("GitInitWizard", "Options"));
        setSubTitle(QCoreApplication::translate("GitInitWizard", "Configure the remote, the initial branch and the "
                          "optional first commit."));
        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        urlEdit_ = new QLineEdit(this);
        urlEdit_->setObjectName(QStringLiteral("gitWizardRemoteUrl"));
        urlEdit_->setPlaceholderText(
            QStringLiteral("https://github.com/user/repository.git"));
        form->addRow(QCoreApplication::translate("GitInitWizard", "Remote URL:"), urlEdit_);

        branchEdit_ = new QLineEdit(this);
        branchEdit_->setObjectName(QStringLiteral("gitWizardBranch"));
        branchEdit_->setPlaceholderText(QStringLiteral("main"));
        form->addRow(QCoreApplication::translate("GitInitWizard", "Initial branch:"), branchEdit_);
        layout->addLayout(form);

        initialCommit_ = new QCheckBox(
            QCoreApplication::translate("GitInitWizard", "Create an initial commit"), this);
        initialCommit_->setObjectName(
            QStringLiteral("gitWizardInitialCommit"));
        readme_ = new QCheckBox(QCoreApplication::translate("GitInitWizard", "Add README.md"), this);
        readme_->setObjectName(QStringLiteral("gitWizardReadme"));
        gitignore_ = new QCheckBox(QCoreApplication::translate("GitInitWizard", "Add .gitignore"), this);
        gitignore_->setObjectName(QStringLiteral("gitWizardGitignore"));
        readme_->setChecked(true);
        gitignore_->setChecked(true);
        layout->addWidget(initialCommit_);
        layout->addWidget(readme_);
        layout->addWidget(gitignore_);
        layout->addStretch(1);

        connect(urlEdit_, &QLineEdit::textChanged, this,
                [this](const QString&) { emit completeChanged(); });
        setMode(false);
    }

    void setMode(bool clone)
    {
        urlEdit_->setEnabled(clone);
        initialCommit_->setEnabled(!clone);
        readme_->setEnabled(!clone);
        gitignore_->setEnabled(!clone);
        emit completeChanged();
    }

    bool isComplete() const override
    {
        if (!urlEdit_->isEnabled()) {
            return true;
        }
        return !urlEdit_->text().trimmed().isEmpty();
    }

    QString remoteUrl() const { return urlEdit_->text().trimmed(); }
    QString branch() const { return branchEdit_->text().trimmed(); }
    bool initialCommit() const
    {
        return initialCommit_->isEnabled() && initialCommit_->isChecked();
    }
    bool createReadme() const
    {
        return readme_->isEnabled() && readme_->isChecked();
    }
    bool createGitignore() const
    {
        return gitignore_->isEnabled() && gitignore_->isChecked();
    }

private:
    QLineEdit* urlEdit_ = nullptr;
    QLineEdit* branchEdit_ = nullptr;
    QCheckBox* initialCommit_ = nullptr;
    QCheckBox* readme_ = nullptr;
    QCheckBox* gitignore_ = nullptr;
};

class SummaryPage : public QWizardPage {
public:
    SummaryPage(std::function<GitInitResult()> provider, QWidget* parent)
        : QWizardPage(parent), provider_(std::move(provider))
    {
        setTitle(QCoreApplication::translate("GitInitWizard", "Summary"));
        setSubTitle(QCoreApplication::translate("GitInitWizard", "Review the settings, then click Finish."));
        setFinalPage(true);
        auto* layout = new QVBoxLayout(this);
        summary_ = new QLabel(this);
        summary_->setObjectName(QStringLiteral("gitWizardSummary"));
        summary_->setWordWrap(true);
        summary_->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(summary_);
        layout->addStretch(1);
    }

protected:
    void initializePage() override
    {
        const GitInitResult result = provider_();
        QStringList lines;
        if (result.mode == GitInitResult::Mode::CloneRemote) {
            lines << QCoreApplication::translate("GitInitWizard", "Action: clone a remote repository")
                  << QCoreApplication::translate("GitInitWizard", "Remote URL: %1").arg(result.remoteUrl)
                  << QCoreApplication::translate("GitInitWizard", "Folder: %1")
                         .arg(QDir::toNativeSeparators(result.directory))
                  << QCoreApplication::translate("GitInitWizard", "Branch: %1")
                         .arg(result.branch.isEmpty()
                                  ? QCoreApplication::translate("GitInitWizard", "(remote default)")
                                  : result.branch);
        } else {
            lines << QCoreApplication::translate("GitInitWizard", "Action: create a local repository")
                  << QCoreApplication::translate("GitInitWizard", "Folder: %1")
                         .arg(QDir::toNativeSeparators(result.directory))
                  << QCoreApplication::translate("GitInitWizard", "Initial branch: %1")
                         .arg(result.branch.isEmpty()
                                  ? QCoreApplication::translate("GitInitWizard", "(git default)")
                                  : result.branch);
            QStringList extras;
            if (result.createReadme) {
                extras << QStringLiteral("README.md");
            }
            if (result.createGitignore) {
                extras << QStringLiteral(".gitignore");
            }
            lines << QCoreApplication::translate("GitInitWizard", "Files: %1")
                         .arg(extras.isEmpty() ? QCoreApplication::translate("GitInitWizard", "(none)")
                                               : extras.join(QStringLiteral(", ")));
            lines << QCoreApplication::translate("GitInitWizard", "Initial commit: %1")
                         .arg(result.initialCommit ? QCoreApplication::translate("GitInitWizard", "yes")
                                                   : QCoreApplication::translate("GitInitWizard", "no"));
        }
        QString html;
        for (const QString& line : lines) {
            html += QStringLiteral("<p>%1</p>").arg(line.toHtmlEscaped());
        }
        summary_->setText(html);
    }

private:
    std::function<GitInitResult()> provider_;
    QLabel* summary_ = nullptr;
};

GitInitWizard::GitInitWizard(const QString& workingDirectory, QWidget* parent)
    : QWizard(parent)
{
    setWindowTitle(tr("Initialise Git Repository"));
    setObjectName(QStringLiteral("gitInitWizard"));
    setWizardStyle(QWizard::ModernStyle);
    setOption(QWizard::NoBackButtonOnStartPage, true);
    setMinimumWidth(560);

    directoryPage_ = new DirectoryPage(this);
    modePage_ = new ModePage(this);
    optionsPage_ = new OptionsPage(this);
    summaryPage_ = new SummaryPage([this] { return result(); }, this);

    if (!workingDirectory.isEmpty()) {
        directoryPage_->setDirectory(workingDirectory);
    }

    addPage(directoryPage_);
    addPage(modePage_);
    addPage(optionsPage_);
    addPage(summaryPage_);

    connect(modePage_->cloneButton(), &QRadioButton::toggled, this,
            [this](bool clone) {
                optionsPage_->setMode(clone);
                optionsPage_->setTitle(clone ? tr("Clone Options")
                                             : tr("Repository Options"));
            });
    connect(modePage_->initButton(), &QRadioButton::toggled, this,
            [this](bool init) {
                if (init) {
                    optionsPage_->setMode(false);
                    optionsPage_->setTitle(tr("Repository Options"));
                }
            });
}

void GitInitWizard::setCloneMode(bool clone)
{
    if (modePage_ == nullptr) {
        return;
    }
    modePage_->cloneButton()->setChecked(clone);
    if (!clone) {
        modePage_->initButton()->setChecked(true);
    }
    if (optionsPage_ != nullptr) {
        optionsPage_->setMode(clone);
        optionsPage_->setTitle(clone ? tr("Clone Options")
                                     : tr("Repository Options"));
    }
}

GitInitResult GitInitWizard::result() const
{
    GitInitResult out;
    const bool clone = modePage_ != nullptr && modePage_->isClone();
    out.mode = clone ? GitInitResult::Mode::CloneRemote
                     : GitInitResult::Mode::InitLocal;
    out.directory = directoryPage_ != nullptr ? directoryPage_->directory()
                                              : QString();
    if (clone) {
        out.remoteUrl = optionsPage_->remoteUrl();
        out.branch = optionsPage_->branch();
    } else {
        out.branch = optionsPage_->branch();
        out.initialCommit = optionsPage_->initialCommit();
        out.createReadme = optionsPage_->createReadme();
        out.createGitignore = optionsPage_->createGitignore();
    }
    return out;
}

bool GitInitWizard::validateCurrentPage()
{
    if (currentId() == 1 && !modePage_->isClone()) {
        const QString dir = directoryPage_->directory();
        if (dir.isEmpty() || !QFileInfo(dir).isDir()) {
            QMessageBox::warning(
                this, tr("Initialise Git Repository"),
                tr("Choose an existing folder for the new repository."));
            return false;
        }
    }
    if (currentId() == 2) {
        if (modePage_->isClone()) {
            const QString dir = directoryPage_->directory();
            const QFileInfo info(dir);
            if (info.exists() && !info.isDir()) {
                QMessageBox::warning(
                    this, tr("Clone Repository"),
                    tr("The target is not a folder:\n%1")
                        .arg(QDir::toNativeSeparators(dir)));
                return false;
            }
            if (info.isDir() && !QDir(dir).isEmpty()) {
                QMessageBox::warning(
                    this, tr("Clone Repository"),
                    tr("The target folder is not empty:\n%1")
                        .arg(QDir::toNativeSeparators(dir)));
                return false;
            }
            if (optionsPage_->remoteUrl().isEmpty()) {
                QMessageBox::warning(this, tr("Clone Repository"),
                                     tr("Enter a repository URL."));
                return false;
            }
        }
        const QString branch = optionsPage_->branch();
        if (!branch.isEmpty()) {
            static const QRegularExpression validBranch(
                QStringLiteral("^[^\\s-][^\\s]*$"));
            if (!validBranch.match(branch).hasMatch()) {
                QMessageBox::warning(
                    this, tr("Git Branch"),
                    tr("Enter a branch name without spaces; it must not "
                       "start with '-'."));
                return false;
            }
        }
    }
    return QWizard::validateCurrentPage();
}

}  // namespace LightCpp::App
