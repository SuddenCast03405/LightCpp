#pragma once

#include <QDialog>
#include <QString>

class QPlainTextEdit;

// Global namespace like the other App-layer classes (MainWindow, CodeEditor,
// ...) — see the note in ProjectSearchDialog.hpp.

/// One translation unit's real command line, as the compilation database
/// recorded it.
///
/// The command is shown, not reconstructed: the point of the view is to show
/// what the compiler was actually told, which is the only way to see the
/// project's include order, its defines and the flags its generator added.
/// Copy puts the whole line on the clipboard so it can be pasted into a shell.
class CompileCommandDialog : public QDialog {
    Q_OBJECT
public:
    /// `sourceFile` names the unit in the header, `directory` is the entry's
    /// working directory, and `command` is the command line itself.
    CompileCommandDialog(const QString& sourceFile, const QString& directory,
                         const QString& command, QWidget* parent = nullptr);

    /// What the dialog shows and Copy puts on the clipboard.
    [[nodiscard]] QString commandText() const;

private:
    QPlainTextEdit* commandEdit_ = nullptr;
};
