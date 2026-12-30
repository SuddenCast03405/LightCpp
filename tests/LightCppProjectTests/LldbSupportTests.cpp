// lldb-dap launch JSON and symbol-file discovery.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>

#include "LldbSupport.hpp"

namespace Lldb = LightCpp::Plugin::Lldb;

TEST(LldbSupport, LaunchRequestBecomesDapArguments)
{
    Lldb::LldbLaunchRequest request;
    request.program = QStringLiteral("/tmp/app");
    request.arguments = {QStringLiteral("--flag")};
    request.workingDirectory = QStringLiteral("/tmp");
    request.stopOnEntry = true;
    request.initCommands = Lldb::pythonFormatterCommands(
        QStringLiteral("/tmp/pretty.py"));
    const QJsonObject arguments = Lldb::toDapArguments(request);
    EXPECT_EQ(arguments.value(QStringLiteral("request")).toString(),
              QStringLiteral("launch"));
    EXPECT_EQ(arguments.value(QStringLiteral("program")).toString(),
              QStringLiteral("/tmp/app"));
    EXPECT_TRUE(arguments.value(QStringLiteral("stopOnEntry")).toBool());
    EXPECT_EQ(arguments.value(QStringLiteral("args")).toArray().size(), 1);
    EXPECT_EQ(arguments.value(QStringLiteral("initCommands")).toArray().size(), 1);
}

TEST(LldbSupport, RemoteAndAttachUseAttachRequest)
{
    Lldb::LldbLaunchRequest remote;
    remote.remoteHostPort = QStringLiteral("localhost:1234");
    const QJsonObject remoteArguments = Lldb::toDapArguments(remote);
    EXPECT_EQ(remoteArguments.value(QStringLiteral("request")).toString(),
              QStringLiteral("attach"));
    EXPECT_EQ(remoteArguments.value(QStringLiteral("connect"))
                  .toObject()
                  .value(QStringLiteral("port"))
                  .toInt(),
              1234);

    Lldb::LldbLaunchRequest attach;
    attach.attachPid = 4242;
    const QJsonObject attachArguments = Lldb::toDapArguments(attach);
    EXPECT_EQ(attachArguments.value(QStringLiteral("pid")).toInt(), 4242);
}

TEST(LldbSupport, FindsDsymAndDebugCompanions)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString binary = dir.filePath(QStringLiteral("app"));
    QFile file(binary);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.close();
    QDir(dir.path()).mkpath(QStringLiteral("app.dSYM"));
    QFile debug(binary + QStringLiteral(".debug"));
    ASSERT_TRUE(debug.open(QIODevice::WriteOnly));
    debug.close();
    const QStringList symbols = Lldb::symbolFilesFor(binary);
    EXPECT_TRUE(symbols.contains(dir.filePath(QStringLiteral("app.dSYM"))));
    EXPECT_TRUE(symbols.contains(binary + QStringLiteral(".debug")));
}
