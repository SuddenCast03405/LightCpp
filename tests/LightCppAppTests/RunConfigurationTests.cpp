// RunConfigurationTests — the per-project run settings store and dialog.
// Widgets only (the suite has a QApplication); no project is built or run.

#include "LightCpp/App/RunConfiguration.hpp"

#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using LightCpp::App::ProjectRunConfiguration;
using LightCpp::App::RunConfigurationDialog;
using LightCpp::App::RunConfigurationStore;

TEST(RunConfigurationTests, StoreRoundTripsPerProject)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString store = temp.filePath(QStringLiteral("config/run-config.json"));
    const QString projectA = temp.filePath(QStringLiteral("a/CMakeLists.txt"));
    const QString projectB = temp.filePath(QStringLiteral("b/CMakeLists.txt"));

    ProjectRunConfiguration a;
    a.arguments = {QStringLiteral("--verbose"), QStringLiteral("two words")};
    a.workingDirectory = QStringLiteral("data");
    a.environment = {QStringLiteral("MODE=test"), QStringLiteral("EMPTY=")};
    QString error;
    ASSERT_TRUE(RunConfigurationStore::saveForProject(projectA, a, &error,
                                                      store))
        << error.toStdString();

    const ProjectRunConfiguration loadedA =
        RunConfigurationStore::loadForProject(projectA, store);
    EXPECT_EQ(loadedA.arguments, a.arguments);
    EXPECT_EQ(loadedA.workingDirectory, a.workingDirectory);
    EXPECT_EQ(loadedA.environment, a.environment);

    // Another project has no settings, and an empty configuration removes
    // the entry rather than storing an empty object.
    EXPECT_TRUE(RunConfigurationStore::loadForProject(projectB, store).isEmpty());
    ASSERT_TRUE(RunConfigurationStore::saveForProject(
        projectA, ProjectRunConfiguration{}, &error, store))
        << error.toStdString();
    EXPECT_TRUE(RunConfigurationStore::loadForProject(projectA, store).isEmpty());

    // Missing and corrupt files are empty, never an error.
    EXPECT_TRUE(RunConfigurationStore::loadFromFile(
                    temp.filePath(QStringLiteral("missing.json")))
                    .isEmpty());
}

TEST(RunConfigurationTests, DialogParsesLinesAndFiltersInvalidEnvironment)
{
    ProjectRunConfiguration initial;
    initial.arguments = {QStringLiteral("--flag")};
    initial.workingDirectory = QStringLiteral("build");
    initial.environment = {QStringLiteral("A=1")};

    RunConfigurationDialog dialog(initial, QStringLiteral("/tmp"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Run Configuration"));

    auto* args = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("runConfigArguments"));
    auto* dir = dialog.findChild<QLineEdit*>(
        QStringLiteral("runConfigWorkingDirectory"));
    auto* env = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("runConfigEnvironment"));
    ASSERT_NE(args, nullptr);
    ASSERT_NE(dir, nullptr);
    ASSERT_NE(env, nullptr);

    args->setPlainText(QStringLiteral(" one \n\n two words \n"));
    dir->setText(QStringLiteral("  out/dir  "));
    env->setPlainText(QStringLiteral("A=1\n\nNO_EQUALS\n=novalue\nB=two=parts\n"));

    const ProjectRunConfiguration config = dialog.configuration();
    EXPECT_EQ(config.arguments,
              (QStringList{QStringLiteral("one"), QStringLiteral("two words")}));
    EXPECT_EQ(config.workingDirectory, QStringLiteral("out/dir"));
    EXPECT_EQ(config.environment,
              (QStringList{QStringLiteral("A=1"), QStringLiteral("B=two=parts")}));
}
