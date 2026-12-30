// Cross-platform solution parsing, property sheets, packages and CMake export.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "MsvcMigration.hpp"

namespace Msvc = LightCpp::Plugins::Msvc;

namespace {

void writeFile(const QString& path, const QByteArray& contents)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

}  // namespace

TEST(MsvcMigration, SolutionListsProjectsAndDependencies)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("app.sln"));
    writeFile(path,
              "Microsoft Visual Studio Solution File, Format Version 12.00\n"
              "Project(\"{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}\") = \"app\", \"app\\app.vcxproj\", \"{11111111-1111-1111-1111-111111111111}\"\n"
              "EndProject\n"
              "Project(\"{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}\") = \"lib\", \"lib\\lib.vcxproj\", \"{22222222-2222-2222-2222-222222222222}\"\n"
              "\tProjectSection(ProjectDependencies) = postProject\n"
              "\t\t{11111111-1111-1111-1111-111111111111} = {11111111-1111-1111-1111-111111111111}\n"
              "\tEndProjectSection\n"
              "EndProject\n"
              "Project(\"{2150E333-8FDC-42A3-9474-1A3956D46DE8}\") = \"folder\", \"folder\", \"{33333333-3333-3333-3333-333333333333}\"\n"
              "EndProject\n");
    const Msvc::MsvcSolution solution = Msvc::readSolution(path);
    ASSERT_EQ(solution.projects.size(), 3);
    EXPECT_EQ(solution.startupProject, QStringLiteral("app"));
    const Msvc::MsvcSolutionProject* lib =
        solution.projectByName(QStringLiteral("lib"));
    ASSERT_NE(lib, nullptr);
    ASSERT_EQ(lib->dependencies.size(), 1);
    EXPECT_TRUE(solution.projects.at(2).isFolder());
}

TEST(MsvcMigration, PropertySheetsAreFollowedRecursively)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("common.props")),
              "<Project><Import Project=\"extra.props\" /></Project>");
    writeFile(dir.filePath(QStringLiteral("extra.props")), "<Project/>");
    const QString project = dir.filePath(QStringLiteral("app.vcxproj"));
    writeFile(project,
              "<Project><Import Project=\"common.props\" />"
              "<Import Project=\"$(VCTargetsPath)\\\\Microsoft.Cpp.props\" />"
              "</Project>");
    const QStringList chain = Msvc::propertySheetChain(project);
    ASSERT_EQ(chain.size(), 2);
    EXPECT_EQ(chain.at(0), QDir(dir.path()).filePath(QStringLiteral("common.props")));
    EXPECT_EQ(chain.at(1), QDir(dir.path()).filePath(QStringLiteral("extra.props")));
}

TEST(MsvcMigration, PackagesComeFromNuGetAndVcpkg)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    writeFile(dir.filePath(QStringLiteral("packages.config")),
              "<packages><package id=\"fmt\" version=\"10.0.0\" /></packages>");
    writeFile(dir.filePath(QStringLiteral("vcpkg.json")),
              R"({"dependencies":["zlib",{"name":"openssl","version>=":"3.0"}]})");
    const QString project = dir.filePath(QStringLiteral("app.vcxproj"));
    writeFile(project,
              "<Project><ItemGroup><PackageReference Include=\"gtest\" Version=\"1.14\" />"
              "</ItemGroup></Project>");
    const QList<Msvc::MsvcPackage> packages = Msvc::packagesFor(project);
    QStringList ids;
    for (const Msvc::MsvcPackage& package : packages) {
        ids.append(package.id);
    }
    EXPECT_TRUE(ids.contains(QStringLiteral("fmt")));
    EXPECT_TRUE(ids.contains(QStringLiteral("gtest")));
    EXPECT_TRUE(ids.contains(QStringLiteral("zlib")));
    EXPECT_TRUE(ids.contains(QStringLiteral("openssl")));
}
