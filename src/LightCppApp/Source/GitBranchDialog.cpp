// GitBranchDialog — implementation. See the header for the sync/async split.

#include "LightCpp/App/GitBranchDialog.hpp"

#include "LightCpp/App/GitClient.hpp"
#include "LightCpp/App/ToolchainPaths.hpp"
#include "LightCpp/Workbench/GitExtra.hpp"

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace Git = LightCpp::Workbench::Git;

namespace {

QString gitPath()
{
    return LightCpp::App::ToolchainPaths::gitPath();
}

QTreeWidget* makeTree(const QStringList& headers, QWidget* parent)
{
    auto* tree = new QTreeWidget(parent);
    tree->setColumnCount(static_cast<int>(headers.size()));
    tree->setHeaderLabels(headers);
    tree->setRootIsDecorated(false);
    tree->header()->setStretchLastSection(true);
    return tree;
}

QTreeWidgetItem* addRow(QTreeWidget* tree, const QStringList& columns)
{
    auto* item = new QTreeWidgetItem(tree);
    for (int i = 0; i < columns.size() && i < tree->columnCount(); ++i) {
        item->setText(i, columns.at(i));
    }
    return item;
}

}  // namespace

GitBranchDialog::GitBranchDialog(const QString& workingDirectory, QWidget* parent)
    : QDialog(parent), workingDirectory_(workingDirectory)
{
    setWindowTitle(tr("Git Branches"));
    resize(880, 620);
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
                refreshAll();
            });
    buildUi();
    refreshAll();
}

void GitBranchDialog::setWorkingDirectory(const QString& directory)
{
    workingDirectory_ = directory;
    git_->setWorkingDirectory(directory);
    refreshAll();
}

void GitBranchDialog::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    stateLabel_ = new QLabel(this);
    conflictLabel_ = new QLabel(this);
    conflictLabel_->setWordWrap(true);
    layout->addWidget(stateLabel_);
    layout->addWidget(conflictLabel_);

    auto* stateRow = new QHBoxLayout();
    auto* abortButton = new QPushButton(tr("Abort"), this);
    auto* continueButton = new QPushButton(tr("Continue"), this);
    auto* refreshButton = new QPushButton(tr("Refresh"), this);
    stateRow->addWidget(abortButton);
    stateRow->addWidget(continueButton);
    stateRow->addStretch(1);
    stateRow->addWidget(refreshButton);
    layout->addLayout(stateRow);
    connect(abortButton, &QPushButton::clicked, this, &GitBranchDialog::onAbort);
    connect(continueButton, &QPushButton::clicked, this, &GitBranchDialog::onContinue);
    connect(refreshButton, &QPushButton::clicked, this, &GitBranchDialog::refreshAll);

    tabs_ = new QTabWidget(this);
    tabs_->addTab(buildBranchesTab(), tr("Branches"));
    tabs_->addTab(buildTagsTab(), tr("Tags"));
    tabs_->addTab(buildRemotesTab(), tr("Remotes"));
    tabs_->addTab(buildStashTab(), tr("Stash"));
    tabs_->addTab(buildSubmodulesTab(), tr("Submodules"));
    tabs_->addTab(buildWorktreesTab(), tr("Worktrees"));
    tabs_->addTab(buildConflictsTab(), tr("Conflicts"));
    tabs_->addTab(buildConfigTab(), tr("Signing && Auth"));
    layout->addWidget(tabs_, 1);

    auto* closeRow = new QHBoxLayout();
    auto* closeButton = new QPushButton(tr("Close"), this);
    closeRow->addStretch(1);
    closeRow->addWidget(closeButton);
    layout->addLayout(closeRow);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
}

QWidget* GitBranchDialog::buildBranchesTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    branchTree_ = makeTree({tr("Branch"), tr("Upstream"), tr("Ahead"), tr("Behind"), tr("Subject")}, page);
    branchTree_->setObjectName(QStringLiteral("gitBranchTree"));
    layout->addWidget(branchTree_, 1);

    auto* row = new QHBoxLayout();
    auto* checkoutButton = new QPushButton(tr("Checkout"), page);
    newBranchName_ = new QLineEdit(page);
    newBranchName_->setPlaceholderText(tr("New branch name"));
    auto* createButton = new QPushButton(tr("Create"), page);
    forceDelete_ = new QCheckBox(tr("Force delete"), page);
    auto* deleteButton = new QPushButton(tr("Delete"), page);
    auto* renameButton = new QPushButton(tr("Rename"), page);
    auto* mergeButton = new QPushButton(tr("Merge into current"), page);
    auto* rebaseButton = new QPushButton(tr("Rebase current onto"), page);
    row->addWidget(checkoutButton);
    row->addWidget(newBranchName_, 1);
    row->addWidget(createButton);
    row->addWidget(forceDelete_);
    row->addWidget(deleteButton);
    row->addWidget(renameButton);
    row->addWidget(mergeButton);
    row->addWidget(rebaseButton);
    layout->addLayout(row);

    connect(checkoutButton, &QPushButton::clicked, this, &GitBranchDialog::onCheckout);
    connect(createButton, &QPushButton::clicked, this, &GitBranchDialog::onCreateBranch);
    connect(deleteButton, &QPushButton::clicked, this, &GitBranchDialog::onDeleteBranch);
    connect(renameButton, &QPushButton::clicked, this, &GitBranchDialog::onRenameBranch);
    connect(mergeButton, &QPushButton::clicked, this, &GitBranchDialog::onMerge);
    connect(rebaseButton, &QPushButton::clicked, this, &GitBranchDialog::onRebase);
    connect(branchTree_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem*, int) {
        onCheckout();
    });
    return page;
}

QWidget* GitBranchDialog::buildTagsTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    tagTree_ = makeTree({tr("Tag"), tr("Commit"), tr("Subject")}, page);
    tagTree_->setObjectName(QStringLiteral("gitTagTree"));
    layout->addWidget(tagTree_, 1);

    auto* row = new QHBoxLayout();
    newTagName_ = new QLineEdit(page);
    newTagName_->setPlaceholderText(tr("New tag name"));
    auto* createButton = new QPushButton(tr("Create"), page);
    auto* deleteButton = new QPushButton(tr("Delete"), page);
    row->addWidget(newTagName_, 1);
    row->addWidget(createButton);
    row->addWidget(deleteButton);
    layout->addLayout(row);

    connect(createButton, &QPushButton::clicked, this, &GitBranchDialog::onTagCreate);
    connect(deleteButton, &QPushButton::clicked, this, &GitBranchDialog::onTagDelete);
    return page;
}

QWidget* GitBranchDialog::buildRemotesTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    remoteTree_ = makeTree({tr("Remote"), tr("Fetch"), tr("Push")}, page);
    remoteTree_->setObjectName(QStringLiteral("gitRemoteTree"));
    layout->addWidget(remoteTree_, 1);

    auto* row = new QHBoxLayout();
    remoteName_ = new QLineEdit(page);
    remoteName_->setPlaceholderText(tr("name"));
    remoteUrl_ = new QLineEdit(page);
    remoteUrl_->setPlaceholderText(tr("url"));
    auto* addButton = new QPushButton(tr("Add"), page);
    auto* setUrlButton = new QPushButton(tr("Set URL"), page);
    auto* removeButton = new QPushButton(tr("Remove"), page);
    auto* fetchButton = new QPushButton(tr("Fetch"), page);
    auto* pullButton = new QPushButton(tr("Pull"), page);
    auto* pushButton = new QPushButton(tr("Push"), page);
    row->addWidget(remoteName_, 1);
    row->addWidget(remoteUrl_, 2);
    row->addWidget(addButton);
    row->addWidget(setUrlButton);
    row->addWidget(removeButton);
    row->addWidget(fetchButton);
    row->addWidget(pullButton);
    row->addWidget(pushButton);
    layout->addLayout(row);

    connect(addButton, &QPushButton::clicked, this, &GitBranchDialog::onRemoteAdd);
    connect(setUrlButton, &QPushButton::clicked, this, &GitBranchDialog::onRemoteSetUrl);
    connect(removeButton, &QPushButton::clicked, this, &GitBranchDialog::onRemoteRemove);
    connect(fetchButton, &QPushButton::clicked, this, [this] {
        mutate(Git::Commands::fetch(QString(), true), QStringLiteral("git fetch"));
    });
    connect(pullButton, &QPushButton::clicked, this, [this] {
        mutate(Git::Commands::pull(QString(), QString(), false), QStringLiteral("git pull"));
    });
    connect(pushButton, &QPushButton::clicked, this, [this] {
        mutate(Git::Commands::push(QString(), QString(), false, false),
               QStringLiteral("git push"));
    });
    return page;
}

QWidget* GitBranchDialog::buildStashTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    stashTree_ = makeTree({tr("#"), tr("Message"), tr("Branch")}, page);
    stashTree_->setObjectName(QStringLiteral("gitStashTree"));
    layout->addWidget(stashTree_, 1);

    auto* row = new QHBoxLayout();
    auto* pushButton = new QPushButton(tr("Stash current changes"), page);
    auto* popButton = new QPushButton(tr("Pop"), page);
    auto* dropButton = new QPushButton(tr("Drop"), page);
    row->addWidget(pushButton);
    row->addWidget(popButton);
    row->addWidget(dropButton);
    row->addStretch(1);
    layout->addLayout(row);

    connect(pushButton, &QPushButton::clicked, this, &GitBranchDialog::onStashPush);
    connect(popButton, &QPushButton::clicked, this, &GitBranchDialog::onStashPop);
    connect(dropButton, &QPushButton::clicked, this, &GitBranchDialog::onStashDrop);
    return page;
}

QWidget* GitBranchDialog::buildSubmodulesTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    submoduleTree_ = makeTree({tr("Path"), tr("Commit"), tr("Status"), tr("Describe")}, page);
    submoduleTree_->setObjectName(QStringLiteral("gitSubmoduleTree"));
    layout->addWidget(submoduleTree_, 1);

    auto* row = new QHBoxLayout();
    submoduleUrl_ = new QLineEdit(page);
    submoduleUrl_->setPlaceholderText(tr("repository URL"));
    submodulePath_ = new QLineEdit(page);
    submodulePath_->setPlaceholderText(tr("path (optional)"));
    auto* addButton = new QPushButton(tr("Add"), page);
    auto* initButton = new QPushButton(tr("Init + Update"), page);
    auto* updateButton = new QPushButton(tr("Update recursive"), page);
    row->addWidget(submoduleUrl_, 2);
    row->addWidget(submodulePath_, 1);
    row->addWidget(addButton);
    row->addWidget(initButton);
    row->addWidget(updateButton);
    layout->addLayout(row);

    connect(addButton, &QPushButton::clicked, this, &GitBranchDialog::onSubmoduleAdd);
    connect(initButton, &QPushButton::clicked, this, [this] { onSubmoduleUpdate(true); });
    connect(updateButton, &QPushButton::clicked, this, [this] { onSubmoduleUpdate(false); });
    return page;
}

QWidget* GitBranchDialog::buildWorktreesTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    worktreeTree_ = makeTree({tr("Path"), tr("Branch"), tr("HEAD"), tr("State")}, page);
    worktreeTree_->setObjectName(QStringLiteral("gitWorktreeTree"));
    layout->addWidget(worktreeTree_, 1);

    auto* row = new QHBoxLayout();
    worktreePath_ = new QLineEdit(page);
    worktreePath_->setPlaceholderText(tr("new worktree path"));
    worktreeBranch_ = new QLineEdit(page);
    worktreeBranch_->setPlaceholderText(tr("branch (optional)"));
    auto* addButton = new QPushButton(tr("Add"), page);
    forceWorktreeRemove_ = new QCheckBox(tr("Force remove"), page);
    auto* removeButton = new QPushButton(tr("Remove"), page);
    row->addWidget(worktreePath_, 2);
    row->addWidget(worktreeBranch_, 1);
    row->addWidget(addButton);
    row->addWidget(forceWorktreeRemove_);
    row->addWidget(removeButton);
    layout->addLayout(row);

    connect(addButton, &QPushButton::clicked, this, &GitBranchDialog::onWorktreeAdd);
    connect(removeButton, &QPushButton::clicked, this, &GitBranchDialog::onWorktreeRemove);
    return page;
}

QWidget* GitBranchDialog::buildConflictsTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    conflictTree_ = makeTree({tr("Status"), tr("Path")}, page);
    conflictTree_->setObjectName(QStringLiteral("gitConflictTree"));
    layout->addWidget(conflictTree_, 1);

    auto* row = new QHBoxLayout();
    auto* oursButton = new QPushButton(tr("Accept Ours"), page);
    auto* theirsButton = new QPushButton(tr("Accept Theirs"), page);
    auto* openButton = new QPushButton(tr("Open File"), page);
    row->addWidget(oursButton);
    row->addWidget(theirsButton);
    row->addStretch(1);
    row->addWidget(openButton);
    layout->addLayout(row);

    connect(oursButton, &QPushButton::clicked, this, [this] { onConflictAccept(true); });
    connect(theirsButton, &QPushButton::clicked, this, [this] { onConflictAccept(false); });
    connect(openButton, &QPushButton::clicked, this, &GitBranchDialog::onConflictOpen);
    connect(conflictTree_, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem*, int) { onConflictOpen(); });
    return page;
}

QWidget* GitBranchDialog::buildConfigTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    auto* note = new QLabel(
        tr("What git will use for signed commits and for authenticating a "
           "fetch or push. These values come from git's own configuration; "
           "edit them with `git config` (the IDE does not rewrite them)."),
        page);
    note->setWordWrap(true);
    layout->addWidget(note);

    configView_ = new QPlainTextEdit(page);
    configView_->setObjectName(QStringLiteral("gitSigningAuthView"));
    configView_->setReadOnly(true);
    layout->addWidget(configView_, 1);
    return page;
}

QString GitBranchDialog::read(const QStringList& arguments) const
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

void GitBranchDialog::mutate(const QStringList& arguments, const QString& title)
{
    git_->run(arguments, title);
}

void GitBranchDialog::refreshAll()
{
    refreshBranches();
    refreshTags();
    refreshRemotes();
    refreshStashes();
    refreshSubmodules();
    refreshWorktrees();
    refreshConflicts();
    refreshConfig();
    refreshState();
}

void GitBranchDialog::refreshBranches()
{
    branchTree_->clear();
    for (const Git::Branch& branch : Git::parseBranches(
             read({QStringLiteral("branch"), QStringLiteral("-vv"),
                   QStringLiteral("--no-color")}))) {
        auto* item = addRow(branchTree_,
                            {branch.isCurrent ? QStringLiteral("* %1").arg(branch.name)
                                              : branch.name,
                             branch.upstream,
                             branch.ahead > 0 ? QString::number(branch.ahead) : QString(),
                             branch.behind > 0 ? QString::number(branch.behind) : QString(),
                             branch.subject});
        item->setData(0, Qt::UserRole, branch.name);
    }
}

void GitBranchDialog::refreshTags()
{
    tagTree_->clear();
    for (const Git::Tag& tag : Git::parseTags(read(Git::Commands::listTags()))) {
        auto* item = addRow(tagTree_, {tag.name, tag.sha, tag.subject});
        item->setData(0, Qt::UserRole, tag.name);
    }
}

void GitBranchDialog::refreshRemotes()
{
    remoteTree_->clear();
    for (const Git::Remote& remote : Git::parseRemotes(read(Git::Commands::listRemotes()))) {
        auto* item = addRow(remoteTree_, {remote.name, remote.fetchUrl,
                                          remote.pushUrl.isEmpty() ? remote.fetchUrl
                                                                   : remote.pushUrl});
        item->setData(0, Qt::UserRole, remote.name);
    }
}

void GitBranchDialog::refreshStashes()
{
    stashTree_->clear();
    for (const Git::StashEntry& entry : Git::parseStashes(read(Git::Commands::stashList()))) {
        auto* item = addRow(stashTree_, {QString::number(entry.index), entry.message, entry.branch});
        item->setData(0, Qt::UserRole, entry.index);
    }
}

void GitBranchDialog::refreshSubmodules()
{
    if (submoduleTree_ == nullptr) {
        return;
    }
    submoduleTree_->clear();
    for (const Git::SubmoduleEntry& entry : Git::parseSubmoduleStatus(
             read(Git::Commands::listSubmodules()))) {
        QString status;
        switch (entry.status.unicode()) {
        case '-':
            status = tr("not initialised");
            break;
        case '+':
            status = tr("commit differs");
            break;
        case 'U':
            status = tr("conflict");
            break;
        default:
            status = tr("in sync");
            break;
        }
        auto* item = addRow(submoduleTree_, {entry.path, entry.sha.left(12),
                                             status, entry.describe});
        item->setData(0, Qt::UserRole, entry.path);
    }
}

void GitBranchDialog::refreshWorktrees()
{
    if (worktreeTree_ == nullptr) {
        return;
    }
    worktreeTree_->clear();
    const QList<Git::WorktreeEntry> entries =
        Git::parseWorktreeList(read(Git::Commands::listWorktrees()));
    for (int index = 0; index < entries.size(); ++index) {
        const Git::WorktreeEntry& entry = entries.at(index);
        QStringList state;
        if (entry.isMain(index)) {
            state << tr("main");
        }
        if (entry.bare) {
            state << tr("bare");
        }
        if (entry.detached) {
            state << tr("detached");
        }
        if (entry.locked) {
            state << tr("locked");
        }
        if (entry.prunable) {
            state << tr("prunable");
        }
        auto* item = addRow(worktreeTree_,
                            {entry.path,
                             entry.branch.isEmpty() ? tr("(detached)") : entry.branch,
                             entry.head.left(12),
                             state.join(QStringLiteral(", "))});
        item->setData(0, Qt::UserRole, entry.path);
    }
}

void GitBranchDialog::refreshConflicts()
{
    if (conflictTree_ == nullptr) {
        return;
    }
    conflictTree_->clear();
    for (const Git::ConflictFile& file : Git::conflictsFromStatus(
             read({QStringLiteral("status"), QStringLiteral("--porcelain=v1")}))) {
        const QString status = QStringLiteral("%1%2").arg(file.oursStatus).arg(file.theirsStatus);
        auto* item = addRow(conflictTree_, {status, file.path});
        item->setData(0, Qt::UserRole, file.path);
    }
}

void GitBranchDialog::refreshConfig()
{
    if (configView_ == nullptr) {
        return;
    }
    const Git::SigningConfig signing =
        Git::parseSigningConfig(read(Git::signingConfigQueries()));
    QStringList lines;
    lines << tr("user.name:   %1").arg(read({QStringLiteral("config"), QStringLiteral("--get"), QStringLiteral("user.name")}).trimmed());
    lines << tr("user.email:  %1").arg(read({QStringLiteral("config"), QStringLiteral("--get"), QStringLiteral("user.email")}).trimmed());
    lines << QString();
    lines << tr("Signed commits: %1")
                 .arg(signing.enabled ? tr("on by default") : tr("off by default"));
    lines << tr("Signing key:    %1")
                 .arg(signing.keyId.isEmpty() ? tr("(default key)") : signing.keyId);
    lines << tr("Signing format: %1")
                 .arg(signing.format.isEmpty() ? QStringLiteral("openpgp") : signing.format);
    lines << tr("Signing program:%1")
                 .arg(signing.program.isEmpty() ? QStringLiteral(" gpg") : QStringLiteral(" ") + signing.program);
    lines << QString();
    lines << tr("Authentication / transport configuration:");
    const QString auth = read(Git::authenticationQueries()).trimmed();
    lines << (auth.isEmpty() ? tr("(no credential helper, ssh command or URL rule configured)")
                             : auth);
    configView_->setPlainText(lines.join(QLatin1Char('\n')));
}

void GitBranchDialog::refreshState()
{
    // The .git directory may be a file (a worktree or a submodule); the
    // state files live in the directory it points at.
    QString gitDir = QDir(workingDirectory_).filePath(QStringLiteral(".git"));
    if (QFileInfo(gitDir).isFile()) {
        QFile pointer(gitDir);
        if (pointer.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString text = QString::fromUtf8(pointer.readAll()).trimmed();
            if (text.startsWith(QLatin1String("gitdir:"))) {
                gitDir = text.mid(7).trimmed();
            }
        }
    }
    QStringList entries = QDir(gitDir).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                                                 QDir::Name);
    state_ = Git::detectOperationState(entries);
    if (state_ == Git::OperationState::Clean) {
        stateLabel_->setText(tr("No operation in progress."));
    } else {
        stateLabel_->setText(tr("%1 in progress.").arg(Git::operationName(state_)));
    }

    const QList<Git::ConflictFile> conflicts = Git::conflictsFromStatus(
        read({QStringLiteral("status"), QStringLiteral("--porcelain=v1")}));
    if (conflicts.isEmpty()) {
        conflictLabel_->setText(tr("No conflicts."));
        conflictLabel_->setStyleSheet(QString());
    } else {
        QStringList names;
        for (const Git::ConflictFile& file : conflicts) {
            names << file.path;
        }
        conflictLabel_->setText(tr("%1 conflicted file(s): %2")
                                    .arg(conflicts.size())
                                    .arg(names.join(QStringLiteral(", "))));
        conflictLabel_->setStyleSheet(QStringLiteral("color: #c02b2b;"));
    }
}

void GitBranchDialog::onCheckout()
{
    QTreeWidgetItem* item = branchTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    mutate(Git::Commands::checkout(item->data(0, Qt::UserRole).toString()),
           QStringLiteral("git switch"));
}

void GitBranchDialog::onCreateBranch()
{
    const QString name = newBranchName_->text().trimmed();
    if (name.isEmpty()) {
        return;
    }
    QTreeWidgetItem* item = branchTree_->currentItem();
    const QString from = item != nullptr ? item->data(0, Qt::UserRole).toString() : QString();
    mutate(Git::Commands::createAndCheckout(name, from), QStringLiteral("git switch -c"));
    newBranchName_->clear();
}

void GitBranchDialog::onDeleteBranch()
{
    QTreeWidgetItem* item = branchTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString name = item->data(0, Qt::UserRole).toString();
    if (QMessageBox::question(this, tr("Delete branch"),
                              tr("Delete branch \"%1\"?").arg(name))
        != QMessageBox::Yes) {
        return;
    }
    mutate(Git::Commands::deleteBranch(name, forceDelete_->isChecked()),
           QStringLiteral("git branch -d"));
}

void GitBranchDialog::onMerge()
{
    QTreeWidgetItem* item = branchTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    mutate(Git::Commands::merge(item->data(0, Qt::UserRole).toString(), false, false),
           QStringLiteral("git merge"));
}

void GitBranchDialog::onRebase()
{
    QTreeWidgetItem* item = branchTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    mutate(Git::Commands::rebase(item->data(0, Qt::UserRole).toString(), false),
           QStringLiteral("git rebase"));
}

void GitBranchDialog::onTagCreate()
{
    const QString name = newTagName_->text().trimmed();
    if (name.isEmpty()) {
        return;
    }
    bool ok = false;
    const QString message = QInputDialog::getText(
        this, tr("Create tag"), tr("Annotation (empty = lightweight tag):"),
        QLineEdit::Normal, QString(), &ok);
    if (!ok) {
        return;
    }
    mutate(Git::Commands::createTag(name, message, QString()), QStringLiteral("git tag"));
    newTagName_->clear();
}

void GitBranchDialog::onTagDelete()
{
    QTreeWidgetItem* item = tagTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    mutate(Git::Commands::deleteTag(item->data(0, Qt::UserRole).toString(), false),
           QStringLiteral("git tag -d"));
}

void GitBranchDialog::onStashPush()
{
    bool ok = false;
    const QString message = QInputDialog::getText(
        this, tr("Stash"), tr("Message:"), QLineEdit::Normal, QString(), &ok);
    if (!ok) {
        return;
    }
    mutate(Git::Commands::stashPush(message, true), QStringLiteral("git stash push"));
}

void GitBranchDialog::onStashPop()
{
    QTreeWidgetItem* item = stashTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    mutate(Git::Commands::stashPop(item->data(0, Qt::UserRole).toInt()),
           QStringLiteral("git stash pop"));
}

void GitBranchDialog::onStashDrop()
{
    QTreeWidgetItem* item = stashTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    mutate(Git::Commands::stashDrop(item->data(0, Qt::UserRole).toInt()),
           QStringLiteral("git stash drop"));
}

void GitBranchDialog::onRemoteAdd()
{
    const QString name = remoteName_->text().trimmed();
    const QString url = remoteUrl_->text().trimmed();
    if (name.isEmpty() || url.isEmpty()) {
        return;
    }
    mutate(Git::Commands::addRemote(name, url), QStringLiteral("git remote add"));
    remoteName_->clear();
    remoteUrl_->clear();
}

void GitBranchDialog::onRemoteRemove()
{
    QTreeWidgetItem* item = remoteTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString name = item->data(0, Qt::UserRole).toString();
    if (QMessageBox::question(this, tr("Remove remote"),
                              tr("Remove the remote \"%1\"?").arg(name))
        != QMessageBox::Yes) {
        return;
    }
    mutate(Git::Commands::removeRemote(name), QStringLiteral("git remote remove"));
}

void GitBranchDialog::onRemoteSetUrl()
{
    QTreeWidgetItem* item = remoteTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString name = item->data(0, Qt::UserRole).toString();
    bool ok = false;
    const QString url = QInputDialog::getText(
        this, tr("Set remote URL"), tr("URL for \"%1\":").arg(name),
        QLineEdit::Normal, remoteUrl_->text().trimmed(), &ok);
    if (!ok || url.trimmed().isEmpty()) {
        return;
    }
    mutate(Git::setRemoteUrl(name, url.trimmed(), false),
           QStringLiteral("git remote set-url"));
}

void GitBranchDialog::onRenameBranch()
{
    QTreeWidgetItem* item = branchTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString from = item->data(0, Qt::UserRole).toString();
    bool ok = false;
    const QString to = QInputDialog::getText(
        this, tr("Rename branch"), tr("New name for \"%1\":").arg(from),
        QLineEdit::Normal, from, &ok);
    if (!ok || to.trimmed().isEmpty() || to.trimmed() == from) {
        return;
    }
    mutate(Git::Commands::renameBranch(from, to.trimmed()),
           QStringLiteral("git branch -m"));
}

void GitBranchDialog::onSubmoduleAdd()
{
    const QString url = submoduleUrl_->text().trimmed();
    if (url.isEmpty()) {
        return;
    }
    mutate(Git::addSubmodule(url, submodulePath_->text().trimmed(), false),
           QStringLiteral("git submodule add"));
    submoduleUrl_->clear();
    submodulePath_->clear();
}

void GitBranchDialog::onSubmoduleUpdate(bool init)
{
    mutate(Git::Commands::updateSubmodules(init, true),
           init ? QStringLiteral("git submodule update --init --recursive")
                : QStringLiteral("git submodule update --recursive"));
}

void GitBranchDialog::onWorktreeAdd()
{
    const QString path = worktreePath_->text().trimmed();
    if (path.isEmpty()) {
        return;
    }
    mutate(Git::Commands::addWorktree(path, worktreeBranch_->text().trimmed()),
           QStringLiteral("git worktree add"));
    worktreePath_->clear();
    worktreeBranch_->clear();
}

void GitBranchDialog::onWorktreeRemove()
{
    QTreeWidgetItem* item = worktreeTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    if (QMessageBox::question(
            this, tr("Remove worktree"),
            tr("Remove the worktree at\n%1?").arg(QDir::toNativeSeparators(path)))
        != QMessageBox::Yes) {
        return;
    }
    mutate(Git::removeWorktree(path, forceWorktreeRemove_->isChecked()),
           QStringLiteral("git worktree remove"));
}

void GitBranchDialog::onConflictAccept(bool ours)
{
    QTreeWidgetItem* item = conflictTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    mutate({QStringLiteral("checkout"),
            ours ? QStringLiteral("--ours") : QStringLiteral("--theirs"),
            QStringLiteral("--"), path},
           ours ? QStringLiteral("git checkout --ours")
                : QStringLiteral("git checkout --theirs"));
    // Resolving the conflict is not done until the result is staged; queue
    // the add behind the checkout so one index writer runs at a time.
    mutate({QStringLiteral("add"), QStringLiteral("--"), path},
           QStringLiteral("git add (resolved)"));
}

void GitBranchDialog::onConflictOpen()
{
    QTreeWidgetItem* item = conflictTree_->currentItem();
    if (item == nullptr) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    if (path.isEmpty()) {
        return;
    }
    emit openFileRequested(QDir(workingDirectory_).filePath(path));
}

void GitBranchDialog::onAbort()
{
    if (state_ == Git::OperationState::Clean) {
        return;
    }
    mutate(Git::Commands::abortOperation(state_),
           QStringLiteral("git %1 --abort").arg(Git::operationName(state_)));
}

void GitBranchDialog::onContinue()
{
    if (state_ == Git::OperationState::Clean) {
        return;
    }
    mutate(Git::Commands::continueOperation(state_),
           QStringLiteral("git %1 --continue").arg(Git::operationName(state_)));
}
