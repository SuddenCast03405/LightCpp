// GitHistoryDialog — implementation. See the header for the sync/async split.

#include "LightCpp/App/GitHistoryDialog.hpp"

#include "LightCpp/App/GitClient.hpp"
#include "LightCpp/App/ToolchainPaths.hpp"
#include "LightCpp/Workbench/GitModel.hpp"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace Git = LightCpp::Workbench::Git;

namespace {

QString gitPath()
{
    return LightCpp::App::ToolchainPaths::gitPath();
}

constexpr qsizetype kMaxPreviewBytes = 2 * 1024 * 1024;

}  // namespace

GitHistoryDialog::GitHistoryDialog(const QString& workingDirectory, QWidget* parent)
    : QDialog(parent), workingDirectory_(workingDirectory)
{
    setWindowTitle(tr("Git History"));
    resize(960, 640);
    git_ = new LightCpp::App::GitClient(this);
    git_->setWorkingDirectory(workingDirectory_);
    git_->setToolPath(gitPath());
    connect(git_, &LightCpp::App::GitClient::commandFinished,
            this, [this](const QString& title, const QString& text, int exitCode) {
                if (!text.trimmed().isEmpty()) {
                    emit message(QStringLiteral("%1 (%2): %3")
                                     .arg(title)
                                     .arg(exitCode)
                                     .arg(text.trimmed().left(500)));
                }
                emit repositoryChanged();
                refresh();
            });
    buildUi();
    refresh();
}

void GitHistoryDialog::setWorkingDirectory(const QString& directory)
{
    workingDirectory_ = directory;
    git_->setWorkingDirectory(directory);
    refresh();
}

void GitHistoryDialog::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    auto* topRow = new QHBoxLayout();
    statusLabel_ = new QLabel(this);
    auto* refreshButton = new QPushButton(tr("Refresh"), this);
    topRow->addWidget(statusLabel_, 1);
    topRow->addWidget(refreshButton);
    layout->addLayout(topRow);
    connect(refreshButton, &QPushButton::clicked, this, &GitHistoryDialog::refresh);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    commitTree_ = new QTreeWidget(splitter);
    commitTree_->setObjectName(QStringLiteral("gitHistoryTree"));
    commitTree_->setColumnCount(4);
    commitTree_->setHeaderLabels({tr("Commit"), tr("Date"), tr("Author"), tr("Subject")});
    commitTree_->setRootIsDecorated(false);
    commitTree_->setUniformRowHeights(true);
    commitTree_->header()->setStretchLastSection(true);
    commitTree_->header()->resizeSection(0, 90);
    commitTree_->header()->resizeSection(1, 100);
    commitTree_->header()->resizeSection(2, 150);
    splitter->addWidget(commitTree_);

    preview_ = new QPlainTextEdit(splitter);
    preview_->setObjectName(QStringLiteral("gitHistoryPreview"));
    preview_->setReadOnly(true);
    preview_->setLineWrapMode(QPlainTextEdit::NoWrap);
    splitter->addWidget(preview_);
    splitter->setSizes({260, 340});
    layout->addWidget(splitter, 1);
    connect(commitTree_, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem*, QTreeWidgetItem*) { loadSelected(); });

    auto* row = new QHBoxLayout();
    auto* cherryPickButton = new QPushButton(tr("Cherry-pick"), this);
    auto* revertButton = new QPushButton(tr("Revert"), this);
    auto* closeButton = new QPushButton(tr("Close"), this);
    row->addWidget(cherryPickButton);
    row->addWidget(revertButton);
    row->addStretch(1);
    row->addWidget(closeButton);
    layout->addLayout(row);
    connect(cherryPickButton, &QPushButton::clicked, this, &GitHistoryDialog::onCherryPick);
    connect(revertButton, &QPushButton::clicked, this, &GitHistoryDialog::onRevert);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
}

void GitHistoryDialog::readAsync(const QStringList& arguments,
                                std::function<void(const QString&)> done)
{
    const QString executable = gitPath();
    if (executable.isEmpty()) {
        done(QString());
        return;
    }
    auto* process = new QProcess(this);
    process->setWorkingDirectory(workingDirectory_);
    process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [process, done](int exitCode, QProcess::ExitStatus status) {
                const QString text =
                    (status == QProcess::NormalExit && exitCode == 0)
                        ? QString::fromUtf8(process->readAllStandardOutput())
                        : QString();
                process->deleteLater();
                done(text);
            });
    connect(process, &QProcess::errorOccurred, this,
            [this, process, done](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) {
                    return;
                }
                // FailedToStart is delivered from inside start(); defer the
                // cleanup and the callback so the caller never re-enters the
                // process object while it is still being started.
                process->deleteLater();
                QMetaObject::invokeMethod(
                    this, [done] { done(QString()); }, Qt::QueuedConnection);
            });
    process->start(executable, arguments);
}

void GitHistoryDialog::mutate(const QStringList& arguments, const QString& title)
{
    git_->run(arguments, title);
}

QString GitHistoryDialog::selectedSha() const
{
    QTreeWidgetItem* item = commitTree_->currentItem();
    return item != nullptr ? item->data(0, Qt::UserRole).toString() : QString();
}

void GitHistoryDialog::refresh()
{
    if (commitTree_ == nullptr) {
        return;
    }
    const QString sha = selectedSha();
    const quint64 generation = ++logGeneration_;
    statusLabel_->setText(tr("Loading..."));
    readAsync(Git::Commands::log(300), [this, generation, sha](const QString& text) {
        if (generation != logGeneration_ || commitTree_ == nullptr) {
            return;
        }
        const QList<Git::LogEntry> entries = Git::parseLog(text);
        QTreeWidgetItem* select = nullptr;
        {
            // Rebuilding the tree must not fire currentItemChanged for every
            // transient selection; the one loadSelected() below is enough.
            const QSignalBlocker blocker(commitTree_);
            commitTree_->clear();
            for (const Git::LogEntry& entry : entries) {
                auto* item = new QTreeWidgetItem(commitTree_);
                item->setText(0, entry.shortSha);
                item->setText(1, entry.date);
                item->setText(2, entry.author);
                item->setText(3, entry.subject);
                item->setToolTip(3, entry.subject);
                item->setData(0, Qt::UserRole, entry.sha);
                if (entry.sha == sha) {
                    select = item;
                }
            }
            statusLabel_->setText(
                tr("%n commit(s)", nullptr, static_cast<int>(entries.size())));
            if (select != nullptr) {
                commitTree_->setCurrentItem(select);
            } else if (commitTree_->topLevelItemCount() > 0) {
                commitTree_->setCurrentItem(commitTree_->topLevelItem(0));
            }
        }
        if (commitTree_->topLevelItemCount() > 0) {
            loadSelected();
        } else {
            preview_->clear();
        }
    });
}

void GitHistoryDialog::loadSelected()
{
    if (preview_ == nullptr) {
        return;
    }
    const QString sha = selectedSha();
    if (sha.isEmpty() || workingDirectory_.isEmpty()) {
        preview_->clear();
        return;
    }
    const quint64 generation = ++previewGeneration_;
    readAsync({QStringLiteral("show"), QStringLiteral("--no-color"),
               QStringLiteral("--stat"), QStringLiteral("--patch"),
               QStringLiteral("--format=medium"), sha},
              [this, generation, sha](QString text) {
                  if (generation != previewGeneration_ || preview_ == nullptr
                      || selectedSha() != sha) {
                      return;
                  }
                  if (text.size() > kMaxPreviewBytes) {
                      text = text.left(kMaxPreviewBytes)
                             + tr("\n\n[truncated — the diff is larger than %1 bytes]")
                                   .arg(kMaxPreviewBytes);
                  }
                  preview_->setPlainText(text);
              });
}

void GitHistoryDialog::onCherryPick()
{
    const QString sha = selectedSha();
    if (sha.isEmpty()) {
        return;
    }
    const QString title = tr("git cherry-pick %1").arg(sha.left(12));
    if (QMessageBox::question(
            this, tr("Cherry-pick commit"),
            tr("Apply commit %1 on top of the current branch?\n"
               "This changes the working tree and the current branch.")
                .arg(sha.left(12)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }
    mutate(Git::Commands::cherryPick(sha), title);
}

void GitHistoryDialog::onRevert()
{
    const QString sha = selectedSha();
    if (sha.isEmpty()) {
        return;
    }
    const QString title = tr("git revert %1").arg(sha.left(12));
    if (QMessageBox::question(
            this, tr("Revert commit"),
            tr("Create a commit that undoes commit %1?\n"
               "This changes the working tree and adds a commit to the branch.")
                .arg(sha.left(12)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }
    mutate(Git::Commands::revert(sha), title);
}
