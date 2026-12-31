// PluginSettingsPageTests — 插件声明式设置页的绘制与取值。
//
// 用 offscreen 平台跑真实的 QWidget：验证 schema 能变成可编辑控件、
// 存下来的值能回填、改过的值能按类型取回。这一层是"设置项跟着插件走"的
// 界面侧，不能靠纯数据测试覆盖。

#include "LightCpp/App/PluginSettingsPage.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QLineEdit>
#include <gtest/gtest.h>

#include <QJsonObject>

using LightCpp::App::PluginSettingsPage;
using LightCpp::Plugin::PluginSettingField;
using LightCpp::Plugin::PluginSettingGroup;
using LightCpp::Plugin::PluginSettingsSchema;

namespace {

PluginSettingField text(const QString& key, const QString& label,
                        const QString& kind = QStringLiteral("text"))
{
    PluginSettingField f;
    f.key = key;
    f.label = label;
    f.kind = kind;
    return f;
}

PluginSettingsSchema cppSchema()
{
    PluginSettingsSchema schema;
    schema.pluginId = QStringLiteral("cpp-support");
    schema.title = QStringLiteral("C/C++");
    schema.category = QStringLiteral("语言");

    PluginSettingGroup compiler;
    compiler.title = QStringLiteral("编译器");
    compiler.fields = {
        text(QStringLiteral("compiler.path"), QStringLiteral("C++ 编译器"),
             QStringLiteral("path")),
        [] {
            PluginSettingField f = text(QStringLiteral("standard.cpp"),
                                        QStringLiteral("C++ 标准"),
                                        QStringLiteral("enum"));
            f.options = {QStringLiteral("c++17"), QStringLiteral("c++20")};
            f.defaultValue = QStringLiteral("c++20");
            return f;
        }(),
    };

    PluginSettingGroup flags;
    flags.title = QStringLiteral("选项");
    PluginSettingField tidy = text(QStringLiteral("clangd.tidy"),
                                   QStringLiteral("clang-tidy"),
                                   QStringLiteral("bool"));
    flags.fields = {tidy};
    schema.groups = {compiler, flags};
    return schema;
}

}  // namespace

TEST(PluginSettingsPage, StoredValuesAreShownAndReadBackWithTheirTypes)
{
    QJsonObject stored;
    stored.insert(QStringLiteral("compiler.path"),
                  QStringLiteral("/usr/bin/g++"));
    stored.insert(QStringLiteral("standard.cpp"), QStringLiteral("c++17"));
    stored.insert(QStringLiteral("clangd.tidy"), false);

    PluginSettingsPage page(cppSchema(), stored);

    // What the widgets show is what was stored: a page that silently reset
    // an option would be worse than no page at all.
    const QStringList lines = page.findChildren<QLineEdit*>()
                                  .isEmpty()
                                  ? QStringList{}
                                  : QStringList{page.findChildren<QLineEdit*>()
                                                    .first()
                                                    ->text()};
    EXPECT_EQ(lines.value(0), QStringLiteral("/usr/bin/g++"));

    bool sawStd = false;
    for (QComboBox* combo : page.findChildren<QComboBox*>()) {
        if (combo->currentText() == QLatin1String("c++17")) {
            sawStd = true;
        }
    }
    EXPECT_TRUE(sawStd);
    bool sawTidy = false;
    for (QCheckBox* check : page.findChildren<QCheckBox*>()) {
        EXPECT_FALSE(check->isChecked());
        sawTidy = true;
    }
    EXPECT_TRUE(sawTidy);

    const QJsonObject values = page.values();
    EXPECT_EQ(values.value(QStringLiteral("compiler.path")).toString(),
              QStringLiteral("/usr/bin/g++"));
    EXPECT_EQ(values.value(QStringLiteral("standard.cpp")).toString(),
              QStringLiteral("c++17"));
    ASSERT_TRUE(values.value(QStringLiteral("clangd.tidy")).isBool());
    EXPECT_FALSE(values.value(QStringLiteral("clangd.tidy")).toBool());
}

TEST(PluginSettingsPage, MissingValuesFallBackToTheSchemaDefault)
{
    PluginSettingsPage page(cppSchema(), QJsonObject{});
    const QJsonObject values = page.values();
    // The enum's default is the schema's, not the first option.
    EXPECT_EQ(values.value(QStringLiteral("standard.cpp")).toString(),
              QStringLiteral("c++20"));
    EXPECT_TRUE(values.value(QStringLiteral("compiler.path")).toString().isEmpty());
}

TEST(PluginSettingsPage, TheSchemaKeepsItsIdentity)
{
    PluginSettingsPage page(cppSchema(), QJsonObject{});
    EXPECT_EQ(page.schema().pluginId, QStringLiteral("cpp-support"));
    EXPECT_EQ(page.schema().title, QStringLiteral("C/C++"));
    EXPECT_FALSE(page.schema().isEmpty());
}

TEST(PluginSettingsPage, ToolFieldsLiveInAnExecutableOverridesGroup)
{
    // A language page's "tool" fields (toolRole set) are collected into one
    // group. It must not be titled "Toolchains": that name belongs to the
    // reusable registry a Kit inherits from, and two different things with
    // the same name on two pages is what made the settings look duplicated.
    PluginSettingsSchema schema = cppSchema();
    PluginSettingField compiler = text(QStringLiteral("runner.path"),
                                       QStringLiteral("运行器"), QStringLiteral("path"));
    compiler.toolRole = QStringLiteral("runner");
    schema.groups.first().fields.append(compiler);

    PluginSettingsPage page(schema, QJsonObject{});
    const QList<QGroupBox*> boxes = page.findChildren<QGroupBox*>();
    bool sawOverrides = false;
    for (QGroupBox* box : boxes) {
        EXPECT_NE(box->title(), QStringLiteral("Toolchains"));
        if (box->title() == QStringLiteral("Executable overrides")) {
            sawOverrides = true;
        }
    }
    EXPECT_TRUE(sawOverrides);
}
