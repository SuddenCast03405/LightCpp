#include "LightCpp/App/ProjectScaffolding.hpp"

#include "LightCpp/App/ProjectWizard.hpp"

#include "CppTemplates.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>


using LightCpp::App::ProjectWizardResult;
using LightCpp::Plugin::ProjectTemplateDefinition;
using LightCpp::Plugin::ProjectTemplateFile;

namespace {

QString readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

}  // namespace

TEST(ProjectScaffoldingTests, ReplacesProjectNameInEveryTemplateFile)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());

    ProjectTemplateDefinition definition;
    definition.projectDescriptor = QStringLiteral("CMakeLists.txt");
    definition.files = {
        ProjectTemplateFile{QStringLiteral("CMakeLists.txt"),
                            QStringLiteral("project(${PROJECT_NAME})\n")},
        ProjectTemplateFile{QStringLiteral("src/main.cpp"),
                            QStringLiteral("// ${PROJECT_NAME}\n")}};

    QString error;
    const QString descriptor = LightCpp::App::writeProjectTemplate(
        temporary.path(), definition, QStringLiteral("My App"), &error);
    ASSERT_FALSE(descriptor.isEmpty()) << error.toStdString();
    EXPECT_EQ(readFile(descriptor), QStringLiteral("project(My_App)\n"));
    EXPECT_EQ(readFile(QDir(temporary.path()).filePath(QStringLiteral("src/main.cpp"))),
              QStringLiteral("// My_App\n"));
}

TEST(ProjectScaffoldingTests, GeneratesQtClassWithFormAndMain)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());

    ProjectWizardResult info;
    info.classWizard = true;
    info.className = QStringLiteral("MyWindow");
    info.baseClass = QStringLiteral("QWidget");
    info.headerFile = QStringLiteral("mywindow.h");
    info.sourceFile = QStringLiteral("mywindow.cpp");
    info.formFile = QStringLiteral("mywindow.ui");
    info.generateForm = true;

    QString error;
    ASSERT_TRUE(LightCpp::App::writeGeneratedQtClass(temporary.path(), info,
                                                     &error))
        << error.toStdString();

    const QString header =
        readFile(QDir(temporary.path()).filePath(QStringLiteral("mywindow.h")));
    EXPECT_TRUE(header.contains(QStringLiteral("class MyWindow : public QWidget")));
    EXPECT_TRUE(header.contains(QStringLiteral("Ui::MyWindow* ui")));
    const QString source =
        readFile(QDir(temporary.path()).filePath(QStringLiteral("mywindow.cpp")));
    EXPECT_TRUE(source.contains(QStringLiteral("ui->setupUi(this)")));
    const QString form =
        readFile(QDir(temporary.path()).filePath(QStringLiteral("mywindow.ui")));
    EXPECT_TRUE(form.contains(QStringLiteral("class=\"QWidget\" name=\"MyWindow\"")));
    const QString main =
        readFile(QDir(temporary.path()).filePath(QStringLiteral("main.cpp")));
    EXPECT_TRUE(main.contains(QStringLiteral("MyWindow window")));
}

TEST(ProjectScaffoldingTests, GeneratesQtClassWithoutForm)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());

    ProjectWizardResult info;
    info.classWizard = true;
    info.className = QStringLiteral("MyDialog");
    info.baseClass = QStringLiteral("QDialog");
    info.headerFile = QStringLiteral("mydialog.h");
    info.sourceFile = QStringLiteral("mydialog.cpp");
    info.generateForm = false;

    QString error;
    ASSERT_TRUE(LightCpp::App::writeGeneratedQtClass(temporary.path(), info,
                                                     &error))
        << error.toStdString();

    const QString header =
        readFile(QDir(temporary.path()).filePath(QStringLiteral("mydialog.h")));
    EXPECT_TRUE(header.contains(QStringLiteral("class MyDialog : public QDialog")));
    EXPECT_FALSE(header.contains(QStringLiteral("namespace Ui")));
    const QString source =
        readFile(QDir(temporary.path()).filePath(QStringLiteral("mydialog.cpp")));
    EXPECT_FALSE(source.contains(QStringLiteral("setupUi")));
}


namespace {

const LightCpp::Plugin::ProjectTemplateDefinition* cppTemplate(
    const QString& namePart)
{
    static const auto templates =
        LightCpp::Plugins::CppToolchain::cppTemplates();
    for (const auto& item : templates) {
        if (item.name.contains(namePart)) {
            return &item;
        }
    }
    return nullptr;
}

void configureWithCMake(const QString& sourceDir)
{
    const QString cmake = QStandardPaths::findExecutable(QStringLiteral("cmake"));
    const QString ninja = QStandardPaths::findExecutable(QStringLiteral("ninja"));
    if (cmake.isEmpty() || ninja.isEmpty()) {
        GTEST_SKIP() << "cmake/ninja are not installed";
    }
    const QString buildDir = QDir(sourceDir).filePath(QStringLiteral("build"));
    QProcess process;
    process.setWorkingDirectory(sourceDir);
    process.start(cmake, {QStringLiteral("-S"), sourceDir, QStringLiteral("-B"),
                          buildDir, QStringLiteral("-G"), QStringLiteral("Ninja")});
    ASSERT_TRUE(process.waitForFinished(60000));
    EXPECT_EQ(process.exitCode(), 0)
        << process.readAllStandardError().toStdString();
}

}  // namespace

TEST(ProjectScaffoldingTests, CppConsoleTemplateConfigures)
{
    const auto* definition = cppTemplate(QStringLiteral("控制台应用"));
    ASSERT_NE(definition, nullptr);
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QString error;
    ASSERT_FALSE(LightCpp::App::writeProjectTemplate(
                     temporary.path(), *definition, QStringLiteral("DemoApp"),
                     &error)
                     .isEmpty())
        << error.toStdString();
    configureWithCMake(temporary.path());
}

TEST(ProjectScaffoldingTests, CppQtTemplateConfiguresWithGeneratedClass)
{
    const auto* definition = cppTemplate(QStringLiteral("Qt Widgets"));
    ASSERT_NE(definition, nullptr);
    if (QStandardPaths::findExecutable(QStringLiteral("qmake6")).isEmpty()
        && QStandardPaths::findExecutable(QStringLiteral("qmake")).isEmpty()) {
        GTEST_SKIP() << "Qt is not installed";
    }
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QString error;
    ASSERT_FALSE(LightCpp::App::writeProjectTemplate(
                     temporary.path(), *definition, QStringLiteral("DemoQt"),
                     &error)
                     .isEmpty())
        << error.toStdString();

    ProjectWizardResult info;
    info.classWizard = true;
    info.className = QStringLiteral("MainWindow");
    info.baseClass = QStringLiteral("QMainWindow");
    info.headerFile = QStringLiteral("mainwindow.h");
    info.sourceFile = QStringLiteral("mainwindow.cpp");
    info.formFile = QStringLiteral("mainwindow.ui");
    info.generateForm = true;
    ASSERT_TRUE(LightCpp::App::writeGeneratedQtClass(temporary.path(), info,
                                                     &error))
        << error.toStdString();
    configureWithCMake(temporary.path());
}

TEST(ProjectScaffoldingTests, RejectsPathsThatEscapeTheProject)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QString error;

    ProjectTemplateDefinition fileEscape;
    fileEscape.files = {ProjectTemplateFile{QStringLiteral("../escape.txt"),
                                            QStringLiteral("x")}};
    EXPECT_TRUE(LightCpp::App::writeProjectTemplate(
                    temporary.path(), fileEscape, QStringLiteral("Demo"), &error)
                    .isEmpty());

    error.clear();
    ProjectTemplateDefinition descriptorEscape;
    descriptorEscape.projectDescriptor = QStringLiteral("../CMakeLists.txt");
    EXPECT_TRUE(LightCpp::App::writeProjectTemplate(
                    temporary.path(), descriptorEscape, QStringLiteral("Demo"),
                    &error)
                    .isEmpty());
}

// "Empty project" means an openable CMake project with no sources, not a
// folder with no project file. The description must say so: it used to claim
// no starting files while the template still wrote CMakeLists.txt.
TEST(ProjectScaffoldingTests, CppEmptyTemplateHasAProjectFileButNoSources)
{
    const auto* definition = cppTemplate(QStringLiteral("空项目"));
    ASSERT_NE(definition, nullptr);
    ASSERT_EQ(definition->files.size(), 1);
    EXPECT_EQ(definition->files.first().relativePath,
              QStringLiteral("CMakeLists.txt"));
    EXPECT_EQ(definition->projectDescriptor, QStringLiteral("CMakeLists.txt"));
    EXPECT_TRUE(definition->description.contains(QStringLiteral("不提供源文件")));
    EXPECT_FALSE(definition->description.contains(QStringLiteral("不提供基础文件")));
    EXPECT_FALSE(definition->description.contains(QStringLiteral("Windows")));

    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QString error;
    const QString result = LightCpp::App::writeProjectTemplate(
        temporary.path(), *definition, QStringLiteral("EmptyApp"), &error);
    EXPECT_EQ(result, QDir(temporary.path()).filePath(QStringLiteral("CMakeLists.txt")));
    EXPECT_TRUE(error.isEmpty());
    EXPECT_TRUE(QFileInfo::exists(result));
    EXPECT_FALSE(QFileInfo::exists(
        QDir(temporary.path()).filePath(QStringLiteral("src/main.cpp"))));
    EXPECT_FALSE(QFileInfo::exists(
        QDir(temporary.path()).filePath(QStringLiteral("main.cpp"))));
}

// G5: "Add as a subproject" has to change something real. The parent's
// CMakeLists.txt gains one relative add_subdirectory() line, the edit is
// idempotent, and removeSubproject() takes exactly that line back out.
TEST(ProjectScaffoldingTests, AddSubprojectRegistersInTheParentCMakeLists)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    const QString parent = temporary.path();
    const QString parentCmake = QDir(parent).filePath(QStringLiteral("CMakeLists.txt"));
    {
        QFile file(parentCmake);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("cmake_minimum_required(VERSION 3.20)\nproject(Parent)\n");
    }
    const QString child = QDir(parent).filePath(QStringLiteral("sub/child"));
    ASSERT_TRUE(QDir().mkpath(child));
    {
        QFile file(QDir(child).filePath(QStringLiteral("CMakeLists.txt")));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("project(Child)\n");
    }

    QString error;
    ASSERT_TRUE(LightCpp::App::addSubproject(parent, child, &error))
        << error.toStdString();
    QString text = readFile(parentCmake);
    EXPECT_TRUE(text.contains(QStringLiteral("add_subdirectory(sub/child)")));

    // Registering twice must not add a second identical line.
    ASSERT_TRUE(LightCpp::App::addSubproject(parent, child, &error))
        << error.toStdString();
    text = readFile(parentCmake);
    EXPECT_EQ(text.count(QStringLiteral("add_subdirectory(sub/child)")), 1);

    ASSERT_TRUE(LightCpp::App::removeSubproject(parent, child, &error))
        << error.toStdString();
    text = readFile(parentCmake);
    EXPECT_FALSE(text.contains(QStringLiteral("add_subdirectory(sub/child)")));
    EXPECT_TRUE(text.contains(QStringLiteral("project(Parent)")));
}

TEST(ProjectScaffoldingTests, AddSubprojectRejectsOutsideOrNonCMakeParents)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    const QString parent = temporary.path();

    // The child is not under the parent: there is no relative CMake path.
    QTemporaryDir outside;
    ASSERT_TRUE(outside.isValid());
    QString error;
    EXPECT_FALSE(LightCpp::App::addSubproject(parent, outside.path(), &error));
    EXPECT_FALSE(error.isEmpty());

    // The parent has no CMakeLists.txt: say so instead of writing nothing.
    const QString child = QDir(parent).filePath(QStringLiteral("child"));
    ASSERT_TRUE(QDir().mkpath(child));
    error.clear();
    EXPECT_FALSE(LightCpp::App::addSubproject(parent, child, &error));
    EXPECT_FALSE(error.isEmpty());
}
