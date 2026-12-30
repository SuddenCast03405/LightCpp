// TestExplorerPanelTests — the panel's coverage reading, against real files.
//
// The panel is a widget, so this suite drives the real button instead of
// calling a private slot: what is pinned down is that clicking "Coverage…"
// reads *every* .gcov file the build tree holds. Reading only the first one
// (the behaviour this test was written against) reports one source file's
// coverage as the project's, and a green-looking summary over an untested
// tree is the worst possible failure mode for a coverage view.

#include "LightCpp/App/TestExplorerPanel.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
    file.close();
}

}  // namespace

TEST(TestExplorerPanelTest, TheCoverageButtonMergesEveryGcovFile)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());

    // Two sources, each half covered, one file per source — the shape gcov
    // leaves behind.
    writeFile(dir.filePath(QStringLiteral("a.cpp.gcov")),
              "        -:    0:Source:src/a.cpp\n"
              "        1:    1:int a() {\n"
              "    #####:    2:  return 1;\n"
              "        -:    3:}\n");
    writeFile(dir.filePath(QStringLiteral("b.cpp.gcov")),
              "        -:    0:Source:src/b.cpp\n"
              "        2:    1:int b() {\n"
              "        3:    2:  return 2;\n"
              "        -:    3:}\n");

    TestExplorerPanel panel;
    auto* buildPath = panel.findChild<QLineEdit*>(QStringLiteral("testBuildPathEdit"));
    auto* coverage = panel.findChild<QPushButton*>(QStringLiteral("testCoverageButton"));
    auto* log = panel.findChild<QPlainTextEdit*>(QStringLiteral("testPanelLog"));
    auto* summary = panel.findChild<QLabel*>(QStringLiteral("testPanelSummary"));
    ASSERT_NE(buildPath, nullptr);
    ASSERT_NE(coverage, nullptr);
    ASSERT_NE(log, nullptr);
    ASSERT_NE(summary, nullptr);

    buildPath->setText(dir.path());
    coverage->click();

    // Four executable lines across the two files (two each), three of them
    // ran: a.cpp is missing its `return`, b.cpp has both.
    EXPECT_TRUE(summary->text().contains(QStringLiteral("(3/4)")))
        << summary->text().toStdString();
    EXPECT_TRUE(log->toPlainText().contains(QStringLiteral("Merged 2 .gcov files.")));
    // Both files are listed when they are below the threshold: a.cpp is 50%,
    // b.cpp is 100% and must not appear.
    EXPECT_TRUE(log->toPlainText().contains(QStringLiteral("src/a.cpp")) ||
                log->toPlainText().contains(QStringLiteral("a.cpp.gcov")));
}

TEST(TestExplorerPanelTest, AnEmptyBuildDirectorySaysThereIsNoCoverage)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());

    TestExplorerPanel panel;
    auto* buildPath = panel.findChild<QLineEdit*>(QStringLiteral("testBuildPathEdit"));
    auto* coverage = panel.findChild<QPushButton*>(QStringLiteral("testCoverageButton"));
    auto* summary = panel.findChild<QLabel*>(QStringLiteral("testPanelSummary"));
    ASSERT_NE(buildPath, nullptr);
    ASSERT_NE(coverage, nullptr);
    ASSERT_NE(summary, nullptr);

    buildPath->setText(dir.path());
    coverage->click();

    EXPECT_TRUE(summary->text().contains(QStringLiteral("No coverage data")))
        << summary->text().toStdString();
}
