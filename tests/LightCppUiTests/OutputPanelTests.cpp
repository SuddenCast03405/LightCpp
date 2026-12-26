// OutputPanelTests — plugin-created output channels keep their own buffer and
// behave like the built-in ones (clear, show).

#include "LightCpp/App/OutputPanel.hpp"

#include <gtest/gtest.h>

#include <QComboBox>
#include <QPlainTextEdit>
#include <QStackedWidget>

TEST(OutputPanel, PluginChannelsAppearOnceAndKeepTheirOwnBuffer)
{
    OutputPanel panel;
    auto* combo = panel.findChild<QComboBox*>();
    auto* stack = panel.findChild<QStackedWidget*>();
    ASSERT_NE(combo, nullptr);
    ASSERT_NE(stack, nullptr);
    const int fixedCount = combo->count();

    panel.appendPluginChannel(QStringLiteral("OJ"), QStringLiteral("case 1: OK"));
    panel.appendPluginChannel(QStringLiteral("OJ"), QStringLiteral("case 2: WA"));
    // One drop-down entry per title, not one per line.
    ASSERT_EQ(combo->count(), fixedCount + 1);

    const int index = combo->findText(QStringLiteral("OJ"));
    ASSERT_GE(index, 0);
    combo->setCurrentIndex(index);
    EXPECT_EQ(stack->currentIndex(), index);
    auto* log = qobject_cast<QPlainTextEdit*>(stack->currentWidget());
    ASSERT_NE(log, nullptr);
    EXPECT_EQ(log->toPlainText(),
              QStringLiteral("case 1: OK\ncase 2: WA"));

    panel.clearPluginChannel(QStringLiteral("OJ"));
    EXPECT_TRUE(log->toPlainText().isEmpty());

    // A second plugin gets its own channel rather than sharing that buffer.
    panel.appendPluginChannel(QStringLiteral("Judge"), QStringLiteral("ready"));
    EXPECT_EQ(combo->count(), fixedCount + 2);
}

TEST(OutputPanel, ClearOutputClearsThePluginChannelOnScreen)
{
    OutputPanel panel;
    panel.appendPluginChannel(QStringLiteral("OJ"), QStringLiteral("x"));
    auto* combo = panel.findChild<QComboBox*>();
    ASSERT_NE(combo, nullptr);
    const int index = combo->findText(QStringLiteral("OJ"));
    ASSERT_GE(index, 0);
    combo->setCurrentIndex(index);

    panel.clearOutput();

    auto* stack = panel.findChild<QStackedWidget*>();
    ASSERT_NE(stack, nullptr);
    auto* log = qobject_cast<QPlainTextEdit*>(stack->currentWidget());
    ASSERT_NE(log, nullptr);
    EXPECT_TRUE(log->toPlainText().isEmpty());
}

TEST(OutputPanel, ExposesStandardizedSurfaceObjectNames)
{
    OutputPanel panel;
    EXPECT_EQ(panel.objectName(), QStringLiteral("outputPanel"));
    EXPECT_NE(panel.findChild<QPlainTextEdit*>(QStringLiteral("outputText")),
              nullptr);
    panel.setSurfaceConfiguration(true, QColor(20, 24, 32), QString(), 0.75);
}
