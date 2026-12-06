// DebugLogWindowTests — the debug console's filtering, without a debugger.
//
// The window exists because a debugger console is noisy, so what is worth
// pinning is exactly the noise handling: which lines the filter hides, that
// the filter is case-insensitive and does not change the saved transcript, and
// that a cleared log really is empty (a stale line from the previous run read
// as this run's evidence is the failure mode that matters).

#include "LightCpp/App/DebugLogWindow.hpp"

#include <gtest/gtest.h>

#include <QApplication>
#include <QLineEdit>
#include <QPlainTextEdit>

namespace {

using LightCpp::App::DebugLogWindow;

void requireWidgetsApplication()
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()), nullptr)
        << "the test main() must create a QApplication";
}

TEST(DebugLogWindowTest, LibraryLoadsAreHiddenByDefaultButKeptInTheTranscript)
{
    requireWidgetsApplication();
    DebugLogWindow window;
    window.appendLog(QStringLiteral("=library-loaded,id=\"/lib/libc.so.6\""));
    window.appendLog(QStringLiteral("Breakpoint 1, main () at demo.cpp:20"));

    // Hidden on screen...
    auto* view = window.findChild<QPlainTextEdit*>(QStringLiteral("debugLogView"));
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->document()->blockCount(), 1);
    EXPECT_TRUE(view->toPlainText().contains(QLatin1String("Breakpoint 1")));

    // ...but present in what "Save" writes: the filter is a view choice, and a
    // log that silently drops lines on the way to disk is not a log.
    EXPECT_TRUE(window.allText().contains(QLatin1String("library-loaded")));
}

TEST(DebugLogWindowTest, TheFilterIsCaseInsensitiveAndComposesWithTheNoiseToggle)
{
    requireWidgetsApplication();
    DebugLogWindow window;
    window.appendLog(QStringLiteral("Program received signal SIGSEGV"));
    window.appendLog(QStringLiteral("=library-loaded,id=\"x\""));
    window.appendLog(QStringLiteral("Continuing."));

    window.setFilterText(QStringLiteral("sigsegv"));
    auto* view = window.findChild<QPlainTextEdit*>(QStringLiteral("debugLogView"));
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(window.visibleLineCount(), 1);
    EXPECT_TRUE(view->toPlainText().contains(QLatin1String("SIGSEGV")));

    // A filter that matches only a hidden line shows nothing — the two
    // controls are independent, and "hide library loads" wins.
    window.setFilterText(QStringLiteral("library"));
    EXPECT_EQ(view->toPlainText().trimmed().size(), 0);

    window.setFilterText(QString());
    EXPECT_EQ(window.visibleLineCount(), 2);  // the two non-library lines
}

TEST(DebugLogWindowTest, ClearDropsTheTranscriptSoTheNextRunIsItsOwn)
{
    requireWidgetsApplication();
    DebugLogWindow window;
    window.appendLog(QStringLiteral("old run line"));
    EXPECT_FALSE(window.allText().isEmpty());
    window.clearLog();
    EXPECT_TRUE(window.allText().isEmpty());
    auto* view = window.findChild<QPlainTextEdit*>(QStringLiteral("debugLogView"));
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->toPlainText().trimmed().size(), 0);
}

TEST(DebugLogWindowTest, MultiLineAppendsKeepTheirLines)
{
    requireWidgetsApplication();
    DebugLogWindow window;
    window.appendLog(QStringLiteral("one\ntwo\nthree"));
    auto* view = window.findChild<QPlainTextEdit*>(QStringLiteral("debugLogView"));
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->document()->blockCount(), 3);
    // The transcript is the source of truth, newline-joined in order.
    EXPECT_EQ(window.allText(), QStringLiteral("one\ntwo\nthree"));
}

}  // namespace
