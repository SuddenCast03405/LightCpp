// PluginSettingsDialog — the generic editor for a plugin's declared `gui`
// settings.
//
// The host does not know what a plugin's preferences mean. It knows only the
// small vocabulary the plugin's metadata.json declares: a key, a label, a
// type (boolean / string / number / integer / enum / path) and a default. This dialog
// renders exactly that, so every plugin — first-party or third-party — gets a
// working settings page without writing any Qt code of its own.

#pragma once

#include "LightCpp/Plugin/PluginManager.hpp"

#include <QDialog>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

class QFormLayout;

namespace LightCpp::App {

class PluginSettingsDialog : public QDialog {
    Q_OBJECT
public:
    /// The QSettings key one plugin setting lives under. Shared by the dialog
    /// and IdeServices::pluginSetting() so both sides read the same value.
    [[nodiscard]] static QString storageKey(const QString& key);
    [[nodiscard]] static QVariant valueFor(const QString& key,
                                           const QVariant& fallback = {});
    static void setValueFor(const QString& key, const QVariant& value);
    /// Drop the stored value so reads fall back to the declared default.
    static void clearValueFor(const QString& key);

    PluginSettingsDialog(
        const QString& pluginName,
        const QList<LightCpp::Plugin::PluginManager::Loaded::GuiSetting>& settings,
        QWidget* parent = nullptr);

    /// Write every edited value and close. Values are only persisted on
    /// accept, so Cancel really cancels.
    void accept() override;

private:
    struct Field {
        LightCpp::Plugin::PluginManager::Loaded::GuiSetting setting;
        QWidget* editor = nullptr;
        QWidget* row = nullptr;
    };

    void buildUi();
    void restoreDefaults();
    /// Put the declared default into one field's editor.
    void applyDefault(Field& field);
    /// Current editor value in its declared JSON type.
    [[nodiscard]] QVariant currentValue(const Field& field) const;

    QString pluginName_;
    QList<Field> fields_;
    QFormLayout* form_ = nullptr;
};

}  // namespace LightCpp::App
