// The Git dialogs were dead code (GitBranchDialog) or absent (history), so
// these tests drive the real widgets against a real repository. Only reads
// run here: every mutation path is queued through GitClient and belongs to
// the command builders' own tests.

#include <gtest/gtest.h>

#include <QApplication>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QPlainTextEdit>
#include <QProcess>
#include <QTemporaryDir>
#include <QThread>
#include <QTreeWidget>
#include <QCheckBox>
#include <QListWidget>
#include <QPushButton>

#include <functional>

#include "LightCpp/App/GitBranchDialog.hpp"
#include "LightCpp/App/GitClient.hpp"
#include "LightCpp/App/GitCommitDialog.hpp"
#include "LightCpp/App/GitHistoryDialog.hpp"

namespace {

bool runGit(const QString& directory, const QStringList& arguments,
            QString* output = nullptr)
{
    QProcess process;
    process.setWorkingDirectory(directory);
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(QStringLiteral("git"), arguments);
    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }
    if (output != nullptr) {
        *output = QString::fromUtf8(process.readAllStandardOutput());
    }
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

bool writeFile(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(contents) == contents.size();
}

/// A repository with one commit on `main`, a tag, a remote, and one stash.
bool prepareRepository(const QString& directory)
{
    if (!runGit(directory, {QStringLiteral("init"), QStringLiteral("-b"),
                            QStringLiteral("main")})
        || !runGit(directory, {QStringLiteral("config"), QStringLiteral("user.name"),
                               QStringLiteral("Test")})
        || !runGit(directory, {QStringLiteral("config"), QStringLiteral("user.email"),
                               QStringLiteral("test@example.com")})
        || !runGit(directory, {QStringLiteral("config"),
                               QStringLiteral("commit.gpgsign"),
                               QStringLiteral("false")})
        || !writeFile(directory + QStringLiteral("/a.txt"), QByteArrayLiteral("one\n"))
        || !runGit(directory, {QStringLiteral("add"), QStringLiteral("-A")})
        || !runGit(directory, {QStringLiteral("commit"), QStringLiteral("-m"),
                               QStringLiteral("initial commit")})
        || !runGit(directory, {QStringLiteral("tag"), QStringLiteral("v1")})
        || !runGit(directory, {QStringLiteral("remote"), QStringLiteral("add"),
                               QStringLiteral("origin"),
                               QStringLiteral("https://example.com/repo.git")})) {
        return false;
    }
    if (!writeFile(directory + QStringLiteral("/a.txt"), QByteArrayLiteral("two\n"))) {
        return false;
    }
    return runGit(directory, {QStringLiteral("stash"), QStringLiteral("push"),
                              QStringLiteral("-u"), QStringLiteral("-m"),
                              QStringLiteral("wip")});
}

QStringList treeTexts(QTreeWidget* tree, int column = 0)
{
    QStringList texts;
    if (tree == nullptr) {
        return texts;
    }
    for (int row = 0; row < tree->topLevelItemCount(); ++row) {
        texts << tree->topLevelItem(row)->text(column);
    }
    return texts;
}

}  // namespace

TEST(GitDialogsTest, BranchDialogShowsEveryRepositoryView)
{
    if (!LightCpp::App::GitClient::isAvailable()) {
        GTEST_SKIP() << "git is not installed";
    }
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    ASSERT_TRUE(prepareRepository(temporary.path()));

    GitBranchDialog dialog(temporary.path());
    auto* branches = dialog.findChild<QTreeWidget*>(QStringLiteral("gitBranchTree"));
    auto* tags = dialog.findChild<QTreeWidget*>(QStringLiteral("gitTagTree"));
    auto* remotes = dialog.findChild<QTreeWidget*>(QStringLiteral("gitRemoteTree"));
    auto* stashes = dialog.findChild<QTreeWidget*>(QStringLiteral("gitStashTree"));
    auto* submodules = dialog.findChild<QTreeWidget*>(QStringLiteral("gitSubmoduleTree"));
    auto* worktrees = dialog.findChild<QTreeWidget*>(QStringLiteral("gitWorktreeTree"));
    auto* conflicts = dialog.findChild<QTreeWidget*>(QStringLiteral("gitConflictTree"));
    ASSERT_NE(branches, nullptr);
    ASSERT_NE(tags, nullptr);
    ASSERT_NE(remotes, nullptr);
    ASSERT_NE(stashes, nullptr);
    ASSERT_NE(submodules, nullptr);
    ASSERT_NE(worktrees, nullptr);
    ASSERT_NE(conflicts, nullptr);

    const QStringList branchRows = treeTexts(branches);
    ASSERT_EQ(branchRows.size(), 1);
    EXPECT_TRUE(branchRows.first().contains(QStringLiteral("main")));
    EXPECT_EQ(treeTexts(tags), QStringList{QStringLiteral("v1")});
    EXPECT_EQ(treeTexts(remotes), QStringList{QStringLiteral("origin")});
    ASSERT_EQ(stashes->topLevelItemCount(), 1);
    EXPECT_EQ(stashes->topLevelItem(0)->text(2), QStringLiteral("main"));
    EXPECT_NE(stashes->topLevelItem(0)->text(1).indexOf(QStringLiteral("wip")), -1);
    EXPECT_EQ(worktrees->topLevelItemCount(), 1);
    EXPECT_EQ(submodules->topLevelItemCount(), 0);
    EXPECT_EQ(conflicts->topLevelItemCount(), 0);
}

TEST(GitDialogsTest, HistoryDialogShowsCommitsAndTheSelectedDiff)
{
    if (!LightCpp::App::GitClient::isAvailable()) {
        GTEST_SKIP() << "git is not installed";
    }
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    ASSERT_TRUE(prepareRepository(temporary.path()));

    GitHistoryDialog dialog(temporary.path());
    auto* commits = dialog.findChild<QTreeWidget*>(QStringLiteral("gitHistoryTree"));
    auto* preview = dialog.findChild<QPlainTextEdit*>(QStringLiteral("gitHistoryPreview"));
    ASSERT_NE(commits, nullptr);
    ASSERT_NE(preview, nullptr);

    // The dialog reads git asynchronously, so wait for the log and then the
    // selected diff instead of assuming both landed during construction.
    const auto waitFor = [](const std::function<bool()>& ready) {
        QElapsedTimer timer;
        timer.start();
        while (!ready() && timer.elapsed() < 5000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(10);
        }
        return ready();
    };
    ASSERT_TRUE(waitFor([&] { return commits->topLevelItemCount() == 1; }));
    EXPECT_NE(commits->topLevelItem(0)->text(3).indexOf(QStringLiteral("initial commit")),
              -1);
    ASSERT_TRUE(waitFor([&] {
        return preview->toPlainText().contains(QStringLiteral("diff --git"));
    }));
    EXPECT_NE(preview->toPlainText().indexOf(QStringLiteral("diff --git")), -1);
    EXPECT_NE(preview->toPlainText().indexOf(QStringLiteral("a.txt")), -1);
}

// --- GitCommitDialog -------------------------------------------------------
//
// The Git > Commit... dialog shows what is staged instead of committing
// blind, and collects amend / sign / sign-off. The command line is built by
// gitCommitCommandArguments() and checked here without running git.

TEST(GitCommitDialogTests, StagedFilesAreListedAndOkNeedsAMessage)
{
    LightCpp::Project::GitStatusSummary status;
    status.branch = QStringLiteral("main");
    LightCpp::Project::GitEntry stagedModify;
    stagedModify.indexStatus = u'M';
    stagedModify.workTreeStatus = u' ';
    stagedModify.path = QStringLiteral("src/main.cpp");
    LightCpp::Project::GitEntry stagedAdd;
    stagedAdd.indexStatus = u'A';
    stagedAdd.workTreeStatus = u' ';
    stagedAdd.path = QStringLiteral("src/new.cpp");
    LightCpp::Project::GitEntry unstaged;
    unstaged.indexStatus = u' ';
    unstaged.workTreeStatus = u'M';
    unstaged.path = QStringLiteral("README.md");
    status.entries = {stagedModify, stagedAdd, unstaged};

    GitCommitDialog dialog(status);
    auto* files = dialog.findChild<QListWidget*>(
        QStringLiteral("gitCommitStagedFiles"));
    auto* message = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("gitCommitMessage"));
    auto* ok = dialog.findChild<QPushButton*>(
        QStringLiteral("gitCommitAccept"));
    ASSERT_NE(files, nullptr);
    ASSERT_NE(message, nullptr);
    ASSERT_NE(ok, nullptr);

    // Only the two staged files are shown: what "commit" would record.
    EXPECT_EQ(files->count(), 2);
    EXPECT_NE(files->item(0)->text().indexOf(QStringLiteral("src/main.cpp")), -1);
    EXPECT_NE(files->item(1)->text().indexOf(QStringLiteral("src/new.cpp")), -1);

    EXPECT_FALSE(ok->isEnabled());  // no message yet
    message->setPlainText(QStringLiteral("  fix: something  "));
    EXPECT_TRUE(ok->isEnabled());
    EXPECT_EQ(dialog.message().trimmed(), QStringLiteral("fix: something"));
    EXPECT_FALSE(dialog.amend());
    EXPECT_FALSE(dialog.stageAll());
}

TEST(GitCommitDialogTests, NothingStagedOffersStageAllOrAmend)
{
    LightCpp::Project::GitStatusSummary status;
    status.branch = QStringLiteral("main");
    LightCpp::Project::GitEntry unstaged;
    unstaged.indexStatus = u' ';
    unstaged.workTreeStatus = u'M';
    unstaged.path = QStringLiteral("main.cpp");
    status.entries = {unstaged};

    GitCommitDialog dialog(status);
    auto* message = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("gitCommitMessage"));
    auto* ok = dialog.findChild<QPushButton*>(
        QStringLiteral("gitCommitAccept"));
    auto* stageAll = dialog.findChild<QCheckBox*>(
        QStringLiteral("gitCommitStageAll"));
    auto* amend = dialog.findChild<QCheckBox*>(
        QStringLiteral("gitCommitAmend"));
    ASSERT_NE(message, nullptr);
    ASSERT_NE(ok, nullptr);
    ASSERT_NE(stageAll, nullptr);
    ASSERT_NE(amend, nullptr);

    message->setPlainText(QStringLiteral("wip"));
    EXPECT_FALSE(ok->isEnabled());  // nothing staged, nothing to stage

    stageAll->setChecked(true);
    EXPECT_TRUE(dialog.stageAll());
    EXPECT_TRUE(ok->isEnabled());

    stageAll->setChecked(false);
    EXPECT_FALSE(ok->isEnabled());
    amend->setChecked(true);
    EXPECT_TRUE(dialog.amend());
    EXPECT_TRUE(ok->isEnabled());
}

TEST(GitCommitDialogTests, CommandLineCarriesTheChosenOptions)
{
    GitCommitOptions options;
    options.message = QStringLiteral("  feat: thing\n");
    EXPECT_EQ(gitCommitCommandArguments(options),
              (QStringList{QStringLiteral("commit"), QStringLiteral("-m"),
                           QStringLiteral("feat: thing")}));

    options.amend = true;
    options.sign = true;
    options.signOff = true;
    EXPECT_EQ(gitCommitCommandArguments(options),
              (QStringList{QStringLiteral("commit"), QStringLiteral("-S"),
                           QStringLiteral("-s"), QStringLiteral("--amend"),
                           QStringLiteral("-m"),
                           QStringLiteral("feat: thing")}));
}
