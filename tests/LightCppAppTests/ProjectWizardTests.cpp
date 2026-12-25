#include "LightCpp/App/ProjectWizard.hpp"

#include <gtest/gtest.h>

#include <QComboBox>
#include <QDir>
#include <QLineEdit>
#include <QListWidget>
#include <QTemporaryDir>
#include <QTreeWidget>

using LightCpp::App::ProjectWizard;
using LightCpp::App::ProjectWizardKit;
using LightCpp::App::ProjectWizardResult;
using LightCpp::App::ProjectWizardTemplate;

namespace {

ProjectWizardTemplate templateFor(const QString& name, const QString& language,
                                  const QStringList& platforms,
                                  const QStringList& tags, bool classWizard,
                                  bool needsKit)
{
    ProjectWizardTemplate item;
    item.name = name;
    item.description = name + QStringLiteral(" description");
    item.language = language;
    item.platforms = platforms;
    item.tags = tags;
    item.defaultName = QStringLiteral("demo");
    item.files = {QStringLiteral("CMakeLists.txt")};
    item.classWizard = classWizard;
    item.baseClasses = {QStringLiteral("QMainWindow"), QStringLiteral("QWidget")};
    item.needsKit = needsKit;
    return item;
}

ProjectWizardKit kitFor(const QString& id, bool suitable)
{
    ProjectWizardKit item;
    item.id = id;
    item.name = id;
    item.detail = QStringLiteral("/usr/bin/g++");
    item.suitable = suitable;
    item.configurations = {QStringLiteral("Debug"), QStringLiteral("Release")};
    return item;
}

int visibleRows(QListWidget* list)
{
    int count = 0;
    for (int i = 0; i < list->count(); ++i) {
        if (!list->item(i)->isHidden()) {
            ++count;
        }
    }
    return count;
}

}  // namespace

TEST(ProjectWizardTests, TemplateFiltersUsePluginMetadata)
{
    QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Console"), QStringLiteral("C++"),
                    {QStringLiteral("Windows"), QStringLiteral("Linux")},
                    {QStringLiteral("Console")}, false, true),
        templateFor(QStringLiteral("Rust"), QStringLiteral("Rust"), {},
                    {QStringLiteral("Console")}, false, false),
        templateFor(QStringLiteral("Desktop"), QStringLiteral("C++"),
                    {QStringLiteral("Windows")}, {QStringLiteral("Desktop")},
                    false, true)};

    ProjectWizard wizard(templates, {kitFor(QStringLiteral("gcc"), true)},
                         QStringLiteral("/tmp"), QString(), nullptr);
    auto* list = wizard.findChild<QListWidget*>(QStringLiteral("projectTemplateList"));
    ASSERT_NE(list, nullptr);
    EXPECT_EQ(list->count(), 3);

    auto* language =
        wizard.findChild<QComboBox*>(QStringLiteral("projectTemplateLanguage"));
    auto* type = wizard.findChild<QComboBox*>(QStringLiteral("projectTemplateType"));
    auto* platform =
        wizard.findChild<QComboBox*>(QStringLiteral("projectTemplatePlatform"));
    ASSERT_NE(language, nullptr);
    ASSERT_NE(type, nullptr);
    ASSERT_NE(platform, nullptr);

    language->setCurrentText(QStringLiteral("Rust"));
    EXPECT_EQ(visibleRows(list), 1);

    language->setCurrentIndex(0);
    platform->setCurrentIndex(0);
    type->setCurrentText(QStringLiteral("Desktop"));
    EXPECT_EQ(visibleRows(list), 1);

    auto* search =
        wizard.findChild<QLineEdit*>(QStringLiteral("projectTemplateSearch"));
    ASSERT_NE(search, nullptr);
    type->setCurrentIndex(0);
    search->setText(QStringLiteral("Rust"));
    EXPECT_EQ(visibleRows(list), 1);
}

TEST(ProjectWizardTests, TemplateRowsExposeAccessibleNames)
{
    const QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Console"), QStringLiteral("C++"), {},
                    {QStringLiteral("Console")}, false, true),
        templateFor(QStringLiteral("Rust binary"), QStringLiteral("Rust"), {},
                    {QStringLiteral("Console")}, false, false)};

    ProjectWizard wizard(templates, {}, QStringLiteral("/tmp"), QString(), nullptr);
    auto* list =
        wizard.findChild<QListWidget*>(QStringLiteral("projectTemplateList"));
    ASSERT_NE(list, nullptr);
    ASSERT_EQ(list->count(), templates.size());

    // The visible text is in a child widget; AT-SPI reads the item roles.
    for (int i = 0; i < list->count(); ++i) {
        const QListWidgetItem* item = list->item(i);
        EXPECT_EQ(item->data(Qt::AccessibleTextRole).toString(),
                  templates.at(i).name);
        EXPECT_EQ(item->data(Qt::AccessibleDescriptionRole).toString(),
                  templates.at(i).description);
    }
}

TEST(ProjectWizardTests, ClassKitAndManagementPagesFeedTheResult)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());

    QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Qt app"), QStringLiteral("C++"), {},
                    {QStringLiteral("Qt"), QStringLiteral("Desktop")}, true,
                    true)};
    QVector<ProjectWizardKit> kits{kitFor(QStringLiteral("gcc"), true),
                                   kitFor(QStringLiteral("broken"), false)};

    ProjectWizard wizard(templates, kits, temporary.path(), QString(), nullptr);
    wizard.restart();
    auto* list = wizard.findChild<QListWidget*>(QStringLiteral("projectTemplateList"));
    ASSERT_NE(list, nullptr);
    list->setCurrentRow(0);

    wizard.next();  // template -> project
    auto* name = wizard.findChild<QLineEdit*>(QStringLiteral("projectWizardName"));
    auto* location =
        wizard.findChild<QLineEdit*>(QStringLiteral("projectWizardLocation"));
    ASSERT_NE(name, nullptr);
    ASSERT_NE(location, nullptr);
    name->setText(QStringLiteral("Demo"));
    location->setText(QDir::toNativeSeparators(temporary.path()));

    wizard.next();  // project -> class
    EXPECT_EQ(wizard.currentId(), 2);
    auto* className =
        wizard.findChild<QLineEdit*>(QStringLiteral("projectWizardClassName"));
    auto* header =
        wizard.findChild<QLineEdit*>(QStringLiteral("projectWizardHeader"));
    auto* base = wizard.findChild<QComboBox*>(QStringLiteral("projectWizardBaseClass"));
    ASSERT_NE(className, nullptr);
    ASSERT_NE(header, nullptr);
    ASSERT_NE(base, nullptr);
    EXPECT_EQ(className->text(), QStringLiteral("MainWindow"));
    EXPECT_EQ(header->text(), QStringLiteral("mainwindow.h"));

    className->setText(QStringLiteral("MyWindow"));
    ASSERT_GE(base->findText(QStringLiteral("QWidget")), 0);
    base->setCurrentText(QStringLiteral("QWidget"));

    wizard.next();  // class -> kit
    EXPECT_EQ(wizard.currentId(), 3);
    auto* tree = wizard.findChild<QTreeWidget*>(QStringLiteral("projectWizardKitTree"));
    ASSERT_NE(tree, nullptr);
    EXPECT_EQ(tree->topLevelItemCount(), 2);
    EXPECT_EQ(tree->topLevelItem(0)->checkState(0), Qt::Checked);

    wizard.next();  // kit -> management
    auto* vcs = wizard.findChild<QComboBox*>(QStringLiteral("projectWizardVcs"));
    ASSERT_NE(vcs, nullptr);
    vcs->setCurrentText(QStringLiteral("Git"));

    const ProjectWizardResult result = wizard.projectResult();
    EXPECT_EQ(result.templateIndex, 0);
    EXPECT_EQ(result.projectName, QStringLiteral("Demo"));
    EXPECT_TRUE(result.sameDirectory);
    EXPECT_EQ(QDir(result.projectDirectory).absolutePath(),
              QDir(QDir(temporary.path()).filePath(QStringLiteral("Demo")))
                  .absolutePath());
    EXPECT_TRUE(result.classWizard);
    EXPECT_EQ(result.className, QStringLiteral("MyWindow"));
    EXPECT_EQ(result.headerFile, QStringLiteral("mywindow.h"));
    EXPECT_EQ(result.baseClass, QStringLiteral("QWidget"));
    EXPECT_EQ(result.kitId, QStringLiteral("gcc"));
    EXPECT_EQ(result.configurations,
              (QStringList{QStringLiteral("Debug"), QStringLiteral("Release")}));
    EXPECT_TRUE(result.initGit);
}


TEST(ProjectWizardTests, RejectsNamesThatEscapeTheProjectDirectory)
{
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Console"), QStringLiteral("C++"), {},
                    {QStringLiteral("Console")}, false, true)};
    ProjectWizard wizard(templates, {kitFor(QStringLiteral("gcc"), true)},
                         temporary.path(), QString(), nullptr);
    wizard.restart();
    auto* list = wizard.findChild<QListWidget*>(QStringLiteral("projectTemplateList"));
    ASSERT_NE(list, nullptr);
    list->setCurrentRow(0);
    wizard.next();
    auto* name = wizard.findChild<QLineEdit*>(QStringLiteral("projectWizardName"));
    auto* location =
        wizard.findChild<QLineEdit*>(QStringLiteral("projectWizardLocation"));
    ASSERT_NE(name, nullptr);
    ASSERT_NE(location, nullptr);
    location->setText(QDir::toNativeSeparators(temporary.path()));
    name->setText(QStringLiteral("../escape"));
    EXPECT_FALSE(wizard.page(1)->isComplete());
    name->setText(QStringLiteral("Safe"));
    EXPECT_TRUE(wizard.page(1)->isComplete());
}
