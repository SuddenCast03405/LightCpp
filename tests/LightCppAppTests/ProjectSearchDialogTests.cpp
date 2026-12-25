// ProjectSearchDialogTests — result layout and file grouping.
//
// The "Line" column must stay as narrow as the line numbers it contains: a
// file group with a long path spans both columns instead of widening it.

#include "LightCpp/App/ProjectSearchDialog.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>

namespace {

bool writeFile(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(contents) == contents.size();
}

}  // namespace

TEST(ProjectSearchDialogTests, FileGroupsSpanBothColumns)
{
    const QString relative =
        QStringLiteral("a-long-directory-name-for-the-search-column/"
                       "another-deeply-nested-directory/library.cpp");
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    ASSERT_TRUE(QDir(temporary.path())
                    .mkpath(QStringLiteral("a-long-directory-name-for-the-"
                                           "search-column/another-deeply-"
                                           "nested-directory")));
    ASSERT_TRUE(writeFile(QDir(temporary.path()).filePath(relative),
                          "int needle = 1;\n"
                          "int other = 2;\n"
                          "int needle2 = 3;\n"));

    ProjectSearchDialog dialog(temporary.path());
    auto* pattern = dialog.findChild<QLineEdit*>(
        QStringLiteral("projectSearchPattern"));
    auto* run = dialog.findChild<QPushButton*>(
        QStringLiteral("projectSearchRun"));
    auto* results = dialog.findChild<QTreeWidget*>(
        QStringLiteral("projectSearchResults"));
    auto* expand = dialog.findChild<QPushButton*>(
        QStringLiteral("projectSearchExpandAll"));
    auto* collapse = dialog.findChild<QPushButton*>(
        QStringLiteral("projectSearchCollapseAll"));
    ASSERT_NE(pattern, nullptr);
    ASSERT_NE(run, nullptr);
    ASSERT_NE(results, nullptr);
    ASSERT_NE(expand, nullptr);
    ASSERT_NE(collapse, nullptr);

    pattern->setText(QStringLiteral("needle"));
    run->click();
    QElapsedTimer timer;
    timer.start();
    while (results->topLevelItemCount() == 0 && timer.elapsed() < 5000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    }
    ASSERT_EQ(results->topLevelItemCount(), 1);

    QTreeWidgetItem* fileItem = results->topLevelItem(0);
    ASSERT_NE(fileItem, nullptr);
    EXPECT_TRUE(fileItem->isFirstColumnSpanned());
    EXPECT_EQ(fileItem->text(0),
              QStringLiteral("%1 (2)").arg(
                  QDir::toNativeSeparators(relative)));
    EXPECT_EQ(fileItem->childCount(), 2);
    // Both hit rows put the line number in column 0, never the path.
    EXPECT_EQ(fileItem->child(0)->text(0), QStringLiteral("1"));
    EXPECT_EQ(fileItem->child(1)->text(0), QStringLiteral("3"));
    EXPECT_EQ(results->header()->sectionResizeMode(0),
              QHeaderView::ResizeToContents);
    EXPECT_EQ(results->header()->sectionResizeMode(1),
              QHeaderView::Stretch);

    // The spanned path must not feed the "Line" column's width hint.
    dialog.show();
    QCoreApplication::processEvents();
    EXPECT_LT(results->columnWidth(0), 160);
    EXPECT_GT(results->columnWidth(1), results->columnWidth(0));

    expand->click();
    EXPECT_TRUE(fileItem->isExpanded());
    collapse->click();
    EXPECT_FALSE(fileItem->isExpanded());
}
