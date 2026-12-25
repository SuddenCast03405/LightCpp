// GitHistoryDialog — implementation. See the header for the sync/async split.

#include "LightCpp/App/GitHistoryDialog.hpp"

#include "LightCpp/App/GitClient.hpp"
#include "LightCpp/App/ToolchainPaths.hpp"
#include "LightCpp/Workbench/GitModel.hpp"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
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

QString GitHistoryDialog::read(const QStringList& arguments) const
{
    const QString executable = gitPath();
    if (executable.isEmpty()) {
        return {};
    }
    QProcess process;
    process.setWorkingDirectory(workingDirectory_);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(executable, arguments);
    if (!process.waitForFinished(5000)) {
        process.kill();
        process.waitForFinished(1000);
        return {};
    }
    return QString::fromUtf8(process.readAllStandardOutput());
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
    commitTree_->clear();
    const QList<Git::LogEntry> entries = Git::parseLog(read(Git::Commands::log(300)));
    QTreeWidgetItem* select = nullptr;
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
    statusLabel_->setText(tr("%n commit(s)", nullptr, static_cast<int>(entries.size())));
    if (select != nullptr) {
        commitTree_->setCurrentItem(select);
    } else if (commitTree_->topLevelItemCount() > 0) {
        commitTree_->setCurrentItem(commitTree_->topLevelItem(0));
    } else {
        preview_->clear();
    }
    loadSelected();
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
    QString text = read({QStringLiteral("show"), QStringLiteral("--no-color"),
                         QStringLiteral("--stat"), QStringLiteral("--patch"),
                         QStringLiteral("--format=medium"), sha});
    if (text.size() > kMaxPreviewBytes) {
        text = text.left(kMaxPreviewBytes)
               + tr("\n\n[truncated — the diff is larger than %1 bytes]")
                     .arg(kMaxPreviewBytes);
    }
    preview_->setPlainText(text);
}

void GitHistoryDialog::onCherryPick()
{
    const QString sha = selectedSha();
    if (sha.isEmpty()) {
        return;
    }
    mutate(Git::Commands::cherryPick(sha), tr("git cherry-pick %1").arg(sha.left(12)));
}

void GitHistoryDialog::onRevert()
{
    const QString sha = selectedSha();
    if (sha.isEmpty()) {
        return;
    }
    mutate(Git::Commands::revert(sha), tr("git revert %1").arg(sha.left(12)));
}
