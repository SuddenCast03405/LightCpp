// AttachDialog — what to attach to, collected in one place.
//
// Three ways to get a debugger onto something that is already there, and they
// need different inputs: a process id, a core file, or a connection string.
// They live in one dialog because they are one decision ("attach"), and the
// user picks the kind first.
//
// The dialog collects text only. Turning "1234" into `-interpreter-exec
// console "attach 1234"` is the plugin's job (DebuggerDialect::attachCommands),
// so this widget never learns any debugger's syntax.

#pragma once

#include <QDialog>
#include <QString>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace LightCpp::App {

class AttachDialog : public QDialog {
    Q_OBJECT
public:
    enum class Kind {
        Process,
        Core,
        Remote,
    };

    explicit AttachDialog(QWidget* parent = nullptr);

    [[nodiscard]] Kind kind() const;
    /// The pid, core path, or connection string — whatever the kind needs.
    [[nodiscard]] QString target() const;
    /// The executable to read symbols from. Optional for Process (a pid is
    /// enough for gdb), required for Core (nobody can guess it).
    [[nodiscard]] QString executable() const;

    void setExecutable(const QString& path);

signals:
    // No signals: the dialog is read after exec() returns Accepted.

private:
    void updateLabels();

    QComboBox* kind_ = nullptr;
    QLabel* targetLabel_ = nullptr;
    QLineEdit* target_ = nullptr;
    QLineEdit* executable_ = nullptr;
    QPushButton* browseTarget_ = nullptr;
    QPushButton* browseExe_ = nullptr;
    QLabel* hint_ = nullptr;
    QPushButton* ok_ = nullptr;
};

}  // namespace LightCpp::App
