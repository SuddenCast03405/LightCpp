// PluginSettingsPage — draws a page from a plugin's declarative schema.
//
// The plugin never sees a widget: it hands over a PluginSettingsSchema, the
// IDE builds the rows, and the values come back as a JSON object that the
// host writes into the plugin's own folder. That keeps the plugin free of Qt
// Widgets and keeps the storage location under the host's control.

#pragma once

#include "LightCpp/Plugin/PluginSettings.hpp"

#include <QJsonObject>
#include <QList>
#include <QWidget>

namespace LightCpp::App {

class PluginSettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit PluginSettingsPage(
        LightCpp::Plugin::PluginSettingsSchema schema,
        const QJsonObject& values, QWidget* parent = nullptr);

    /// Current widget state, keyed by field key. Types follow the field kind:
    /// bool for "bool", int for "int", string otherwise.
    [[nodiscard]] QJsonObject values() const;

    [[nodiscard]] const LightCpp::Plugin::PluginSettingsSchema& schema() const
    {
        return schema_;
    }

signals:
    /// A field with downloadUrl asked for its tool. The host confirms and
    /// downloads; the page never opens a link on its own.
    void downloadRequested(const QString& url,
                           const QString& suggestedFileName);

private:
    QWidget* buildGroup(const LightCpp::Plugin::PluginSettingGroup& group);
    QWidget* buildField(const LightCpp::Plugin::PluginSettingField& field,
                        const QString& value);

    LightCpp::Plugin::PluginSettingsSchema schema_;
    struct Row {
        LightCpp::Plugin::PluginSettingField field;
        QWidget* editor = nullptr;
    };
    QList<Row> rows_;
};

}  // namespace LightCpp::App
