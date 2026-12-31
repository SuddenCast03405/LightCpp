// SettingsDialogTests — the settings dialog's layout and editing rules.
//
// The dialog is a real widget tree (offscreen): these tests pin the sidebar
// fixes from the UI report — General's language/startup section is at the
// top, the encoding list shows more than three lines, kit inheritance keeps
// single-field overrides editable through placeholders, and the mouse wheel
// cannot change a closed combo box.

#include "LightCpp/App/SettingsDialog.hpp"

#include "LightCpp/Settings/SettingsJson.hpp"
#include "LightCpp/Settings/SettingsTypes.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QGroupBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <gtest/gtest.h>

namespace Settings = LightCpp::Settings;

namespace {

void writeJson(const QString& path, const QJsonObject& object)
{
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
}

void writeJson(const QString& path, const QJsonArray& array)
{
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
}

void sendWheel(QWidget* target)
{
    const QPointF local = QPointF(target->rect().center());
    const QPointF global = target->mapToGlobal(target->rect().center());
    QWheelEvent event(local, global, QPoint(), QPoint(0, -120), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(target, &event);
}

}  // namespace

TEST(SettingsDialogTest, GeneralPagePutsLanguageAndStartupFirst)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.show();
    QApplication::processEvents();

    auto* general = dialog.findChild<QGroupBox*>(
        QStringLiteral("settings.generalOptions"));
    auto* defaults = dialog.findChild<QGroupBox*>(
        QStringLiteral("settings.defaults"));
    auto* fonts = dialog.findChild<QGroupBox*>(
        QStringLiteral("settings.fonts"));
    ASSERT_NE(general, nullptr);
    ASSERT_NE(defaults, nullptr);
    ASSERT_NE(fonts, nullptr);

    // The language/startup group is no longer below Fonts/Files at the very
    // bottom of the page.
    const int generalY = general->mapTo(&dialog, QPoint()).y();
    EXPECT_LT(generalY, defaults->mapTo(&dialog, QPoint()).y());
    EXPECT_LT(generalY, fonts->mapTo(&dialog, QPoint()).y());

    auto* language = dialog.findChild<QComboBox*>(
        QStringLiteral("prefs.general.language"));
    ASSERT_NE(language, nullptr);
    EXPECT_GT(language->count(), 0);
}

TEST(SettingsDialogTest, EncodingPriorityListIsTallEnoughToRead)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.show();
    QApplication::processEvents();

    auto* priority = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("prefs.encoding.priority"));
    ASSERT_NE(priority, nullptr);
    // The old 64 px box showed three lines and clipped the rest of the known
    // encodings; at least five lines must be visible at once.
    EXPECT_GE(priority->height(), priority->fontMetrics().lineSpacing() * 5);
}

TEST(SettingsDialogTest, InheritedKitFieldsStayEditableAndShowInheritedPlaceholders)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    Settings::Toolchain toolchain;
    toolchain.id = QStringLiteral("gcc");
    toolchain.name = QStringLiteral("GCC");
    toolchain.compilers.insert(QStringLiteral("gcc"), QStringLiteral("/usr/bin/gcc"));
    toolchain.compilers.insert(QStringLiteral("g++"), QStringLiteral("/usr/bin/g++"));
    toolchain.compilers.insert(QStringLiteral("gdb"), QStringLiteral("/usr/bin/gdb"));
    toolchain.buildTools.insert(QStringLiteral("cmake"), QStringLiteral("/usr/bin/cmake"));

    QJsonArray toolchains;
    toolchains.append(Settings::toJson(toolchain));
    writeJson(QDir(base.path()).filePath(QStringLiteral("toolchains.json")),
              toolchains);

    Settings::Kit kit;
    kit.id = QStringLiteral("demo");
    kit.name = QStringLiteral("Demo");
    kit.enabled = true;
    kit.inheritToolchain = true;
    kit.toolchainId = QStringLiteral("gcc");
    kit.compilerFamily = QStringLiteral("gcc");
    writeJson(QDir(base.path()).filePath(QStringLiteral("kits.json")),
              Settings::toJson(kit));

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.selectPageByTitle(QStringLiteral("Kits"));
    dialog.show();
    QApplication::processEvents();

    auto* kitList = dialog.findChild<QListWidget*>(QStringLiteral("kits.list"));
    ASSERT_NE(kitList, nullptr);
    ASSERT_EQ(kitList->count(), 1);
    kitList->setCurrentRow(-1);
    kitList->setCurrentRow(0);
    QApplication::processEvents();

    auto* inherit = dialog.findChild<QCheckBox*>(
        QStringLiteral("kit.inheritToolchain"));
    auto* cCompiler = dialog.findChild<QComboBox*>(
        QStringLiteral("kit.cCompiler"));
    auto* cppCompiler = dialog.findChild<QComboBox*>(
        QStringLiteral("kit.cppCompiler"));
    auto* cmake = dialog.findChild<QComboBox*>(
        QStringLiteral("kit.tool.cmake"));
    ASSERT_NE(inherit, nullptr);
    ASSERT_NE(cCompiler, nullptr);
    ASSERT_NE(cppCompiler, nullptr);
    ASSERT_NE(cmake, nullptr);

    EXPECT_TRUE(inherit->isChecked());
    // Inheriting no longer disables the tool fields: they stay editable so a
    // single field can be overridden.
    EXPECT_TRUE(cCompiler->isEnabled());
    EXPECT_TRUE(cppCompiler->isEnabled());
    EXPECT_TRUE(cmake->isEnabled());
    ASSERT_NE(cCompiler->lineEdit(), nullptr);
    EXPECT_TRUE(cCompiler->currentText().isEmpty());
    EXPECT_EQ(cCompiler->lineEdit()->placeholderText(),
              QStringLiteral("Inherited: ")
                  + QDir::toNativeSeparators(QStringLiteral("/usr/bin/gcc")));
    EXPECT_EQ(cmake->lineEdit()->placeholderText(),
              QStringLiteral("Inherited: ")
                  + QDir::toNativeSeparators(QStringLiteral("/usr/bin/cmake")));

    // Override only the C++ compiler and save; the other empty fields must
    // stay empty so they keep inheriting.
    cppCompiler->setCurrentText(QStringLiteral("/opt/custom/g++"));
    QString error;
    ASSERT_TRUE(dialog.saveScope(LightCpp::App::SettingsDialog::Scope::Base,
                                 &error))
        << error.toStdString();

    QFile savedFile(QDir(base.path()).filePath(QStringLiteral("kits.json")));
    ASSERT_TRUE(savedFile.open(QIODevice::ReadOnly));
    const QJsonArray savedKits =
        QJsonDocument::fromJson(savedFile.readAll()).array();
    ASSERT_EQ(savedKits.size(), 1);
    const QJsonObject savedKit = savedKits.at(0).toObject();
    EXPECT_TRUE(savedKit.value(QStringLiteral("inheritToolchain")).toBool());
    EXPECT_EQ(savedKit.value(QStringLiteral("cCompiler")).toString(),
              QString());
    EXPECT_EQ(savedKit.value(QStringLiteral("cppCompiler")).toString(),
              QStringLiteral("/opt/custom/g++"));
}

TEST(SettingsDialogTest, WheelOverAClosedComboDoesNotChangeItsValue)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.show();
    QApplication::processEvents();

    for (const QString& name :
         {QStringLiteral("prefs.encoding.default"),
          QStringLiteral("prefs.lineEnding.default")}) {
        auto* combo = dialog.findChild<QComboBox*>(name);
        ASSERT_NE(combo, nullptr) << name.toStdString();
        ASSERT_GT(combo->count(), 1) << name.toStdString();
        combo->setCurrentIndex(0);
        combo->setFocus();
        QApplication::processEvents();
        const int before = combo->currentIndex();
        sendWheel(combo);
        EXPECT_EQ(combo->currentIndex(), before) << name.toStdString();
    }
}

TEST(SettingsDialogTest, DebugSymbolsAreEditedAndSavedFromThePreferencesPage)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    // Two visualisers for the same type: the later file (the user's) is the
    // one that wins, and the page has to say so.
    const QString projectNatvis =
        QDir(base.path()).filePath(QStringLiteral("project.natvis"));
    const QString userNatvis =
        QDir(base.path()).filePath(QStringLiteral("user.natvis"));
    for (const QString& path : {projectNatvis, userNatvis}) {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("<Type Name=\"Widget\"/>\n");
    }

    Settings::Preferences prefs;
    prefs.debugSymbols.prettyPrinting = true;
    prefs.debugSymbols.showEnumerators = false;
    prefs.debugSymbols.dynamicType = false;
    prefs.debugSymbols.sourceMappings.append(
        {QStringLiteral("/build/src"), QStringLiteral("/work/src")});
    prefs.debugSymbols.symbolSearchPaths = {QStringLiteral("/usr/lib/debug")};
    prefs.debugSymbols.symbolFiles = {QStringLiteral("/opt/app/app.debug")};
    prefs.debugSymbols.natvisFiles.append({userNatvis, QStringLiteral("user")});
    prefs.debugSymbols.natvisFiles.append(
        {projectNatvis, QStringLiteral("project")});
    writeJson(QDir(base.path()).filePath(QStringLiteral("preferences.json")),
              Settings::toJson(prefs));

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.show();
    QApplication::processEvents();

    auto* pretty = dialog.findChild<QCheckBox*>(
        QStringLiteral("prefs.debug.prettyPrinting"));
    auto* enumerators = dialog.findChild<QCheckBox*>(
        QStringLiteral("prefs.debug.showEnumerators"));
    auto* dynamicType = dialog.findChild<QCheckBox*>(
        QStringLiteral("prefs.debug.dynamicType"));
    auto* mappings = dialog.findChild<QTableWidget*>(
        QStringLiteral("prefs.debug.sourceMappings"));
    auto* natvis = dialog.findChild<QTableWidget*>(
        QStringLiteral("prefs.debug.natvis"));
    auto* summary =
        dialog.findChild<QLabel*>(QStringLiteral("prefs.debug.summary"));
    ASSERT_NE(pretty, nullptr);
    ASSERT_NE(enumerators, nullptr);
    ASSERT_NE(dynamicType, nullptr);
    ASSERT_NE(mappings, nullptr);
    ASSERT_NE(natvis, nullptr);
    ASSERT_NE(summary, nullptr);

    EXPECT_TRUE(pretty->isChecked());
    EXPECT_FALSE(enumerators->isChecked());
    EXPECT_FALSE(dynamicType->isChecked());
    ASSERT_EQ(mappings->rowCount(), 1);
    EXPECT_EQ(mappings->item(0, 0)->text(), QStringLiteral("/build/src"));
    EXPECT_EQ(mappings->item(0, 1)->text(), QStringLiteral("/work/src"));
    ASSERT_EQ(natvis->rowCount(), 2);
    auto* origin =
        qobject_cast<QComboBox*>(natvis->cellWidget(1, 1));
    ASSERT_NE(origin, nullptr);
    EXPECT_EQ(origin->currentText(), QStringLiteral("project"));

    // The one question a natvis user asks when a file seems ignored.
    EXPECT_TRUE(summary->text().contains(QLatin1String("Widget")))
        << summary->text().toStdString();
    // The display switches are listed so "nothing happened" is visible before
    // the session starts.
    EXPECT_TRUE(summary->text().contains(QLatin1String("pretty-printing")))
        << summary->text().toStdString();
    EXPECT_FALSE(summary->text().contains(QLatin1String("enumerators")))
        << summary->text().toStdString();

    // Edit like a user: turn enumerators on and add a second mapping.
    enumerators->setChecked(true);
    auto* addMapping = dialog.findChild<QPushButton*>(
        QStringLiteral("prefs.debug.sourceMappings.add"));
    ASSERT_NE(addMapping, nullptr);
    addMapping->click();
    QApplication::processEvents();
    ASSERT_EQ(mappings->rowCount(), 2);
    mappings->item(1, 0)->setText(QStringLiteral("D:/sdk/include"));
    mappings->item(1, 1)->setText(QStringLiteral("/opt/sdk/include"));
    EXPECT_TRUE(summary->text().contains(QLatin1String("enumerators")))
        << summary->text().toStdString();

    QString error;
    ASSERT_TRUE(dialog.saveScope(LightCpp::App::SettingsDialog::Scope::Base,
                                 &error))
        << error.toStdString();

    QFile saved(QDir(base.path()).filePath(QStringLiteral("preferences.json")));
    ASSERT_TRUE(saved.open(QIODevice::ReadOnly));
    Settings::Preferences written;
    Settings::fromJson(
        QJsonDocument::fromJson(saved.readAll()).object(), written);
    EXPECT_TRUE(written.debugSymbols.showEnumerators);
    EXPECT_TRUE(written.debugSymbols.prettyPrinting);
    EXPECT_FALSE(written.debugSymbols.dynamicType);
    ASSERT_EQ(written.debugSymbols.sourceMappings.size(), 2);
    EXPECT_EQ(written.debugSymbols.sourceMappings.at(1).from,
              QStringLiteral("D:/sdk/include"));
    EXPECT_EQ(written.debugSymbols.sourceMappings.at(1).to,
              QStringLiteral("/opt/sdk/include"));
    EXPECT_EQ(written.debugSymbols.symbolSearchPaths,
              QStringList{QStringLiteral("/usr/lib/debug")});
    EXPECT_EQ(written.debugSymbols.symbolFiles,
              QStringList{QStringLiteral("/opt/app/app.debug")});
    ASSERT_EQ(written.debugSymbols.natvisFiles.size(), 2);
    EXPECT_EQ(written.debugSymbols.natvisFiles.at(0).origin,
              QStringLiteral("user"));
    EXPECT_EQ(written.debugSymbols.natvisFiles.at(1).origin,
              QStringLiteral("project"));
}
