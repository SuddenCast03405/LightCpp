// TranslationTests — the checked-in Chinese catalog and its compiled .qm.
//
// H3: the Tests menu showed "Tests" because the .qm had drifted behind the
// .ts, and a translation that drops "&" silently loses the menu mnemonic.
// These tests load the checked-in .qm and check every non-plural message in
// the .ts against it, so a stale .qm fails the build instead of shipping.

#include <QFile>
#include <QRegularExpression>
#include <QString>
#include <QTranslator>
#include <QXmlStreamReader>
#include <gtest/gtest.h>

namespace {

QString translationsDir()
{
    return QStringLiteral(LIGHTCPP_TRANSLATIONS_DIR);
}

bool hasMnemonic(const QString& text)
{
    static const QRegularExpression pattern(QStringLiteral("(?<! )&(?!&)[A-Za-z0-9]"));
    return pattern.match(text).hasMatch();
}

}  // namespace

TEST(TranslationTest, CheckedInQmMatchesTheTsCatalog)
{
    QTranslator translator;
    ASSERT_TRUE(translator.load(
        translationsDir() + QStringLiteral("/lightcpp_zh_CN.qm")));

    QFile file(translationsDir() + QStringLiteral("/lightcpp_zh_CN.ts"));
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));

    QXmlStreamReader xml(&file);
    QString context;
    QString contextName;
    QString source;
    QString translation;
    QString currentElement;
    bool inMessage = false;
    bool skip = false;
    int checked = 0;
    int missing = 0;
    int mnemonicLost = 0;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            currentElement = xml.name().toString();
            if (currentElement == QLatin1String("context")) {
                context.clear();
                contextName.clear();
            } else if (currentElement == QLatin1String("message")) {
                source.clear();
                translation.clear();
                skip = false;
                inMessage = true;
            } else if (currentElement == QLatin1String("translation")) {
                const QString type =
                    xml.attributes().value(QLatin1String("type")).toString();
                if (type == QLatin1String("unfinished")
                    || type == QLatin1String("obsolete")
                    || type == QLatin1String("vanished")) {
                    skip = true;
                }
            } else if (currentElement == QLatin1String("numerusform")) {
                skip = true;
            }
        } else if (xml.isCharacters()) {
            if (inMessage) {
                if (currentElement == QLatin1String("source")) {
                    source += xml.text();
                } else if (currentElement == QLatin1String("translation")) {
                    translation += xml.text();
                }
            } else if (currentElement == QLatin1String("name")) {
                contextName += xml.text();
            }
        } else if (xml.isEndElement()) {
            const QString element = xml.name().toString();
            if (element == QLatin1String("name") && !inMessage) {
                context = contextName;
                contextName.clear();
            } else if (element == QLatin1String("message")) {
                if (!skip && !source.isEmpty() && !translation.isEmpty()) {
                    ++checked;
                    if (hasMnemonic(source) && !hasMnemonic(translation)) {
                        ++mnemonicLost;
                        ADD_FAILURE() << "mnemonic lost in " << context.toStdString()
                                      << ": " << source.toStdString() << " -> "
                                      << translation.toStdString();
                    }
                    const QString got = translator.translate(
                        context.toUtf8().constData(), source.toUtf8().constData());
                    if (got != translation) {
                        ++missing;
                        ADD_FAILURE() << "stale .qm for " << context.toStdString()
                                      << ": " << source.toStdString()
                                      << " expected " << translation.toStdString()
                                      << " got " << got.toStdString();
                    }
                }
                inMessage = false;
            }
            currentElement.clear();
        }
    }
    ASSERT_FALSE(xml.hasError()) << xml.errorString().toStdString();
    EXPECT_GT(checked, 1000);
    EXPECT_EQ(missing, 0);
    EXPECT_EQ(mnemonicLost, 0);
}

TEST(TranslationTest, MenuMnemonicsAndPluginPageTitlesAreTranslated)
{
    QTranslator translator;
    ASSERT_TRUE(translator.load(
        translationsDir() + QStringLiteral("/lightcpp_zh_CN.qm")));

    // The Tests menu keeps its mnemonic in the translation.
    EXPECT_EQ(translator.translate("MainWindow", "Te&sts"),
              QStringLiteral("测试(&S)"));
    EXPECT_EQ(translator.translate("LightCpp::App::SettingsDialog", "General"),
              QStringLiteral("常规"));
    // Plugin-contributed settings page titles follow the same language.
    EXPECT_EQ(translator.translate("PluginManager", "%1 Tools"),
              QStringLiteral("%1 工具"));
    EXPECT_EQ(translator.translate("CppToolchainPlugin", "C/C++ Toolchain"),
              QStringLiteral("C/C++ 工具链"));
    EXPECT_EQ(translator.translate("LightCpp::App::SettingsDialog",
                                   "Inherited: %1"),
              QStringLiteral("继承：%1"));
    // The Folding submenu used to share both its label and its mnemonic with
    // the first item inside it ("折叠(&O)") and collide with Format Document's
    // (&F), so the Edit menu could not be driven from the keyboard.
    const QString folding =
        translator.translate("MainWindow", "&Folding");
    EXPECT_EQ(folding, QStringLiteral("折叠选项(&L)"));
    EXPECT_NE(folding, translator.translate("MainWindow", "&Fold"));
    EXPECT_EQ(translator.translate("MainWindow", "&Format Document"),
              QStringLiteral("格式化文档(&F)"));
    // Project workflow actions keep distinct mnemonics after translation.
    EXPECT_EQ(translator.translate("MainWindow", "&Configure Project"),
              QStringLiteral("配置项目(&C)"));
    EXPECT_EQ(translator.translate("MainWindow", "&Close Project"),
              QStringLiteral("关闭项目(&X)"));
    EXPECT_EQ(translator.translate("MainWindow", "Run Pro&ject"),
              QStringLiteral("运行项目(&J)"));
    EXPECT_EQ(translator.translate("MainWindow", "Format Pro&ject Files"),
              QStringLiteral("格式化项目文件(&G)"));
    // DAP session state and failures are user-visible log lines; they used
    // to fall back to English because the catalog had no entries yet.
    EXPECT_EQ(translator.translate("LightCpp::App::DebuggerController",
                                   "DAP target session failed to connect"),
              QStringLiteral("DAP 目标会话连接失败"));
    EXPECT_EQ(translator.translate("LightCpp::App::DebuggerController",
                                   "paused (%1)"),
              QStringLiteral("已暂停（%1）"));
    EXPECT_EQ(translator.translate("LightCpp::App::DebugInspector",
                                   "this session is not speaking DAP"),
              QStringLiteral("当前会话未使用 DAP"));
}
