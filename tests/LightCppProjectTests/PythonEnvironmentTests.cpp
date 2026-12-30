// Python environment discovery, package parsing and lint/format commands.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "PythonEnvironment.hpp"

namespace Py = LightCpp::Plugins::Python;

namespace {

QString makeVenv(const QString& root)
{
#ifdef Q_OS_WIN
    const QString path = QDir(root).filePath(QStringLiteral("Scripts/python.exe"));
#else
    const QString path = QDir(root).filePath(QStringLiteral("bin/python3"));
#endif
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    EXPECT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("#!/bin/sh\n");
    file.close();
    file.setPermissions(file.permissions() | QFileDevice::ExeOwner
                        | QFileDevice::ExeGroup);
    return path;
}

}  // namespace

TEST(PythonEnvironment, FindsDotVenvFirst)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    makeVenv(dir.filePath(QStringLiteral(".venv")));
    makeVenv(dir.filePath(QStringLiteral("venv")));
    const auto environments = Py::discoverEnvironments(dir.path());
    ASSERT_GE(environments.size(), 2);
    EXPECT_EQ(environments.first().kind, QStringLiteral("venv"));
    EXPECT_TRUE(environments.first().root.endsWith(QStringLiteral(".venv")));
    EXPECT_TRUE(environments.first().interpreter.contains(QStringLiteral("python")));
}

TEST(PythonEnvironment, PoetryAndUvProjectsAreReported)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    QFile poetry(dir.filePath(QStringLiteral("poetry.lock")));
    ASSERT_TRUE(poetry.open(QIODevice::WriteOnly));
    poetry.close();
    QFile uv(dir.filePath(QStringLiteral("uv.lock")));
    ASSERT_TRUE(uv.open(QIODevice::WriteOnly));
    uv.close();
    const auto environments = Py::discoverEnvironments(dir.path());
    QStringList kinds;
    for (const auto& environment : environments) {
        kinds.append(environment.kind);
    }
    EXPECT_TRUE(kinds.contains(QStringLiteral("poetry")));
    EXPECT_TRUE(kinds.contains(QStringLiteral("uv")));
}

TEST(PythonEnvironment, ParsesPipJsonAndCommands)
{
    const auto packages = Py::parsePackageList(
        R"([{"name":"requests","version":"2.32.0"},{"name":"pytest","version":"8.0"}])");
    ASSERT_EQ(packages.size(), 2);
    EXPECT_EQ(packages.first().name, QStringLiteral("requests"));
    EXPECT_EQ(packages.first().version, QStringLiteral("2.32.0"));

    Py::PythonEnvironment env;
    env.interpreter = QStringLiteral("/p/.venv/bin/python");
    env.manager = QStringLiteral("pip");
    EXPECT_EQ(Py::lintCommand(env, QStringLiteral("/p"), QStringLiteral("ruff")),
              (QStringList{QStringLiteral("ruff"), QStringLiteral("check"),
                           QStringLiteral(".")}));
    EXPECT_EQ(Py::formatCommand(env, QStringLiteral("/p"), QStringLiteral("black")),
              (QStringList{QStringLiteral("/p/.venv/bin/python"),
                           QStringLiteral("-m"), QStringLiteral("black"),
                           QStringLiteral(".")}));
}
