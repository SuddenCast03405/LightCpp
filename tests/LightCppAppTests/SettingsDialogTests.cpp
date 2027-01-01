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
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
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
    prefs.debugSymbols.showEnumerators = false;
    prefs.debugSymbols.dynamicType = false;
    prefs.debugSymbols.sourceMappings.append(
        {QStringLiteral("/build/src"), QStringLiteral("/work/src")});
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
    ASSERT_NE(enumerators, nullptr);
    ASSERT_NE(dynamicType, nullptr);
    ASSERT_NE(mappings, nullptr);
    ASSERT_NE(natvis, nullptr);
    ASSERT_NE(summary, nullptr);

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
    // What the page will hand to a session, so "nothing happened" is visible
    // before the run starts.
    EXPECT_TRUE(summary->text().contains(QLatin1String("1 source mapping")))
        << summary->text().toStdString();
    EXPECT_FALSE(summary->text().contains(QLatin1String("enumerators by name")))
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
    EXPECT_TRUE(summary->text().contains(QLatin1String("enumerators by name")))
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
    EXPECT_FALSE(written.debugSymbols.dynamicType);
    ASSERT_EQ(written.debugSymbols.sourceMappings.size(), 2);
    EXPECT_EQ(written.debugSymbols.sourceMappings.at(1).from,
              QStringLiteral("D:/sdk/include"));
    EXPECT_EQ(written.debugSymbols.sourceMappings.at(1).to,
              QStringLiteral("/opt/sdk/include"));
    EXPECT_EQ(written.debugSymbols.symbolFiles,
              QStringList{QStringLiteral("/opt/app/app.debug")});
    ASSERT_EQ(written.debugSymbols.natvisFiles.size(), 2);
    EXPECT_EQ(written.debugSymbols.natvisFiles.at(0).origin,
              QStringLiteral("user"));
    EXPECT_EQ(written.debugSymbols.natvisFiles.at(1).origin,
              QStringLiteral("project"));
    // The page must not invent the two settings it does not own.
    EXPECT_TRUE(written.debugger.gdb.prettyPrinting);
    EXPECT_TRUE(written.debugger.gdb.symbolSearchPaths.isEmpty());
}

TEST(SettingsDialogTest, DebuggerPageEditsOneBackendAtATimeAndSavesIt)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    Settings::Preferences prefs;
    prefs.debugger.gdb.extraArguments = {QStringLiteral("--old")};
    prefs.debugger.gdb.prettyPrinting = true;
    prefs.debugger.lldb.extraArguments = {QStringLiteral("--lldb")};
    writeJson(QDir(base.path()).filePath(QStringLiteral("preferences.json")),
              Settings::toJson(prefs));

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.selectPageByTitle(QStringLiteral("Debugger"));
    dialog.show();
    QApplication::processEvents();

    auto* backend = dialog.findChild<QComboBox*>(
        QStringLiteral("debugger.backend"));
    auto* arguments = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("debugger.arguments"));
    auto* symbols = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("debugger.symbolPaths"));
    auto* environment = dialog.findChild<QPlainTextEdit*>(
        QStringLiteral("debugger.environment"));
    auto* pretty = dialog.findChild<QCheckBox*>(
        QStringLiteral("debugger.pretty"));
    ASSERT_NE(backend, nullptr);
    ASSERT_NE(arguments, nullptr);
    ASSERT_NE(symbols, nullptr);
    ASSERT_NE(environment, nullptr);
    ASSERT_NE(pretty, nullptr);

    // The page opens on gdb and shows gdb's block, not lldb's.
    EXPECT_EQ(backend->currentData().toString(), QStringLiteral("gdb"));
    EXPECT_EQ(arguments->toPlainText(), QStringLiteral("--old"));
    EXPECT_TRUE(pretty->isChecked());

    arguments->setPlainText(QStringLiteral("--readnow"));
    symbols->setPlainText(QStringLiteral("/usr/lib/debug"));
    environment->setPlainText(QStringLiteral("A=1"));
    pretty->setChecked(false);

    // Switching to lldb fills the fields from lldb's block...
    backend->setCurrentIndex(backend->findData(QStringLiteral("lldb")));
    QApplication::processEvents();
    EXPECT_EQ(arguments->toPlainText(), QStringLiteral("--lldb"));
    EXPECT_TRUE(pretty->isChecked());
    EXPECT_TRUE(symbols->toPlainText().isEmpty());
    EXPECT_TRUE(environment->toPlainText().isEmpty());

    // ...and switching back keeps the edits made to gdb before the switch.
    backend->setCurrentIndex(backend->findData(QStringLiteral("gdb")));
    QApplication::processEvents();
    EXPECT_EQ(arguments->toPlainText(), QStringLiteral("--readnow"));
    EXPECT_EQ(symbols->toPlainText(), QStringLiteral("/usr/lib/debug"));
    EXPECT_EQ(environment->toPlainText(), QStringLiteral("A=1"));
    EXPECT_FALSE(pretty->isChecked());

    QString error;
    ASSERT_TRUE(dialog.saveScope(LightCpp::App::SettingsDialog::Scope::Base,
                                 &error))
        << error.toStdString();

    QFile saved(QDir(base.path()).filePath(QStringLiteral("preferences.json")));
    ASSERT_TRUE(saved.open(QIODevice::ReadOnly));
    const QJsonObject document =
        QJsonDocument::fromJson(saved.readAll()).object();
    const QJsonObject debugger =
        document.value(QStringLiteral("debugger")).toObject();
    const QJsonObject gdb = debugger.value(QStringLiteral("gdb")).toObject();
    const QJsonArray savedArguments =
        gdb.value(QStringLiteral("extraArguments")).toArray();
    ASSERT_EQ(savedArguments.size(), 1);
    EXPECT_EQ(savedArguments.at(0).toString(), QStringLiteral("--readnow"));
    EXPECT_EQ(
        gdb.value(QStringLiteral("symbolSearchPaths")).toArray().at(0).toString(),
        QStringLiteral("/usr/lib/debug"));
    EXPECT_EQ(
        gdb.value(QStringLiteral("environment")).toArray().at(0).toString(),
        QStringLiteral("A=1"));
    EXPECT_FALSE(gdb.value(QStringLiteral("prettyPrinting")).toBool(true));
}

TEST(SettingsDialogTest, BuildPageShowsAndSavesTheBuildServiceSettings)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    Settings::Preferences prefs;
    prefs.build.defines = {QStringLiteral("FOO=1")};
    prefs.build.includePaths = {QStringLiteral("/opt/inc")};
    prefs.build.libraries = {QStringLiteral("fmt")};
    prefs.build.compileFlags = {QStringLiteral("-Wall")};
    prefs.build.parallelBuild = false;
    prefs.build.parallelJobs = 6;
    prefs.build.launcherEnabled = true;
    prefs.build.launcherPath = QStringLiteral("/usr/bin/ccache");
    prefs.build.cross.enabled = false;
    prefs.build.saveBuildLog = true;
    prefs.build.buildLogDirectory = QStringLiteral("/tmp/logs");
    writeJson(QDir(base.path()).filePath(QStringLiteral("preferences.json")),
              Settings::toJson(prefs));

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.selectPageByTitle(QStringLiteral("Build"));
    dialog.show();
    QApplication::processEvents();

    auto* defines =
        dialog.findChild<QPlainTextEdit*>(QStringLiteral("build.defines"));
    auto* includes =
        dialog.findChild<QPlainTextEdit*>(QStringLiteral("build.includePaths"));
    auto* jobs = dialog.findChild<QSpinBox*>(QStringLiteral("build.parallel.jobs"));
    auto* parallel =
        dialog.findChild<QCheckBox*>(QStringLiteral("build.parallel.enabled"));
    auto* launcher =
        dialog.findChild<QLineEdit*>(QStringLiteral("build.cache.program"));
    auto* cross = dialog.findChild<QCheckBox*>(
        QStringLiteral("build.cross.enabled"));
    auto* toolchainFile = dialog.findChild<QLineEdit*>(
        QStringLiteral("build.cross.toolchainFile"));
    auto* saveLog =
        dialog.findChild<QCheckBox*>(QStringLiteral("build.log.save"));
    ASSERT_NE(defines, nullptr);
    ASSERT_NE(includes, nullptr);
    ASSERT_NE(jobs, nullptr);
    ASSERT_NE(parallel, nullptr);
    ASSERT_NE(launcher, nullptr);
    ASSERT_NE(cross, nullptr);
    ASSERT_NE(toolchainFile, nullptr);
    ASSERT_NE(saveLog, nullptr);

    // The page opens on what the settings hold.
    EXPECT_EQ(defines->toPlainText(), QStringLiteral("FOO=1"));
    EXPECT_EQ(includes->toPlainText(), QStringLiteral("/opt/inc"));
    EXPECT_EQ(jobs->value(), 6);
    EXPECT_FALSE(parallel->isChecked());
    EXPECT_EQ(launcher->text(), QStringLiteral("/usr/bin/ccache"));
    EXPECT_FALSE(cross->isChecked());
    EXPECT_TRUE(saveLog->isChecked());

    // The cross fields stay read-only until a cross build is asked for: a
    // toolchain file on a host build is exactly the confusion to avoid.
    EXPECT_FALSE(toolchainFile->isEnabled());

    defines->setPlainText(QStringLiteral("FOO=1\nBAR=2"));
    jobs->setValue(3);
    parallel->setChecked(true);
    saveLog->setChecked(false);

    QString error;
    ASSERT_TRUE(dialog.saveScope(LightCpp::App::SettingsDialog::Scope::Base,
                                 &error))
        << error.toStdString();

    QFile saved(QDir(base.path()).filePath(QStringLiteral("preferences.json")));
    ASSERT_TRUE(saved.open(QIODevice::ReadOnly));
    const QJsonObject build = QJsonDocument::fromJson(saved.readAll())
                                  .object()
                                  .value(QStringLiteral("build"))
                                  .toObject();
    const QJsonArray savedDefines = build.value(QStringLiteral("compileOptions"))
                                        .toObject()
                                        .value(QStringLiteral("defines"))
                                        .toArray();
    ASSERT_EQ(savedDefines.size(), 2);
    EXPECT_EQ(savedDefines.at(1).toString(), QStringLiteral("BAR=2"));
    EXPECT_EQ(build.value(QStringLiteral("parallel"))
                  .toObject()
                  .value(QStringLiteral("jobs"))
                  .toInt(),
              3);
    EXPECT_TRUE(build.value(QStringLiteral("parallel"))
                    .toObject()
                    .value(QStringLiteral("enabled"))
                    .toBool());
    EXPECT_FALSE(build.value(QStringLiteral("log"))
                     .toObject()
                     .value(QStringLiteral("save"))
                     .toBool(true));
    // Untouched fields keep their loaded values.
    EXPECT_EQ(build.value(QStringLiteral("cache"))
                  .toObject()
                  .value(QStringLiteral("program"))
                  .toString(),
              QStringLiteral("/usr/bin/ccache"));
}

TEST(SettingsDialogTest, CdbHasNoPrettyPrintingCheckbox)
{
    QTemporaryDir base;
    ASSERT_TRUE(base.isValid());

    LightCpp::App::SettingsDialog dialog;
    dialog.setBaseDirectory(base.path());
    dialog.selectPageByTitle(QStringLiteral("Debugger"));
    dialog.show();
    QApplication::processEvents();

    auto* backend = dialog.findChild<QComboBox*>(
        QStringLiteral("debugger.backend"));
    auto* pretty = dialog.findChild<QCheckBox*>(
        QStringLiteral("debugger.pretty"));
    auto* hint = dialog.findChild<QLabel*>(
        QStringLiteral("settings.debuggerHint"));
    ASSERT_NE(backend, nullptr);
    ASSERT_NE(pretty, nullptr);
    ASSERT_NE(hint, nullptr);
    ASSERT_TRUE(pretty->isEnabled());

    backend->setCurrentIndex(backend->findData(QStringLiteral("cdb")));
    QApplication::processEvents();
    EXPECT_FALSE(pretty->isEnabled());
    EXPECT_FALSE(pretty->toolTip().isEmpty());
    EXPECT_FALSE(hint->text().isEmpty());

    // Back to a console debugger that has a pretty-printer: the control is
    // usable again, and the stored choice was not discarded.
    backend->setCurrentIndex(backend->findData(QStringLiteral("gdb")));
    QApplication::processEvents();
    EXPECT_TRUE(pretty->isEnabled());
}
