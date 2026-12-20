// CodeEditor bracket pairing / dedent regressions.
//
// The suite owns the QApplication (see CodeFormatterTests.cpp main()).

#include "LightCpp/App/CodeEditor.hpp"

#include <gtest/gtest.h>

#include <QApplication>
#include <QKeyEvent>
#include <QTextBlock>
#include <QTextCursor>

namespace {

void typeText(CodeEditor& editor, const QString& text)
{
    int key = 0;
    if (text == QStringLiteral("}")) {
        key = Qt::Key_BraceRight;
    } else if (text == QStringLiteral("{")) {
        key = Qt::Key_BraceLeft;
    }
    QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier, text);
    QApplication::sendEvent(&editor, &event);
}

void pressEnter(CodeEditor& editor)
{
    QKeyEvent event(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier,
                    QStringLiteral("\r"));
    QApplication::sendEvent(&editor, &event);
}

void placeCaretAtEndOfLine(CodeEditor& editor, int line)
{
    const QTextBlock block = editor.document()->findBlockByNumber(line);
    ASSERT_TRUE(block.isValid());
    QTextCursor cursor(editor.document());
    cursor.setPosition(block.position() + block.length() - 1);
    editor.setTextCursor(cursor);
}

}  // namespace

TEST(CodeEditorTests, CloseBraceOnIndentedBlankLineKeepsNextLineBrace)
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
              nullptr);
    CodeEditor editor;
    editor.loadUtf8("void f()\n{\n    if (x) {\n"
                    "            \n"
                    "    }\n}\n");
    // Caret at the end of the 12-space blank line.
    placeCaretAtEndOfLine(editor, 3);
    typeText(editor, QStringLiteral("}"));

    // 12 spaces -> 8 spaces + `}`; the sibling `}` on the next line and the
    // line count are untouched.
    EXPECT_EQ(editor.toPlainText(),
              QStringLiteral("void f()\n{\n    if (x) {\n"
                             "        }\n"
                             "    }\n}\n"));
}

TEST(CodeEditorTests, CloseBraceReplacesSelectionNormally)
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
              nullptr);
    CodeEditor editor;
    editor.loadUtf8("int main()\n{\n    //TODO\n    return 0;\n}\n");
    const QTextBlock block = editor.document()->findBlockByNumber(2);
    QTextCursor cursor(editor.document());
    const int start = block.position() + block.text().indexOf(QStringLiteral("//TODO"));
    cursor.setPosition(start);
    cursor.setPosition(start + 6, QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
    typeText(editor, QStringLiteral("}"));

    EXPECT_EQ(editor.toPlainText(),
              QStringLiteral("int main()\n{\n    }\n    return 0;\n}\n"));
}

TEST(CodeEditorTests, AutoPairEnterThenCloseBraceMergesTopLevel)
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
              nullptr);
    CodeEditor editor;
    editor.loadUtf8(QByteArray());
    typeText(editor, QStringLiteral("{"));
    ASSERT_EQ(editor.toPlainText(), QStringLiteral("{}"));
    pressEnter(editor);
    ASSERT_EQ(editor.toPlainText(), QStringLiteral("{\n\t\n}"));
    typeText(editor, QStringLiteral("}"));

    EXPECT_EQ(editor.toPlainText(), QStringLiteral("{\n}"));
}

TEST(CodeEditorTests, AutoPairEnterThenCloseBraceKeepsNestedIndent)
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
              nullptr);
    CodeEditor editor;
    editor.loadUtf8("    if (x) ");
    placeCaretAtEndOfLine(editor, 0);
    typeText(editor, QStringLiteral("{"));
    ASSERT_EQ(editor.toPlainText(), QStringLiteral("    if (x) {}"));
    pressEnter(editor);
    ASSERT_EQ(editor.toPlainText(),
              QStringLiteral("    if (x) {\n    \t\n    }"));
    typeText(editor, QStringLiteral("}"));

    // The closer keeps the parent (four-space) indentation, not column 0.
    EXPECT_EQ(editor.toPlainText(),
              QStringLiteral("    if (x) {\n    }"));
}

TEST(CodeEditorTests, CloseBraceLeavesNextLineElseBraceAlone)
{
    ASSERT_NE(qobject_cast<QApplication*>(QCoreApplication::instance()),
              nullptr);
    CodeEditor editor;
    editor.loadUtf8("    if (a) {\n"
                    "        \n"
                    "    } else {\n"
                    "    }\n");
    placeCaretAtEndOfLine(editor, 1);
    typeText(editor, QStringLiteral("}"));

    EXPECT_EQ(editor.toPlainText(),
              QStringLiteral("    if (a) {\n"
                             "    }\n"
                             "    } else {\n"
                             "    }\n"));
}
