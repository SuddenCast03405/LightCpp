// LightCppUiTests — 需要 Qt Widgets 的单元测试（offscreen）。
//
// gtest_main 不会创建 QApplication，而 QWidget 没有它就构造不出来，
// 所以这里自带 main。平台插件固定为 offscreen：CI 与无显示环境都能跑。

#include <QApplication>
#include <QByteArray>
#include <gtest/gtest.h>

int main(int argc, char** argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    }
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
