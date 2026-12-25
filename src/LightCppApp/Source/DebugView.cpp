// DebugView — implementation.

#include "LightCpp/App/DebugView.hpp"

#include <QAbstractItemView>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace LightCpp::App {

namespace {

/// Values are compared by eye, so they get the monospace face; names are read
/// as identifiers and get the same one.
QFont monoFont()
{
    return QFontDatabase::systemFont(QFontDatabase::FixedFont);
}

QTableWidgetItem* readOnlyItem(const QString& text)
{
    auto* item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

}  // namespace

DebugView::DebugView(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void DebugView::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // The control strip first: while debugging, the thing you reach for most
    // is Continue/Pause, and it belongs above the tables rather than in a menu
    // at the top of the screen.
    auto* strip = new QWidget(this);
    auto* stripLayout = new QGridLayout(strip);
    stripLayout->setContentsMargins(2, 2, 2, 0);
    stripLayout->setSpacing(2);
    continueButton_ = new QToolButton(strip);
    continueButton_->setObjectName(QStringLiteral("debugContinue"));
    continueButton_->setText(tr("Continue"));
    continueButton_->setToolTip(tr("Resume the stopped program"));
    stripLayout->addWidget(continueButton_, 0, 0);
    pauseButton_ = new QToolButton(strip);
    pauseButton_->setObjectName(QStringLiteral("debugPause"));
    pauseButton_->setText(tr("Pause"));
    pauseButton_->setToolTip(tr("Stop the running program where it is"));
    stripLayout->addWidget(pauseButton_, 0, 1);
    // Two rows: at sidebar width one row of four text buttons clipped every
    // label to "ontinue / Pause / ttach... / onsole".
    auto* attachButton = new QToolButton(strip);
    attachButton->setObjectName(QStringLiteral("debugAttach"));
    attachButton->setText(tr("Attach..."));
    stripLayout->addWidget(attachButton, 1, 0);
    auto* logButton = new QToolButton(strip);
    logButton->setObjectName(QStringLiteral("debugLogButton"));
    logButton->setText(tr("Console"));
    logButton->setToolTip(tr("Open the debugger's raw output"));
    stripLayout->addWidget(logButton, 1, 1);
    stripLayout->setColumnStretch(0, 1);
    stripLayout->setColumnStretch(1, 1);
    layout->addWidget(strip);
    connect(continueButton_, &QToolButton::clicked, this,
            &DebugView::continueRequested);
    connect(pauseButton_, &QToolButton::clicked, this, &DebugView::pauseRequested);
    connect(attachButton, &QToolButton::clicked, this, &DebugView::attachRequested);
    connect(logButton, &QToolButton::clicked, this, &DebugView::logRequested);
    setRunning(false);
    setPaused(false);

    scope_ = new QLabel(this);
    scope_->setObjectName(QStringLiteral("debugScopeLabel"));
    scope_->setContentsMargins(6, 2, 6, 2);
    scope_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(scope_);

    notice_ = new QLabel(this);
    notice_->setObjectName(QStringLiteral("debugNoticeLabel"));
    notice_->setContentsMargins(6, 2, 6, 2);
    notice_->setWordWrap(true);
    notice_->hide();
    layout->addWidget(notice_);

    threadsSummary_ = new QLabel(this);
    threadsSummary_->setObjectName(QStringLiteral("debugThreadsLabel"));
    threadsSummary_->setContentsMargins(6, 0, 6, 2);
    threadsSummary_->hide();
    layout->addWidget(threadsSummary_);

    tabs_ = new QTabWidget(this);
    tabs_->setObjectName(QStringLiteral("debugViewTabs"));
    tabs_->setDocumentMode(true);

    // --- Variables -------------------------------------------------------
    variables_ = new QTableWidget(this);
    variables_->setObjectName(QStringLiteral("debugVariables"));
    variables_->setColumnCount(3);
    variables_->setHorizontalHeaderLabels(
        {tr("Name"), tr("Value"), tr("Type")});
    variables_->verticalHeader()->hide();
    variables_->setSelectionBehavior(QAbstractItemView::SelectRows);
    variables_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    variables_->setShowGrid(false);
    variables_->setWordWrap(false);
    variables_->setFont(monoFont());
    variables_->horizontalHeader()->setStretchLastSection(true);
    variables_->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    connect(variables_, &QTableWidget::cellDoubleClicked, this,
            [this](int row, int) {
                const auto* item = variables_->item(row, 0);
                if (item != nullptr) {
                    emit variableActivated(item->text());
                }
            });
    tabs_->addTab(variables_, tr("Variables"));

    // --- Watch -----------------------------------------------------------
    auto* watchPage = new QWidget(this);
    auto* watchLayout = new QVBoxLayout(watchPage);
    watchLayout->setContentsMargins(0, 0, 0, 0);
    watchLayout->setSpacing(0);
    watches_ = new QTableWidget(watchPage);
    watches_->setObjectName(QStringLiteral("debugWatches"));
    watches_->setColumnCount(2);
    watches_->setHorizontalHeaderLabels({tr("Expression"), tr("Value")});
    watches_->verticalHeader()->hide();
    watches_->setSelectionBehavior(QAbstractItemView::SelectRows);
    watches_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    watches_->setShowGrid(false);
    watches_->setFont(monoFont());
    watches_->horizontalHeader()->setStretchLastSection(true);
    watches_->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    watchLayout->addWidget(watches_);

    auto* addRow = new QWidget(watchPage);
    auto* addLayout = new QHBoxLayout(addRow);
    addLayout->setContentsMargins(2, 2, 2, 2);
    addLayout->setSpacing(2);
    watchInput_ = new QLineEdit(addRow);
    watchInput_->setObjectName(QStringLiteral("debugWatchInput"));
    watchInput_->setPlaceholderText(tr("expression to watch"));
    addLayout->addWidget(watchInput_, 1);
    auto* addButton = new QPushButton(QStringLiteral("+"), addRow);
    addButton->setObjectName(QStringLiteral("debugWatchAdd"));
    addButton->setToolTip(tr("Watch this expression"));
    addButton->setFixedWidth(28);
    addLayout->addWidget(addButton);
    watchLayout->addWidget(addRow);
    tabs_->addTab(watchPage, tr("Watch"));

    const auto commitWatch = [this] {
        const QString expression = watchInput_->text().trimmed();
        if (expression.isEmpty()) {
            return;
        }
        addWatchRow(expression);
        watchInput_->clear();
        emit watchRequested(expression);
    };
    connect(addButton, &QPushButton::clicked, this, commitWatch);
    connect(watchInput_, &QLineEdit::returnPressed, this, commitWatch);
    connect(watches_, &QTableWidget::cellDoubleClicked, this,
            [this](int row, int) {
                // Double-clicking a watch row re-reads it: the usual way to
                // refresh one value without stepping.
                if (row >= 0 && row < watchExpressions_.size()) {
                    emit watchRequested(watchExpressions_.at(row));
                }
            });

    // --- Call stack ------------------------------------------------------
    stack_ = new QTreeWidget(this);
    stack_->setObjectName(QStringLiteral("debugCallStack"));
    stack_->setColumnCount(2);
    stack_->setHeaderLabels({tr("Function"), tr("Location")});
    stack_->setRootIsDecorated(false);
    stack_->setUniformRowHeights(true);
    stack_->setFont(monoFont());
    stack_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    stack_->header()->setStretchLastSection(true);
    connect(stack_, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem* item, QTreeWidgetItem*) {
                if (item == nullptr) {
                    return;
                }
                // The frame's level is stashed on the item: the visible row
                // order is the debugger's order, but the level is what the
                // dialect's frame-selection command takes.
                emit frameActivated(item->data(0, Qt::UserRole).toInt());
            });
    tabs_->addTab(stack_, tr("Call Stack"));

    // --- Registers -------------------------------------------------------
    registers_ = new QTableWidget(this);
    registers_->setObjectName(QStringLiteral("debugRegisters"));
    registers_->setColumnCount(2);
    registers_->setHorizontalHeaderLabels({tr("Register"), tr("Value")});
    registers_->verticalHeader()->hide();
    registers_->setSelectionBehavior(QAbstractItemView::SelectRows);
    registers_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    registers_->setShowGrid(false);
    registers_->setFont(monoFont());
    registers_->horizontalHeader()->setStretchLastSection(true);
    registers_->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    tabs_->addTab(registers_, tr("Registers"));

    // --- Memory ----------------------------------------------------------
    auto* memoryPage = new QWidget(this);
    auto* memoryLayout = new QVBoxLayout(memoryPage);
    memoryLayout->setContentsMargins(0, 0, 0, 0);
    memoryLayout->setSpacing(2);
    auto* memoryBar = new QHBoxLayout();
    memoryBar->setContentsMargins(2, 2, 2, 0);
    auto* memoryInput = new QLineEdit(memoryPage);
    memoryInput->setObjectName(QStringLiteral("debugMemoryAddress"));
    memoryInput->setPlaceholderText(
        tr("address or expression (empty = wherever the program stopped)"));
    memoryBar->addWidget(memoryInput, 1);
    auto* memoryGo = new QPushButton(tr("Read"), memoryPage);
    memoryGo->setObjectName(QStringLiteral("debugMemoryRead"));
    memoryBar->addWidget(memoryGo);
    memoryLayout->addLayout(memoryBar);
    memoryLabel_ = new QLabel(memoryPage);
    memoryLabel_->setObjectName(QStringLiteral("debugMemoryLabel"));
    memoryLabel_->setContentsMargins(2, 0, 2, 0);
    memoryLayout->addWidget(memoryLabel_);
    memory_ = new QPlainTextEdit(memoryPage);
    memory_->setObjectName(QStringLiteral("debugMemoryView"));
    memory_->setReadOnly(true);
    memory_->setFont(monoFont());
    memory_->setLineWrapMode(QPlainTextEdit::NoWrap);
    memoryLayout->addWidget(memory_, 1);
    tabs_->addTab(memoryPage, tr("Memory"));
    connect(memoryGo, &QPushButton::clicked, this, [this, memoryInput] {
        emit memoryRequested(memoryInput->text().trimmed());
    });
    connect(memoryInput, &QLineEdit::returnPressed, this, [this, memoryInput] {
        emit memoryRequested(memoryInput->text().trimmed());
    });

    // --- Disassembly -----------------------------------------------------
    auto* disassemblyPage = new QWidget(this);
    auto* disassemblyLayout = new QVBoxLayout(disassemblyPage);
    disassemblyLayout->setContentsMargins(0, 0, 0, 0);
    disassemblyLayout->setSpacing(2);
    auto* disassemblyBar = new QHBoxLayout();
    disassemblyBar->setContentsMargins(2, 2, 2, 0);
    auto* disassemblyInput = new QLineEdit(disassemblyPage);
    disassemblyInput->setObjectName(QStringLiteral("debugDisassemblyAddress"));
    disassemblyInput->setPlaceholderText(
        tr("function or address (empty = the current frame)"));
    disassemblyBar->addWidget(disassemblyInput, 1);
    auto* disassemblyGo = new QPushButton(tr("Show"), disassemblyPage);
    disassemblyGo->setObjectName(QStringLiteral("debugDisassemblyShow"));
    disassemblyBar->addWidget(disassemblyGo);
    disassemblyLayout->addLayout(disassemblyBar);
    disassemblyLabel_ = new QLabel(disassemblyPage);
    disassemblyLabel_->setObjectName(QStringLiteral("debugDisassemblyLabel"));
    disassemblyLabel_->setContentsMargins(2, 0, 2, 0);
    disassemblyLayout->addWidget(disassemblyLabel_);
    disassembly_ = new QPlainTextEdit(disassemblyPage);
    disassembly_->setObjectName(QStringLiteral("debugDisassemblyView"));
    disassembly_->setReadOnly(true);
    disassembly_->setFont(monoFont());
    disassembly_->setLineWrapMode(QPlainTextEdit::NoWrap);
    disassemblyLayout->addWidget(disassembly_, 1);
    tabs_->addTab(disassemblyPage, tr("Disassembly"));
    connect(disassemblyGo, &QPushButton::clicked, this, [this, disassemblyInput] {
        emit disassemblyRequested(disassemblyInput->text().trimmed());
    });
    connect(disassemblyInput, &QLineEdit::returnPressed, this,
            [this, disassemblyInput] {
                emit disassemblyRequested(disassemblyInput->text().trimmed());
            });

    layout->addWidget(tabs_, 1);
    setSessionState(false);
}

void DebugView::setRunning(bool running)
{
    // One input, one meaning: "a session is running". setSessionState() calls
    // this for the tables; the session's own paused flag then decides which of
    // the two buttons is live.
    hasSession_ = running;
    // Continue and Pause are mutually exclusive states of one session, never
    // two buttons that are both live.
    if (continueButton_ != nullptr) {
        continueButton_->setEnabled(running && paused_);
    }
    if (pauseButton_ != nullptr) {
        pauseButton_->setEnabled(running && !paused_);
    }
}

void DebugView::setPaused(bool paused)
{
    paused_ = paused;
    setRunning(hasSession_);
}

void DebugView::setSessionState(bool running)
{
    setRunning(running);
    for (QTableWidget* table : {variables_, registers_, watches_}) {
        table->setEnabled(running);
    }
    stack_->setEnabled(running);
    // The text views can still be read from a finished session — they are a
    // snapshot of something that already happened — but asking for new memory
    // needs a live target, which is the buttons' business, not the pane's.
}

void DebugView::setScopeLabel(const QString& text)
{
    scope_->setText(text);
}

void DebugView::setNotice(const QString& text)
{
    notice_->setText(text);
    notice_->setVisible(!text.isEmpty());
}

void DebugView::setVariables(const QList<LightCpp::Plugin::DebugValue>& values)
{
    setSessionState(true);
    setNotice(QString());
    variables_->setRowCount(values.size());
    for (int row = 0; row < values.size(); ++row) {
        const auto& value = values.at(row);
        variables_->setItem(row, 0, readOnlyItem(value.name));
        variables_->setItem(row, 1, readOnlyItem(value.value));
        variables_->setItem(row, 2, readOnlyItem(value.type));
    }
    variables_->resizeColumnToContents(1);
}

void DebugView::setCallStack(const QList<LightCpp::Plugin::DebugFrame>& frames)
{
    setSessionState(true);
    stack_->clear();
    for (const auto& frame : frames) {
        auto* item = new QTreeWidgetItem(stack_);
        item->setText(0, frame.function.isEmpty() ? tr("(unknown)")
                                                  : frame.function);
        // A frame in a library without debug info has no file; showing ":1"
        // there would read as "line 1 of nowhere". The address is what the
        // debugger actually knows about it.
        item->setText(1, frame.file.isEmpty()
                             ? (frame.address.isEmpty() ? tr("(no source)")
                                                        : frame.address)
                             : QStringLiteral("%1:%2")
                                   .arg(frame.file)
                                   .arg(frame.line + 1));
        item->setData(0, Qt::UserRole, frame.level);
    }
    if (stack_->topLevelItemCount() > 0) {
        // The innermost frame is where the program is: select it so the
        // variables tab and the highlighted row agree.
        stack_->setCurrentItem(stack_->topLevelItem(0));
    }
}

void DebugView::setRegisters(const QList<LightCpp::Plugin::DebugValue>& values)
{
    setSessionState(true);
    registers_->setRowCount(values.size());
    for (int row = 0; row < values.size(); ++row) {
        registers_->setItem(row, 0, readOnlyItem(values.at(row).name));
        registers_->setItem(row, 1, readOnlyItem(values.at(row).value));
    }
}

void DebugView::setThreads(const QList<LightCpp::Plugin::DebugThread>& threads)
{
    if (threads.isEmpty()) {
        threadsSummary_->hide();
        return;
    }
    QStringList parts;
    for (const auto& thread : threads) {
        const QString name =
            thread.name.isEmpty() ? QString::number(thread.id) : thread.name;
        parts << (thread.state.isEmpty()
                      ? name
                      : QStringLiteral("%1 (%2)").arg(name, thread.state));
    }
    // One line is enough for the usual single-threaded program, and the line
    // is where the user looks when the program seems stuck.
    threadsSummary_->setText(tr("Threads: %1").arg(parts.join(QLatin1String(", "))));
    threadsSummary_->show();
}

void DebugView::setMemory(const QString& address, const QString& dump)
{
    setSessionState(true);
    memoryAddress_ = address;
    memory_->setPlainText(dump);
    memoryLabel_->setText(address.isEmpty() ? tr("at the current instruction")
                                            : tr("at %1").arg(address));
}

void DebugView::setDisassembly(const QString& address, const QString& text)
{
    setSessionState(true);
    disassemblyAddress_ = address;
    disassembly_->setPlainText(text);
    disassemblyLabel_->setText(address.isEmpty() ? tr("current frame")
                                                 : tr("%1").arg(address));
}

QString DebugView::memoryAddress() const
{
    return memoryAddress_;
}

QString DebugView::disassemblyAddress() const
{
    return disassemblyAddress_;
}

void DebugView::setWatchResult(const QString& expression, const QString& value)
{
    const int row = watchExpressions_.indexOf(expression);
    if (row < 0) {
        return;
    }
    watches_->setItem(row, 1, readOnlyItem(value));
}

void DebugView::addWatchRow(const QString& expression)
{
    if (watchExpressions_.contains(expression)) {
        return;
    }
    watchExpressions_.append(expression);
    const int row = watches_->rowCount();
    watches_->insertRow(row);
    watches_->setItem(row, 0, readOnlyItem(expression));
    watches_->setItem(row, 1, readOnlyItem(tr("(not read yet)")));
}

void DebugView::setWatchExpressions(const QStringList& expressions)
{
    watches_->setRowCount(0);
    watchExpressions_.clear();
    for (const QString& expression : expressions) {
        if (!expression.trimmed().isEmpty()) {
            addWatchRow(expression.trimmed());
        }
    }
}

QStringList DebugView::watchExpressions() const
{
    return watchExpressions_;
}

void DebugView::clearSession()
{
    setSessionState(false);
    variables_->setRowCount(0);
    registers_->setRowCount(0);
    stack_->clear();
    memory_->clear();
    disassembly_->clear();
    memoryAddress_.clear();
    disassemblyAddress_.clear();
    threadsSummary_->hide();
    scope_->clear();
    // The watch expressions stay: they are the user's, not the session's. But
    // their values are stale now, so say so instead of leaving the last run's
    // numbers on screen as if they were this run's.
    for (int row = 0; row < watches_->rowCount(); ++row) {
        watches_->setItem(row, 1, readOnlyItem(tr("(no session)")));
    }
    setNotice(tr("No debug session is running."));
}

int DebugView::variableCount() const
{
    return variables_->rowCount();
}

int DebugView::frameCount() const
{
    return stack_->topLevelItemCount();
}

int DebugView::registerCount() const
{
    return registers_->rowCount();
}

void DebugView::selectFrame(int row)
{
    if (row < 0 || row >= stack_->topLevelItemCount()) {
        return;
    }
    stack_->setCurrentItem(stack_->topLevelItem(row));
}

}  // namespace LightCpp::App
