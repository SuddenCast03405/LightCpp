// DebugView — the four panels a paused program is read through: variables,
// watches, the call stack and registers.
//
// Why a separate widget instead of more rows in the Output panel: the Output
// panel is a transcript — it scrolls, it is append-only, and the newest line is
// the interesting one. Inspection is a *table*: the same rows are rewritten on
// every step, and the interesting cell is the one under the cursor. Printing
// locals as text after every step makes the panel unreadable after ten steps
// and makes a value uncopyable.
//
// The view owns no session and no dialect: it is handed finished lists and
// emits what the user asked for. That keeps it testable without a debugger and
// keeps DebugInspector as the only place that knows about request/answer
// pairing.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

#include "LightCpp/Plugin/DebuggerDialect.hpp"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTabWidget;
class QTableWidget;
class QToolButton;
class QTreeWidget;

namespace LightCpp::App {

class DebugView : public QWidget {
    Q_OBJECT
public:
    explicit DebugView(QWidget* parent = nullptr);

    // --- answers coming back from the inspector ---------------------------
    void setVariables(const QList<LightCpp::Plugin::DebugValue>& values);
    void setCallStack(const QList<LightCpp::Plugin::DebugFrame>& frames);
    void setRegisters(const QList<LightCpp::Plugin::DebugValue>& registers);
    void setThreads(const QList<LightCpp::Plugin::DebugThread>& threads);
    /// Raw text views: the debugger lays these out itself (a hex dump, a
    /// disassembly listing), so they are shown verbatim in their own tab
    /// rather than forced into columns that would mean nothing.
    void setMemory(const QString& address, const QString& dump);
    void setDisassembly(const QString& address, const QString& text);
    /// A watch expression's value, matched back to the row it belongs to.
    void setWatchResult(const QString& expression, const QString& value);
    /// An error or notice worth showing where the tables would be — never a
    /// silently empty table, which reads as "this frame has no locals".
    void setNotice(const QString& text);
    /// The session went away: grey the tables out and stop pretending the
    /// values on screen are still the program's.
    void clearSession();

    /// Watch expressions survive restarts, so they are the view's own
    /// business. Set from the settings, read back to persist.
    void setWatchExpressions(const QStringList& expressions);
    [[nodiscard]] QStringList watchExpressions() const;

    /// Scope label ("main() at demo.cpp:20") shown above the variables.
    void setScopeLabel(const QString& text);

    /// Enable/disable the strip so a button never offers something the
    /// session cannot do (Pause with nothing running).
    void setRunning(bool running);
    void setPaused(bool paused);
    /// What the memory / disassembly tabs are currently asking about, so the
    /// user can see it in the tab title.
    [[nodiscard]] QString memoryAddress() const;
    [[nodiscard]] QString disassemblyAddress() const;

    [[nodiscard]] int variableCount() const;
    [[nodiscard]] int frameCount() const;
    [[nodiscard]] int registerCount() const;
    /// Selects the frame row, as a click would.
    void selectFrame(int row);

signals:
    /// The user picked a frame: the inspector should re-read locals for it.
    void frameActivated(int level);
    /// A watch expression needs evaluating.
    void watchRequested(const QString& expression);
    /// Double-clicked a variable: evaluate it (the panel's "expand").
    void variableActivated(const QString& name);
    /// The panel's own control strip. These are the same actions as the Debug
    /// menu, offered where the user is looking while stepping — but the view
    /// only *reports* the intent; MainWindow decides whether it is legal
    /// (nothing to pause when no session runs) and routes it to the debugger.
    void continueRequested();
    /// "Show me memory at this address" / "disassemble this function". The
    /// address comes from the view (a variable's value, a frame's address)
    /// or is left empty for "where the program is".
    void memoryRequested(const QString& address);
    void disassemblyRequested(const QString& address);
    void pauseRequested();
    void attachRequested();
    void logRequested();

private:
    void buildUi();
    void addWatchRow(const QString& expression);
    void setSessionState(bool running);
    QTableWidget* variables_ = nullptr;
    QTreeWidget* stack_ = nullptr;
    QTableWidget* registers_ = nullptr;
    QTableWidget* watches_ = nullptr;
    QPlainTextEdit* memory_ = nullptr;
    QPlainTextEdit* disassembly_ = nullptr;
    QLabel* memoryLabel_ = nullptr;
    QLabel* disassemblyLabel_ = nullptr;
    QString memoryAddress_;
    QString disassemblyAddress_;
    QLineEdit* watchInput_ = nullptr;
    QLabel* scope_ = nullptr;
    QLabel* notice_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QLabel* threadsSummary_ = nullptr;
    QToolButton* continueButton_ = nullptr;
    QToolButton* pauseButton_ = nullptr;
    QStringList watchExpressions_;
    bool hasSession_ = false;
    bool paused_ = false;
};

}  // namespace LightCpp::App
