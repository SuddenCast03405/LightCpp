// DebugViewTests — the debug panels without a debugger.
//
// The view takes finished lists and emits intent, which is exactly why it can
// be tested here: no gdb, no QProcess, no session. What is worth pinning is
// not the Qt plumbing but the decisions hidden in it:
//   * an empty answer and "no session" must not look the same on screen —
//     an empty table that means "not asked yet" is the bug users report as
//     "the debugger shows nothing";
//   * a frame row carries the debugger's frame *level*, not its row index,
//     because the dialect's frame-selection command takes the level;
//   * watch expressions belong to the user and survive a session ending,
//     while their values do not.

#include "LightCpp/App/DebugView.hpp"

#include <gtest/gtest.h>

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QWidget>

namespace {

using LightCpp::App::DebugView;
using LightCpp::Plugin::DebugFrame;
using LightCpp::Plugin::DebugThread;
using LightCpp::Plugin::DebugValue;

/// The suite's main() owns the QApplication (see CodeFormatterTests.cpp): a
/// second application object cannot coexist with it, so the tests only check
/// that it is the right kind.
void requireWidgetsApplication()
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
              nullptr)
        << "the test main() must create a QApplication";
}

DebugValue value(const QString& name, const QString& text,
                 const QString& type = QString())
{
    return {name, text, type};
}

TEST(DebugViewTest, VariablesBecomeRowsWithValueAndType)
{
    requireWidgetsApplication();
    DebugView view;
    view.setVariables({value(QStringLiteral("data"),
                             QStringLiteral("{1, 2, 3, 4}"),
                             QStringLiteral("std::vector<int>")),
                       value(QStringLiteral("counter"), QStringLiteral("7"),
                             QStringLiteral("static int"))});

    EXPECT_EQ(view.variableCount(), 2);
    auto* table = view.findChild<QTableWidget*>(QStringLiteral("debugVariables"));
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(table->item(0, 0)->text(), QStringLiteral("data"));
    EXPECT_EQ(table->item(0, 1)->text(), QStringLiteral("{1, 2, 3, 4}"));
    EXPECT_EQ(table->item(0, 2)->text(), QStringLiteral("std::vector<int>"));
    EXPECT_EQ(table->item(1, 0)->text(), QStringLiteral("counter"));
}

TEST(DebugViewTest, EmptyAnswerIsNotTheSameAsNoSession)
{
    requireWidgetsApplication();
    DebugView view;
    // Before any session: the enabled state says "not running" and a notice
    // explains it, so an empty table cannot be misread as "no locals".
    auto* table = view.findChild<QTableWidget*>(QStringLiteral("debugVariables"));
    ASSERT_NE(table, nullptr);
    EXPECT_FALSE(table->isEnabled());

    view.setVariables({});
    // An empty answer from a live session: enabled, no notice. "This frame has
    // no locals" is a real answer.
    EXPECT_TRUE(table->isEnabled());
    EXPECT_EQ(view.variableCount(), 0);

    view.clearSession();
    EXPECT_FALSE(table->isEnabled());
}

TEST(DebugViewTest, CallStackRowsCarryTheFrameLevelNotTheRowIndex)
{
    requireWidgetsApplication();
    DebugView view;
    // A debugger may report levels that are not 0..n (gdb's `-stack-list-frames
    // 0 32` can start above zero after a frame selection), so the row order and
    // the level must stay separate: clicking row 0 must ask for the level the
    // debugger printed, not for "frame 0".
    view.setCallStack({DebugFrame{3, QStringLiteral("inner"),
                                  QStringLiteral("/tmp/a.cpp"), 11,
                                  QStringLiteral("0x1000")},
                       DebugFrame{4, QStringLiteral("main"),
                                  QStringLiteral("/tmp/a.cpp"), 20,
                                  QStringLiteral("0x2000")}});
    ASSERT_EQ(view.frameCount(), 2);

    int asked = -1;
    QObject::connect(&view, &DebugView::frameActivated,
                     [&asked](int level) { asked = level; });
    auto* stack = view.findChild<QTreeWidget*>(QStringLiteral("debugCallStack"));
    ASSERT_NE(stack, nullptr);
    stack->setCurrentItem(stack->topLevelItem(1));
    EXPECT_EQ(asked, 4);

    // The location column is 1-based, because that is what file:line notation
    // means everywhere else in the IDE.
    EXPECT_EQ(stack->topLevelItem(1)->text(1), QStringLiteral("/tmp/a.cpp:21"));
    EXPECT_EQ(stack->topLevelItem(0)->text(0), QStringLiteral("inner"));
}

TEST(DebugViewTest, FrameWithoutSourceShowsItsAddressNotLineOne)
{
    requireWidgetsApplication();
    DebugView view;
    // Library frames (clock_nanosleep in libc) carry no file. ":1" would be a
    // lie about a line that does not exist; the address is what is known.
    view.setCallStack({DebugFrame{0, QStringLiteral("clock_nanosleep"), QString(),
                                  0, QStringLiteral("0x00007f0000001a")},
                       DebugFrame{1, QStringLiteral("main"),
                                  QStringLiteral("/tmp/a.cpp"), 4,
                                  QStringLiteral("0x2000")}});
    auto* stack = view.findChild<QTreeWidget*>(QStringLiteral("debugCallStack"));
    ASSERT_NE(stack, nullptr);
    EXPECT_EQ(stack->topLevelItem(0)->text(1), QStringLiteral("0x00007f0000001a"));
    EXPECT_EQ(stack->topLevelItem(1)->text(1), QStringLiteral("/tmp/a.cpp:5"));
}

TEST(DebugViewTest, ContinueAndPauseAreNeverBothLive)
{
    requireWidgetsApplication();
    DebugView view;
    auto* cont = view.findChild<QToolButton*>(QStringLiteral("debugContinue"));
    auto* pause = view.findChild<QToolButton*>(QStringLiteral("debugPause"));
    ASSERT_NE(cont, nullptr);
    ASSERT_NE(pause, nullptr);

    // No session: neither is offered.
    EXPECT_FALSE(cont->isEnabled());
    EXPECT_FALSE(pause->isEnabled());

    // Running: only Pause.
    view.setRunning(true);
    view.setPaused(false);
    EXPECT_FALSE(cont->isEnabled());
    EXPECT_TRUE(pause->isEnabled());

    // Stopped: only Continue.
    view.setPaused(true);
    EXPECT_TRUE(cont->isEnabled());
    EXPECT_FALSE(pause->isEnabled());

    // Back to running, then the session ends: both go away, and the pause
    // state must not resurrect Continue on the next session's start.
    view.setPaused(false);
    EXPECT_TRUE(pause->isEnabled());
    view.clearSession();
    EXPECT_FALSE(cont->isEnabled());
    EXPECT_FALSE(pause->isEnabled());
}

TEST(DebugViewTest, WatchesSurviveTheSessionButTheirValuesDoNot)
{
    requireWidgetsApplication();
    DebugView view;
    view.setWatchExpressions({QStringLiteral("counter"), QStringLiteral("x + 1")});
    EXPECT_EQ(view.watchExpressions(),
              QStringList({QStringLiteral("counter"), QStringLiteral("x + 1")}));

    view.setWatchResult(QStringLiteral("counter"), QStringLiteral("7"));
    auto* watches = view.findChild<QTableWidget*>(QStringLiteral("debugWatches"));
    ASSERT_NE(watches, nullptr);
    ASSERT_EQ(watches->rowCount(), 2);
    EXPECT_EQ(watches->item(0, 1)->text(), QStringLiteral("7"));

    view.clearSession();
    // The expression list is the user's, so it stays...
    EXPECT_EQ(view.watchExpressions().size(), 2);
    // ...but the numbers were the dead process's, so they are gone.
    EXPECT_EQ(watches->item(0, 1)->text(), QStringLiteral("(no session)"));
}

TEST(DebugViewTest, AddingAWatchEmitsTheRequestOnceAndKeepsOrder)
{
    requireWidgetsApplication();
    DebugView view;
    QStringList requested;
    QObject::connect(&view, &DebugView::watchRequested,
                     [&requested](const QString& expression) {
                         requested.append(expression);
                     });

    auto* input = view.findChild<QLineEdit*>(QStringLiteral("debugWatchInput"));
    ASSERT_NE(input, nullptr);
    input->setText(QStringLiteral("  data.size()  "));
    emit input->returnPressed();
    EXPECT_EQ(requested, QStringList({QStringLiteral("data.size()")}));
    // Re-adding the same expression must not duplicate the row or re-ask in a
    // way that would make the list grow every time the user hits Enter twice.
    input->setText(QStringLiteral("data.size()"));
    emit input->returnPressed();
    EXPECT_EQ(view.watchExpressions().size(), 1);
}

TEST(DebugViewTest, ThreadsSummaryNamesTheThreads)
{
    requireWidgetsApplication();
    DebugView view;
    // DebugThread is {id, state, name}: the state is the debugger's word, the
    // name is the function or OS name.
    view.setThreads({DebugThread{1, QStringLiteral("stopped"),
                                 QStringLiteral("main")},
                     DebugThread{2, QStringLiteral("running"), QString()}});
    auto* summary = view.findChild<QLabel*>(QStringLiteral("debugThreadsLabel"));
    ASSERT_NE(summary, nullptr);
    EXPECT_TRUE(summary->isVisibleTo(&view) || !summary->text().isEmpty());
    EXPECT_TRUE(summary->text().contains(QLatin1String("main (stopped)")));
    // A thread with no name falls back to its number rather than an empty gap.
    EXPECT_TRUE(summary->text().contains(QLatin1String("2 (running)")));
}


// Regression: the four debug buttons used to be one row and were clipped to
// "ontinue / Pause / ttach... / onsole" at sidebar width.
TEST(DebugViewTest, SidebarWidthFitsEveryStripButtonWithoutClipping)
{
    requireWidgetsApplication();
    DebugView view;
    view.setFixedWidth(226);
    view.resize(226, 600);
    view.show();
    QApplication::processEvents();
    EXPECT_EQ(view.width(), 226);

    auto* continueButton = view.findChild<QToolButton*>(
        QStringLiteral("debugContinue"));
    ASSERT_NE(continueButton, nullptr);
    QWidget* strip = continueButton->parentWidget();
    ASSERT_NE(strip, nullptr);
    EXPECT_LE(strip->minimumSizeHint().width(), 220);
    for (QToolButton* button : strip->findChildren<QToolButton*>()) {
        EXPECT_TRUE(button->isVisible());
        EXPECT_GE(button->width(), button->sizeHint().width())
            << button->text().toStdString();
        EXPECT_LE(button->mapTo(strip, QPoint(button->width(), 0)).x(),
                  strip->width())
            << button->text().toStdString();
    }
}

}  // namespace
