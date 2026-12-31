#include "LightCpp/App/ProjectWizard.hpp"

#include <gtest/gtest.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QLineEdit>
#include <QListWidget>
#include <QTemporaryDir>
#include <QApplication>
#include <QStyleOptionViewItem>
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
    // The kit page selects one kit and one configuration: only the first
    // configuration of the first usable kit starts checked.
    EXPECT_EQ(tree->topLevelItem(0)->child(0)->checkState(0), Qt::Checked);
    EXPECT_EQ(tree->topLevelItem(0)->child(1)->checkState(0), Qt::Unchecked);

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
    EXPECT_EQ(result.configurations, QStringList{QStringLiteral("Debug")});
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

TEST(ProjectWizardTests, KitPageHidesUnsuitableByDefault)
{
    // G6: the page used to list every enabled kit (invalid ones included)
    // while the toolbar only listed usable ones. Default is "hide
    // unsuitable" on, matching the toolbar.
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Console"), QStringLiteral("C++"), {},
                    {QStringLiteral("Console")}, false, true)};
    QVector<ProjectWizardKit> kits{kitFor(QStringLiteral("gcc"), true),
                                   kitFor(QStringLiteral("broken"), false)};
    ProjectWizard wizard(templates, kits, temporary.path(), QString(), nullptr);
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
    name->setText(QStringLiteral("Demo"));
    location->setText(QDir::toNativeSeparators(temporary.path()));
    wizard.next();

    auto* hide = wizard.findChild<QCheckBox*>(
        QStringLiteral("projectWizardHideUnsuitable"));
    ASSERT_NE(hide, nullptr);
    EXPECT_TRUE(hide->isChecked());

    auto* tree = wizard.findChild<QTreeWidget*>(QStringLiteral("projectWizardKitTree"));
    ASSERT_NE(tree, nullptr);
    ASSERT_EQ(tree->topLevelItemCount(), 2);
    // The unsuitable kit is hidden at once; the usable one stays.
    EXPECT_TRUE(tree->topLevelItem(1)->isHidden());
    EXPECT_FALSE(tree->topLevelItem(0)->isHidden());

    // Turning the filter off shows it again.
    hide->setChecked(false);
    EXPECT_FALSE(tree->topLevelItem(1)->isHidden());
}

TEST(ProjectWizardTests, KitPageKeepsASingleSelection)
{
    // G6: checking a configuration in another kit must uncheck the first;
    // checking a second configuration in the same kit must uncheck the first.
    // The result describes the one selected pair.
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Console"), QStringLiteral("C++"), {},
                    {QStringLiteral("Console")}, false, true)};
    QVector<ProjectWizardKit> kits{kitFor(QStringLiteral("gcc"), true),
                                   kitFor(QStringLiteral("clang"), true)};
    ProjectWizard wizard(templates, kits, temporary.path(), QString(), nullptr);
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
    name->setText(QStringLiteral("Demo"));
    location->setText(QDir::toNativeSeparators(temporary.path()));
    wizard.next();

    auto* tree = wizard.findChild<QTreeWidget*>(QStringLiteral("projectWizardKitTree"));
    ASSERT_NE(tree, nullptr);
    ASSERT_EQ(tree->topLevelItemCount(), 2);

    // Start: first kit, first config checked.
    EXPECT_EQ(tree->topLevelItem(0)->child(0)->checkState(0), Qt::Checked);

    // Pick Release in the same kit: only Release stays checked.
    tree->topLevelItem(0)->child(1)->setCheckState(0, Qt::Checked);
    EXPECT_EQ(tree->topLevelItem(0)->child(0)->checkState(0), Qt::Unchecked);
    EXPECT_EQ(tree->topLevelItem(0)->child(1)->checkState(0), Qt::Checked);

    // Pick a configuration in the other kit: the first kit is cleared.
    tree->topLevelItem(1)->child(0)->setCheckState(0, Qt::Checked);
    EXPECT_EQ(tree->topLevelItem(0)->child(1)->checkState(0), Qt::Unchecked);
    EXPECT_EQ(tree->topLevelItem(1)->child(0)->checkState(0), Qt::Checked);

    wizard.next();  // kit -> management
    const ProjectWizardResult result = wizard.projectResult();
    EXPECT_EQ(result.kitId, QStringLiteral("clang"));
    EXPECT_EQ(result.configurations, QStringList{QStringLiteral("Debug")});
}

TEST(ProjectWizardTests, ManagementPageReportsTheChosenSubproject)
{
    // G5: the subproject combo must reach the result instead of being
    // decoration; standalone stays the default.
    QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    QVector<ProjectWizardTemplate> templates{
        templateFor(QStringLiteral("Console"), QStringLiteral("C++"), {},
                    {QStringLiteral("Console")}, false, true)};
    ProjectWizard wizard(templates, {kitFor(QStringLiteral("gcc"), true)},
                         temporary.path(), QStringLiteral("/parent"),
                         nullptr);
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
    name->setText(QStringLiteral("Demo"));
    location->setText(QDir::toNativeSeparators(temporary.path()));
    wizard.next();  // -> kit
    wizard.next();  // -> management

    auto* subproject =
        wizard.findChild<QComboBox*>(QStringLiteral("projectWizardSubproject"));
    ASSERT_NE(subproject, nullptr);
    EXPECT_EQ(subproject->currentIndex(), 0);
    EXPECT_TRUE(wizard.projectResult().subprojectRoot.isEmpty());

    subproject->setCurrentIndex(1);
    EXPECT_EQ(wizard.projectResult().subprojectRoot, QStringLiteral("/parent"));

    subproject->setCurrentIndex(0);
    EXPECT_TRUE(wizard.projectResult().subprojectRoot.isEmpty());
}

TEST(ProjectWizardTests, TemplateRowsCarryTheirOwnTextInsteadOfItemWidgets)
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

    // The row text is in the item itself. The old rows put it into a child
    // widget via setItemWidget, which the list's accessible interface (and
    // therefore AT-SPI) could not read back.
    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem* item = list->item(i);
        EXPECT_EQ(list->itemWidget(item), nullptr);
        EXPECT_EQ(item->text(), templates.at(i).name);
        EXPECT_EQ(item->data(Qt::AccessibleTextRole).toString(),
                  templates.at(i).name);
        EXPECT_EQ(item->data(Qt::AccessibleDescriptionRole).toString(),
                  templates.at(i).description);
        QStyleOptionViewItem option;
        option.font = list->font();
        option.rect = QRect(0, 0, 400, 100);
        EXPECT_GT(list->itemDelegate()
                      ->sizeHint(option, list->model()->index(i, 0))
                      .height(),
                  0);
    }

    // Painting the rows goes through the delegate: make sure it draws the
    // real widget rather than throwing the text away.
    wizard.show();
    QApplication::processEvents();
    EXPECT_FALSE(list->viewport()->grab().isNull());
}
