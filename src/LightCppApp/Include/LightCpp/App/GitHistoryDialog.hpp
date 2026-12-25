// GitHistoryDialog — the visual history view.
//
// The old "Show Log" action appended `git log --oneline` to the Git output
// channel, which is a transcript rather than a history view: no selection, no
// way to see what a commit changed. This dialog lists the commits in a table
// and answers each selection with `git show`, so a commit's subject, author,
// diff and stat are readable in place.
//
// Reads are synchronous (the same 5 s guard GitBranchDialog uses for
// branch/tag/remote/stash); the two mutating actions go through GitClient so
// one process at a time owns the index.

#pragma once

#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QTreeWidget;

namespace LightCpp::App {
class GitClient;
}

class GitHistoryDialog : public QDialog {
    Q_OBJECT
public:
    explicit GitHistoryDialog(const QString& workingDirectory,
                              QWidget* parent = nullptr);

    /// Point the dialog at a repository (the window's current project root).
    void setWorkingDirectory(const QString& directory);

signals:
    void message(const QString& text);
    /// A cherry-pick / revert finished — the window's Git panel should refresh.
    void repositoryChanged();

private:
    void buildUi();
    [[nodiscard]] QString read(const QStringList& arguments) const;
    void mutate(const QStringList& arguments, const QString& title);
    void refresh();
    void loadSelected();
    [[nodiscard]] QString selectedSha() const;
    void onCherryPick();
    void onRevert();

    QString workingDirectory_;
    LightCpp::App::GitClient* git_ = nullptr;

    QTreeWidget* commitTree_ = nullptr;
    QPlainTextEdit* preview_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};
