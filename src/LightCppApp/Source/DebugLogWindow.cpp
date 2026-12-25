// DebugLogWindow — implementation.

#include "LightCpp/App/DebugLogWindow.hpp"

#include <QCheckBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace LightCpp::App {

namespace {

/// Lines nobody reads while debugging, but which arrive constantly.
///
/// This is not "MI noise" in general — the MI records are what makes the
/// console truthful. It is the one record type that is pure bookkeeping and
/// arrives in bursts: gdb prints one `=library-loaded` per shared library per
/// run, which on a Qt program is dozens of lines before the first breakpoint.
/// And the debuginfod banner, which gdb prints once per session whether or not
/// anything is missing symbols.
bool isBookkeeping(const QString& line)
{
    return line.startsWith(QLatin1String("=library-loaded"))
           || line.startsWith(QLatin1String("=library-unloaded"))
           || line.contains(QLatin1String("debuginfod"))
           || line.contains(QLatin1String("Enable debuginfod"));
}

}  // namespace

DebugLogWindow::DebugLogWindow(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("debugLogWindow"));
    setWindowTitle(tr("Debug Console"));
    // A tool window: it can float beside the editor without stealing the
    // taskbar entry, which for a log you keep open all session is right.
    // It is *not* always-on-top: a top-most tool window whose default
    // geometry is the screen origin sits over the main window's menu bar
    // and swallows clicks meant for it (F3). Ordinary stacking still lets
    // the user see the log beside the editor and raise it when needed.
    setWindowFlags(Qt::Tool);
    // Give it a sensible size and put it beside the main window rather than
    // at the screen origin, where it would cover the main menu bar.
    if (parent != nullptr) {
        resize(520, 360);
        const QRect parentFrame = parent->frameGeometry();
        move(parentFrame.right() - 560, parentFrame.top() + 80);
    } else {
        resize(520, 360);
    }

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(2);

    auto* bar = new QHBoxLayout();
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(4);

    filter_ = new QLineEdit(this);
    filter_->setObjectName(QStringLiteral("debugLogFilter"));
    filter_->setPlaceholderText(tr("filter lines (substring, case-insensitive)"));
    filter_->setClearButtonEnabled(true);
    bar->addWidget(filter_, 1);

    hideNoise_ = new QCheckBox(tr("hide library loads"), this);
    hideNoise_->setObjectName(QStringLiteral("debugLogHideNoise"));
    hideNoise_->setChecked(true);
    bar->addWidget(hideNoise_);

    follow_ = new QCheckBox(tr("follow"), this);
    follow_->setObjectName(QStringLiteral("debugLogFollow"));
    follow_->setChecked(true);
    follow_->setToolTip(tr("Scroll to the newest line as it arrives"));
    bar->addWidget(follow_);

    clearButton_ = new QToolButton(this);
    clearButton_->setObjectName(QStringLiteral("debugLogClear"));
    clearButton_->setText(tr("Clear"));
    clearButton_->setToolTip(tr("Discard the transcript"));
    bar->addWidget(clearButton_);

    saveButton_ = new QToolButton(this);
    saveButton_->setObjectName(QStringLiteral("debugLogSave"));
    saveButton_->setText(tr("Save..."));
    saveButton_->setToolTip(tr("Write the visible lines to a file"));
    bar->addWidget(saveButton_);

    layout->addLayout(bar);

    view_ = new QPlainTextEdit(this);
    view_->setObjectName(QStringLiteral("debugLogView"));
    view_->setReadOnly(true);
    view_->setUndoRedoEnabled(false);
    view_->setMaximumBlockCount(20000);  // a long session must not eat memory
    view_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view_->setLineWrapMode(QPlainTextEdit::NoWrap);
    layout->addWidget(view_, 1);

    connect(filter_, &QLineEdit::textChanged, this,
            [this](const QString&) { rebuildView(); });
    connect(hideNoise_, &QCheckBox::toggled, this,
            [this](bool) { rebuildView(); });
    connect(clearButton_, &QToolButton::clicked, this, &DebugLogWindow::clearLog);
    connect(saveButton_, &QToolButton::clicked, this,
            [this] { emit saveRequested(); });
}

void DebugLogWindow::appendLog(const QString& text)
{
    if (text.isEmpty()) {
        return;
    }
    const QStringList incoming = text.split(QLatin1Char('\n'));
    bool appended = false;
    for (const QString& line : incoming) {
        if (line.isEmpty() && incoming.size() == 1) {
            continue;
        }
        lines_.append(line);
        if (linePasses(line)) {
            view_->appendPlainText(line);
            appended = true;
        }
    }
    // Filter state can drop everything; follow must not scroll a view that
    // did not change.
    if (appended && follow_->isChecked()) {
        auto* bar = view_->verticalScrollBar();
        bar->setValue(bar->maximum());
    }
}

void DebugLogWindow::clearLog()
{
    lines_.clear();
    view_->clear();
}

QString DebugLogWindow::allText() const
{
    return lines_.join(QLatin1Char('\n'));
}

int DebugLogWindow::visibleLineCount() const
{
    return view_->document()->blockCount();
}

QString DebugLogWindow::filterText() const
{
    return filter_->text();
}

void DebugLogWindow::setFilterText(const QString& text)
{
    filter_->setText(text);  // triggers rebuildView through the signal
}

bool DebugLogWindow::linePasses(const QString& line) const
{
    if (hideNoise_->isChecked() && isBookkeeping(line)) {
        return false;
    }
    const QString needle = filter_->text().trimmed();
    return needle.isEmpty() || line.contains(needle, Qt::CaseInsensitive);
}

void DebugLogWindow::rebuildView()
{
    // Rebuilding is O(lines) and happens per keystroke. With the cap at 20k
    // lines that is a few milliseconds — cheaper than keeping a second
    // filtered model in sync, and it cannot drift from the source of truth.
    const QStringList kept = [this] {
        QStringList out;
        out.reserve(lines_.size());
        for (const QString& line : std::as_const(lines_)) {
            if (linePasses(line)) {
                out.append(line);
            }
        }
        return out;
    }();
    view_->setPlainText(kept.join(QLatin1Char('\n')));
    if (follow_->isChecked()) {
        auto* bar = view_->verticalScrollBar();
        bar->setValue(bar->maximum());
    }
}

}  // namespace LightCpp::App
