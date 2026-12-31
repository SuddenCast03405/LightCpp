#include "LightCpp/App/GitCommitDialog.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

QStringList gitCommitCommandArguments(const GitCommitOptions& options)
{
    QStringList arguments{QStringLiteral("commit")};
    if (options.sign) {
        arguments << QStringLiteral("-S");
    }
    if (options.signOff) {
        arguments << QStringLiteral("-s");
    }
    if (options.amend) {
        arguments << QStringLiteral("--amend");
    }
    // -m is always passed: without it git would try to open an editor, and
    // this process has no terminal to open one in.
    arguments << QStringLiteral("-m") << options.message.trimmed();
    return arguments;
}

GitCommitDialog::GitCommitDialog(
    const LightCpp::Project::GitStatusSummary& status, QWidget* parent)
    : QDialog(parent), status_(status)
{
    setWindowTitle(tr("Commit"));
    auto* layout = new QVBoxLayout(this);

    QList<LightCpp::Project::GitEntry> staged;
    for (const LightCpp::Project::GitEntry& entry : status_.entries) {
        if (entry.hasStagedChanges()) {
            staged.append(entry);
        }
    }

    const QString branch = status_.branch.isEmpty()
                               ? tr("(detached HEAD)")
                               : status_.branch;
    auto* summary = new QLabel(
        tr("Branch %1 — %2 file(s) staged").arg(branch).arg(staged.size()),
        this);
    summary->setObjectName(QStringLiteral("gitCommitSummary"));
    layout->addWidget(summary);

    files_ = new QListWidget(this);
    files_->setObjectName(QStringLiteral("gitCommitStagedFiles"));
    files_->setSelectionMode(QAbstractItemView::NoSelection);
    for (const LightCpp::Project::GitEntry& entry : staged) {
        const QString label = entry.originalPath.isEmpty()
                                  ? entry.path
                                  : entry.originalPath + QStringLiteral(" → ")
                                        + entry.path;
        files_->addItem(entry.code().trimmed().isEmpty()
                            ? label
                            : entry.code() + QStringLiteral("  ") + label);
    }
    files_->setVisible(!staged.isEmpty());
    if (!staged.isEmpty()) {
        // Size the list to its rows: a fixed 140px box with two files in it
        // is mostly empty space, and "how much is staged" is easier to read
        // when the box itself ends where the list does.
        const int rowHeight = files_->fontMetrics().height() + 8;
        files_->setFixedHeight(
            qBound(48, static_cast<int>(staged.size()) * rowHeight + 10, 140));
    }
    layout->addWidget(files_);

    if (staged.isEmpty()) {
        hint_ = new QLabel(
            status_.isEmpty()
                ? tr("The working tree has no changes to commit.")
                : tr("Nothing is staged. Tick \"Stage all changes\" to commit "
                     "every change, or stage files in the Git panel first."),
            this);
        hint_->setObjectName(QStringLiteral("gitCommitHint"));
        hint_->setWordWrap(true);
        layout->addWidget(hint_);
    }

    message_ = new QPlainTextEdit(this);
    message_->setObjectName(QStringLiteral("gitCommitMessage"));
    message_->setPlaceholderText(tr("Commit message"));
    message_->setFixedHeight(96);
    message_->setTabChangesFocus(true);
    layout->addWidget(message_);

    amend_ = new QCheckBox(tr("&Amend the last commit"), this);
    amend_->setObjectName(QStringLiteral("gitCommitAmend"));
    amend_->setToolTip(tr("Replace the most recent commit instead of adding "
                          "a new one"));
    layout->addWidget(amend_);

    if (staged.isEmpty() && !status_.isEmpty()) {
        stageAll_ = new QCheckBox(tr("Stage &all changes before committing"),
                                  this);
        stageAll_->setObjectName(QStringLiteral("gitCommitStageAll"));
        stageAll_->setToolTip(
            tr("Runs git add -A first, like the Git panel's commit box does "
               "when nothing is staged"));
        layout->addWidget(stageAll_);
        connect(stageAll_, &QCheckBox::toggled, this,
                [this](bool) { updateButtonState(); });
    }

    sign_ = new QCheckBox(tr("&Sign commit (GPG)"), this);
    sign_->setObjectName(QStringLiteral("gitCommitSign"));
    sign_->setToolTip(tr("Passes -S to git commit"));
    layout->addWidget(sign_);

    signOff_ = new QCheckBox(tr("Add Signed-&off-by"), this);
    signOff_->setObjectName(QStringLiteral("gitCommitSignOff"));
    signOff_->setToolTip(tr("Passes -s to add a Signed-off-by trailer"));
    layout->addWidget(signOff_);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Commit"));
    commitButton_ = buttons->button(QDialogButtonBox::Ok);
    commitButton_->setObjectName(QStringLiteral("gitCommitAccept"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    connect(message_, &QPlainTextEdit::textChanged, this,
            [this] { updateButtonState(); });
    connect(amend_, &QCheckBox::toggled, this,
            [this](bool) { updateButtonState(); });
    updateButtonState();
    message_->setFocus();
}

void GitCommitDialog::setSignByDefault(bool sign)
{
    sign_->setChecked(sign);
}

QString GitCommitDialog::message() const
{
    return message_->toPlainText();
}

bool GitCommitDialog::amend() const
{
    return amend_->isChecked();
}

bool GitCommitDialog::sign() const
{
    return sign_->isChecked();
}

bool GitCommitDialog::signOff() const
{
    return signOff_->isChecked();
}

bool GitCommitDialog::stageAll() const
{
    return stageAll_ != nullptr && stageAll_->isChecked();
}

void GitCommitDialog::updateButtonState()
{
    bool hasStaged = false;
    for (const LightCpp::Project::GitEntry& entry : status_.entries) {
        if (entry.hasStagedChanges()) {
            hasStaged = true;
            break;
        }
    }
    const bool hasMessage = !message_->toPlainText().trimmed().isEmpty();
    const bool amend = amend_->isChecked();
    // A commit needs a message (git would otherwise wait on an editor) and
    // something to commit: staged files, an amend, or "stage all" with
    // actual changes.
    const bool hasContent = hasStaged || amend
                            || (stageAll() && !status_.isEmpty());
    if (commitButton_ != nullptr) {
        commitButton_->setEnabled(hasMessage && hasContent);
    }
}
