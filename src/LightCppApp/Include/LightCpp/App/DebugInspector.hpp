// DebugInspector — the host half of a debug session's inspection: it asks the
// debugger plugin's dialect for commands, feeds them to the live debugger one
// at a time, and hands the replies back as values, frames, registers or text.
//
// Why not put this in DebuggerController: the controller's job is "where is
// the target now" — one state machine over a session's lifetime. Inspection is
// a different rhythm: a question goes out, an answer comes back, and answers
// for one question must not be mixed with the next (a `bt` reply is four
// lines, a `dv` reply is twelve). Keeping it separate also means a session
// with no inspector — a debugger plugin that does not implement the dialect —
// behaves exactly like the old controller.
//
// Request/answer pairing uses a marker line the host sends first
// (echoMarkerFor()). `echo` is spelled the same in all three consoles, so the
// marker appears in the output stream just before the reply: "everything after
// the marker up to the prompt" is exactly one answer. Without it a slow reply
// and a fast question would interleave and the panel would show one request's
// data under another's heading.

#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>

#include "LightCpp/Plugin/DebuggerDialect.hpp"

namespace LightCpp::App {

class DebuggerController;

class DebugInspector : public QObject {
    Q_OBJECT
public:
    explicit DebugInspector(QObject* parent = nullptr);

    /// Attach to the session whose lines carry the answers. Borrowed; the
    /// controller must outlive the inspector or be detached first.
    void setController(DebuggerController* controller);

    /// Bind to a session's dialect. `dialect` is borrowed from the plugin and
    /// must outlive the session (PluginManager owns it for the process's
    /// life). nullptr means "this debugger has no inspector": every request
    /// then reports that, instead of pretending an empty answer.
    void setDialect(const LightCpp::Plugin::DebuggerDialect* dialect);
    /// True when either a console dialect or a live DAP session can answer.
    /// DAP needs no DebuggerDialect: its requests are structured, so the
    /// inspector only has to know which of them to send.
    [[nodiscard]] bool hasDialect() const;

    /// One question at a time; a newer question replaces an unanswered older
    /// one (stale locals are worse than none).
    void requestLocals(int frameLevel = -1);
    void requestRegisters(int frameLevel = -1);
    void requestCallStack();
    void requestThreads();
    void requestEvaluate(const QString& expression, int frameLevel = -1);
    void requestMemory(const QString& address, int length = 64);
    void requestDisassembly(const QString& address);

    /// Thread / frame the next request is about.
    void setCurrentThread(int threadId);
    void setCurrentFrame(int frameLevel);
    [[nodiscard]] int currentThread() const { return currentThread_; }
    [[nodiscard]] int currentFrame() const { return currentFrame_; }

    [[nodiscard]] bool isBusy() const { return busy_; }
    void cancel();

    /// The marker line a request is recognised by. Public for tests; only its
    /// uniqueness matters.
    [[nodiscard]] static QString echoMarkerFor(quint64 serial);

signals:
    void localsReady(const QList<LightCpp::Plugin::DebugValue>& values);
    void registersReady(const QList<LightCpp::Plugin::DebugValue>& values);
    void callStackReady(const QList<LightCpp::Plugin::DebugFrame>& frames);
    void threadsReady(const QList<LightCpp::Plugin::DebugThread>& threads);
    void evaluateReady(const QString& expression,
                       const QList<LightCpp::Plugin::DebugValue>& values);
    void memoryReady(const QString& address, const QString& dump);
    void disassemblyReady(const QString& address, const QString& text);
    /// A request that could not be answered: no session, no dialect, a
    /// timeout, or a reply that arrived after a newer question replaced this
    /// one. The panel shows the text; it never shows an empty table as if the
    /// answer had been "nothing".
    void failed(const QString& request, const QString& message);
    /// A long-running request (locals with a value-expansion round) is still
    /// working; the panel shows this instead of a frozen table.
    void progress(const QString& message);
    void currentThreadChanged(int threadId);
    void currentFrameChanged(int frameLevel);

private:
    enum class Request {
        Locals,
        Registers,
        CallStack,
        Threads,
        Evaluate,
        Memory,
        Disassembly,
    };

    void begin(Request request, const QString& argument, int threadId,
               int frameLevel);

    // --- DAP --------------------------------------------------------------
    [[nodiscard]] bool usingDap() const;
    void beginDap(Request request, const QString& argument, int threadId,
                  int frameLevel);
    qint64 dapRequest(const QString& command,
                      const QJsonObject& arguments = QJsonObject());
    void onDapResponse(qint64 requestSequence, const QString& command,
                       bool success, const QJsonObject& body,
                       const QString& message);
    void dapFail(const QString& message);
    /// Locals arrived, but the dialect wants a second round for values it
    /// refused to print inline (gdb: aggregates). `frames` are passed through
    /// to where localsReady() eventually goes.
    bool fetchFullValues(const QList<LightCpp::Plugin::DebugValue>& inlineValues,
                         const QList<LightCpp::Plugin::DebugFrame>& frames);
    void emitLocals(const QList<LightCpp::Plugin::DebugValue>& values);
    /// Consume one expansion reply. Returns false when the dialect's names
    /// have been refused three times in a row and the round is abandoned.
    bool answerSlot(const QString& line);
    void deliverSecondRound();
    [[nodiscard]] QStringList commandsFor(Request request) const;
    void sendNext();
    void finish();
    void deliver();
    void onDebuggerLine(const QString& line);
    [[nodiscard]] bool isEchoOfOurCommand(const QString& line) const;
    [[nodiscard]] static bool looksLikePrompt(const QString& line);
    /// Strip MI's console-record wrapper (~"text") so the answer list holds
    /// text, not a record. The controller sends each console line both ways.
    [[nodiscard]] static QString unwrapConsoleRecord(const QString& line);
    [[nodiscard]] static bool looksLikeCdbFrame(const QString& line);

    const LightCpp::Plugin::DebuggerDialect* dialect_ = nullptr;
    QPointer<DebuggerController> controller_;
    bool busy_ = false;
    Request request_ = Request::Locals;
    QString argument_;
    int threadId_ = 0;     // thread the current request is about
    int frameLevel_ = -1;  // frame the current request is about
    int currentThread_ = 0;   // selection the Debug panel shows
    int currentFrame_ = -1;
    QStringList pendingCommands_;   // not yet written
    QStringList sentCommands_;      // written; used to ignore their echo
    QStringList answer_;
    quint64 serial_ = 0;
    bool sawMarker_ = false;
    /// True once the marker command's own ^done has gone by, so only that one
    /// is dropped and every later ^done is kept as part of the answer.
    bool markerAnswered_ = false;
    /// Second-round state: the values already parsed, and how many expansions
    /// are still expected.
    QList<LightCpp::Plugin::DebugValue> pendingValues_;
    QList<LightCpp::Plugin::DebugFrame> pendingFrames_;
    QList<QPair<qint64, QString>> valueSlots_;  // index + variable name
    int secondRoundCommands_ = 0;
    int consecutiveErrors_ = 0;
    QTimer timeout_;

    /// DAP request chains are one request deep: each stage is a single
    /// pending request, so a stage enum is enough to route the answer.
    enum class DapStage {
        Idle,
        Threads,
        StackTraceForCallStack,
        StackTraceForLocals,
        StackTraceForRegisters,
        StackTraceForEvaluate,
        ScopesForLocals,
        ScopesForRegisters,
        VariablesForLocals,
        VariablesForRegisters,
        Evaluate,
    };
    DapStage dapStage_ = DapStage::Idle;
    qint64 dapRequestSequence_ = 0;
    QString dapCurrentCommand_;
    QList<LightCpp::Plugin::DebugFrame> dapFrames_;
    int dapFrameIndex_ = 0;
    QString dapExpression_;
};

}  // namespace LightCpp::App
