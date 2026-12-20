#include "LightCpp/App/GitInitWizard.hpp"

#include <gtest/gtest.h>

#include <QCheckBox>
#include <QDir>
#include <QLineEdit>
#include <QRadioButton>
#include <QTemporaryDir>

using LightCpp::App::GitInitResult;
using LightCpp::App::GitInitWizard;

TEST(GitInitWizardTests, CollectsLocalInitOptions)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());

    GitInitWizard wizard(temporary.path());
    auto* directory =
        wizard.findChild<QLineEdit*>(QStringLiteral("gitWizardDirectory"));
    ASSERT_NE(directory, nullptr);
    EXPECT_EQ(QDir(directory->text()).absolutePath(),
              QDir(temporary.path()).absolutePath());

    wizard.next();  // directory -> mode
    wizard.next();  // mode -> options
    auto* branch =
        wizard.findChild<QLineEdit*>(QStringLiteral("gitWizardBranch"));
    ASSERT_NE(branch, nullptr);
    branch->setText(QStringLiteral("main"));
    auto* commit = wizard.findChild<QCheckBox*>(
        QStringLiteral("gitWizardInitialCommit"));
    ASSERT_NE(commit, nullptr);
    commit->setChecked(true);
    wizard.next();  // options -> summary

    const GitInitResult result = wizard.result();
    EXPECT_EQ(result.mode, GitInitResult::Mode::InitLocal);
    EXPECT_EQ(QDir(result.directory).absolutePath(),
              QDir(temporary.path()).absolutePath());
    EXPECT_EQ(result.branch, QStringLiteral("main"));
    EXPECT_TRUE(result.initialCommit);
    EXPECT_TRUE(result.createReadme);
    EXPECT_TRUE(result.createGitignore);
}

TEST(GitInitWizardTests, CollectsCloneOptionsAndRemoteUrl)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    const QString target = QDir(temporary.path()).filePath(QStringLiteral("clone"));

    GitInitWizard wizard(temporary.path());
    auto* directory =
        wizard.findChild<QLineEdit*>(QStringLiteral("gitWizardDirectory"));
    ASSERT_NE(directory, nullptr);
    directory->setText(target);
    wizard.next();  // directory -> mode

    auto* clone = wizard.findChild<QRadioButton*>(
        QStringLiteral("gitWizardCloneMode"));
    ASSERT_NE(clone, nullptr);
    clone->setChecked(true);
    wizard.next();  // mode -> options

    auto* url = wizard.findChild<QLineEdit*>(
        QStringLiteral("gitWizardRemoteUrl"));
    auto* branch =
        wizard.findChild<QLineEdit*>(QStringLiteral("gitWizardBranch"));
    ASSERT_NE(url, nullptr);
    ASSERT_NE(branch, nullptr);
    EXPECT_TRUE(url->isEnabled());
    url->setText(QStringLiteral("https://example.com/repository.git"));
    branch->setText(QStringLiteral("develop"));
    wizard.next();  // options -> summary

    const GitInitResult result = wizard.result();
    EXPECT_EQ(result.mode, GitInitResult::Mode::CloneRemote);
    EXPECT_EQ(QDir(result.directory).absolutePath(), QDir(target).absolutePath());
    EXPECT_EQ(result.remoteUrl,
              QStringLiteral("https://example.com/repository.git"));
    EXPECT_EQ(result.branch, QStringLiteral("develop"));
}
