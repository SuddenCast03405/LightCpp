// GitCommitDialog — the Git > Commit... dialog.
//
// The menu action used to ask for a message with QInputDialog and commit
// whatever was in the index, without showing what that was, and with no way
// to amend or sign. The dialog shows the staged files, takes the message and
// offers the two options git itself documents for a commit (-S sign, -s
// sign-off, --amend). It only collects the choices: MainWindow runs git.

#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

#include "LightCpp/Project/GitStatus.hpp"

class QCheckBox;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

/// What the user chose in GitCommitDialog (or what the Git panel's commit box
/// produces). Plain data: the command line is derived from it by
/// gitCommitCommandArguments(), which is unit-tested.
struct GitCommitOptions {
    QString message;
    bool amend = false;    ///< --amend: rewrite the last commit
    bool sign = false;     ///< -S: GPG-sign the commit
    bool signOff = false;  ///< -s: add Signed-off-by
};

/// `git commit` arguments for `options`, message trimmed.
[[nodiscard]] QStringList gitCommitCommandArguments(const GitCommitOptions& options);

class GitCommitDialog : public QDialog {
    Q_OBJECT
public:
    explicit GitCommitDialog(const LightCpp::Project::GitStatusSummary& status,
                             QWidget* parent = nullptr);

    [[nodiscard]] QString message() const;
    [[nodiscard]] bool amend() const;
    [[nodiscard]] bool sign() const;
    [[nodiscard]] bool signOff() const;
    /// True when the user asked to stage every change before committing
    /// (the only way to commit while nothing was staged).
    [[nodiscard]] bool stageAll() const;

    /// Start with the "sign commit" box ticked — mirrors the Git panel's
    /// Sign commit (GPG) check box.
    void setSignByDefault(bool sign);

private:
    void updateButtonState();

    LightCpp::Project::GitStatusSummary status_;
    QListWidget* files_ = nullptr;
    QLabel* hint_ = nullptr;
    QPlainTextEdit* message_ = nullptr;
    QCheckBox* amend_ = nullptr;
    QCheckBox* sign_ = nullptr;
    QCheckBox* signOff_ = nullptr;
    QCheckBox* stageAll_ = nullptr;
    QPushButton* commitButton_ = nullptr;
};
