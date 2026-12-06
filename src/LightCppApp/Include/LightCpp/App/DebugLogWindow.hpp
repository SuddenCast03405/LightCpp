// DebugLogWindow — the debugger's raw console, in a window of its own.
//
// Why not just the Debug channel in the Output panel: a debugger's console is
// the noisiest stream in the IDE. One `run` can print a hundred lines of
// library loading, and it lands interleaved with the program's own output, the
// build log and the LSP chatter. The Output panel is where you glance at a
// build error; a session's transcript needs its own space, its own scroll
// position, and a filter box.
//
// It is a QWidget rather than a QDialog so the same class serves the docked
// case and the windowed one (see MainWindow: it is added with
// Qt::Tool so it can sit beside the editor without fighting the layout, and
// the pointer is kept so reopening it does not lose the buffer).

#pragma once

#include <QString>
#include <QStringList>
#include <QWidget>

class QCheckBox;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;

namespace LightCpp::App {

class DebugLogWindow : public QWidget {
    Q_OBJECT
public:
    explicit DebugLogWindow(QWidget* parent = nullptr);

    /// Append console text. Multi-line text keeps its lines; an empty string
    /// is ignored rather than left as a blank paragraph.
    void appendLog(const QString& text);

    /// Drop everything — called when a new session starts, because the
    /// previous run's transcript is not evidence about this one.
    void clearLog();

    [[nodiscard]] QString allText() const;
    /// How many lines the filter currently lets through. Tests use it; the
    /// UI uses it to say "no line matches" instead of showing a blank area.
    [[nodiscard]] int visibleLineCount() const;

    [[nodiscard]] QString filterText() const;
    void setFilterText(const QString& text);

signals:
    /// The user asked to save the log somewhere (the window itself does not
    /// know about file dialogs: the main window owns that policy).
    void saveRequested();

private:
    void rebuildView();
    [[nodiscard]] bool linePasses(const QString& line) const;

    QPlainTextEdit* view_ = nullptr;
    QLineEdit* filter_ = nullptr;
    QCheckBox* follow_ = nullptr;
    QCheckBox* hideNoise_ = nullptr;
    QToolButton* clearButton_ = nullptr;
    QToolButton* saveButton_ = nullptr;
    QStringList lines_;
};

}  // namespace LightCpp::App
