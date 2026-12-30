// Qt kit discovery helpers, generated-file inputs and .qrc contents.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "QtSupport.hpp"

namespace QPlug = LightCpp::Plugins::Qt;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(QtSupport, GeneratedInputsFollowTheProFile)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("mainwindow.h")),
              "class MainWindow { Q_OBJECT };\n");
    writeFile(dir.filePath(QStringLiteral("plain.h")), "class Plain {};\n");
    writeFile(dir.filePath(QStringLiteral("mainwindow.ui")), "<ui/>");
    writeFile(dir.filePath(QStringLiteral("app.qrc")), "<RCC/>");
    const QString pro = dir.filePath(QStringLiteral("app.pro"));
    writeFile(pro,
              "QT += widgets\n"
              "HEADERS += mainwindow.h plain.h\n"
              "FORMS += mainwindow.ui\n"
              "RESOURCES += app.qrc\n");
    const auto inputs = QPlug::generatedInputs(pro);
    ASSERT_EQ(inputs.size(), 3);
    EXPECT_EQ(inputs.at(0).tool, QStringLiteral("uic"));
    EXPECT_EQ(inputs.at(0).output, QStringLiteral("ui_mainwindow.h"));
    EXPECT_EQ(inputs.at(1).tool, QStringLiteral("rcc"));
    EXPECT_EQ(inputs.at(2).tool, QStringLiteral("moc"));
    EXPECT_TRUE(inputs.at(2).source.endsWith(QStringLiteral("mainwindow.h")));
}

TEST(QtSupport, ReadsQrcResourcesWithPrefixAndAlias)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString qrc = dir.filePath(QStringLiteral("app.qrc"));
    writeFile(qrc,
              "<RCC><qresource prefix=\"/icons\">"
              "<file alias=\"app.png\">images/app.png</file>"
              "</qresource></RCC>");
    const auto resources = QPlug::readQrc(qrc);
    ASSERT_EQ(resources.size(), 1);
    EXPECT_EQ(resources.first().prefix, QStringLiteral("/icons"));
    EXPECT_EQ(resources.first().alias, QStringLiteral("app.png"));
    EXPECT_EQ(resources.first().file, QStringLiteral("images/app.png"));
}

TEST(QtSupport, KitForQmakeUsesTheSiblingTools)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString bin = dir.filePath(QStringLiteral("Qt/6.8.2/gcc_64/bin"));
    QDir().mkpath(bin);
    for (const QString& name : {QStringLiteral("qmake"), QStringLiteral("moc"),
                                QStringLiteral("uic"), QStringLiteral("rcc")}) {
        const QString path = QDir(bin).filePath(name);
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("#!/bin/sh\n");
        file.close();
        file.setPermissions(file.permissions() | QFileDevice::ExeOwner);
    }
    const QPlug::QtKit kit = QPlug::kitForQmake(QDir(bin).filePath(QStringLiteral("qmake")));
    EXPECT_EQ(kit.version, QStringLiteral("6.8.2"));
    EXPECT_TRUE(kit.moc.endsWith(QStringLiteral("moc")));
    EXPECT_TRUE(kit.uic.endsWith(QStringLiteral("uic")));
    EXPECT_TRUE(kit.rcc.endsWith(QStringLiteral("rcc")));
}
