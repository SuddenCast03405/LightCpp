// The one-way .dev -> CMakeLists.txt export.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "DevCppExport.hpp"

namespace Dev = LightCpp::Plugins::DevCpp;
namespace Project = LightCpp::Project;

namespace {

Project::DevCppProject sampleProject(const QString& dir)
{
    Project::DevCppProject project;
    project.filePath = QDir(dir).filePath(QStringLiteral("app.dev"));
    project.projectDir = dir;
    project.name = QStringLiteral("app");
    project.isCpp = true;
    project.type = 1;
    project.includeDirs = {QStringLiteral("include")};
    project.defines = {QStringLiteral("UNICODE")};
    project.compilerFlags = {QStringLiteral("-O2")};
    project.linkerFlags = {QStringLiteral("-luser32")};
    Project::DevCppUnit unit;
    unit.fileName = QDir(dir).filePath(QStringLiteral("main.cpp"));
    project.units.append(unit);
    return project;
}

}  // namespace

TEST(DevCppExport, EmitsAnExecutableWithTheProjectsSettings)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const Dev::CMakeExportResult result =
        Dev::devCppToCMake(sampleProject(dir.path()));
    EXPECT_NE(result.text.indexOf(QStringLiteral("add_executable(app)")), -1);
    EXPECT_NE(result.text.indexOf(QStringLiteral("main.cpp")), -1);
    EXPECT_NE(result.text.indexOf(QStringLiteral("UNICODE")), -1);
    EXPECT_NE(result.text.indexOf(QStringLiteral("-luser32")), -1);
}

TEST(DevCppExport, WritesCMakeListsOnlyWhenAllowed)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const Project::DevCppProject project = sampleProject(dir.path());
    const QString path =
        QDir(dir.path()).filePath(QStringLiteral("CMakeLists.txt"));
    QFile existing(path);
    ASSERT_TRUE(existing.open(QIODevice::WriteOnly));
    existing.write("keep me");
    existing.close();

    QString error;
    EXPECT_FALSE(Dev::writeDevCppCMakeLists(project, false, &error));
    EXPECT_FALSE(error.isEmpty());
    ASSERT_TRUE(Dev::writeDevCppCMakeLists(project, true, &error)) << error.toStdString();
    QFile written(path);
    ASSERT_TRUE(written.open(QIODevice::ReadOnly));
    EXPECT_TRUE(written.readAll().contains("add_executable"));
}
