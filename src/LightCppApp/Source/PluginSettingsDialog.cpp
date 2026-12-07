#include "LightCpp/App/PluginSettingsDialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

#include <cmath>

namespace LightCpp::App {

namespace {

/// JSON values carry every number as a double. A declared default of
/// 10485760 is an integer setting; 0.5 is not, and the editor should not
/// pretend otherwise.
bool isIntegral(const QJsonValue& value)
{
    if (!value.isDouble()) {
        return false;
    }
    const double number = value.toDouble();
    return std::floor(number) == number;
}

}  // namespace

QString PluginSettingsDialog::storageKey(const QString& key)
{
    return QStringLiteral("pluginSettings/%1").arg(key);
}

QVariant PluginSettingsDialog::valueFor(const QString& key,
                                        const QVariant& fallback)
{
    QSettings settings;
    return settings.value(storageKey(key), fallback);
}

void PluginSettingsDialog::setValueFor(const QString& key,
                                       const QVariant& value)
{
    QSettings settings;
    settings.setValue(storageKey(key), value);
    settings.sync();
}

void PluginSettingsDialog::clearValueFor(const QString& key)
{
    QSettings settings;
    settings.remove(storageKey(key));
    settings.sync();
}

PluginSettingsDialog::PluginSettingsDialog(
    const QString& pluginName,
    const QList<LightCpp::Plugin::PluginManager::Loaded::GuiSetting>& settings,
    QWidget* parent)
    : QDialog(parent), pluginName_(pluginName)
{
    for (const auto& setting : settings) {
        Field field;
        field.setting = setting;
        fields_.append(field);
    }
    buildUi();
}

void PluginSettingsDialog::buildUi()
{
    setObjectName(QStringLiteral("pluginSettingsDialog"));
    setWindowTitle(tr("Plugin settings — %1").arg(pluginName_));
    resize(560, 420);

    auto* root = new QVBoxLayout(this);

    auto* intro = new QLabel(
        tr("These preferences are declared by the plugin. Changes take "
           "effect the next time the plugin uses the value."),
        this);
    intro->setWordWrap(true);
    intro->setStyleSheet(QStringLiteral("color: gray;"));
    root->addWidget(intro);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("pluginSettingsScroll"));
    scroll->setWidgetResizable(true);
    auto* container = new QWidget(scroll);
    form_ = new QFormLayout(container);
    form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form_->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // Put a stored (or default) value into a field editor without going
    // through the generic applyDefault() path: number editors differ in type.
    const auto setEditorValue = [](Field& field, const QVariant& value) {
        if (auto* check = qobject_cast<QCheckBox*>(field.editor)) {
            check->setChecked(value.toBool());
        } else if (auto* spin = qobject_cast<QSpinBox*>(field.editor)) {
            spin->setValue(value.toInt());
        } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(field.editor)) {
            spin->setValue(value.toDouble());
        } else if (auto* combo = qobject_cast<QComboBox*>(field.editor)) {
            const int index = combo->findText(value.toString());
            if (index >= 0) {
                combo->setCurrentIndex(index);
            } else if (!value.toString().isEmpty()) {
                combo->addItem(value.toString());
                combo->setCurrentIndex(combo->count() - 1);
            }
        } else if (auto* line = qobject_cast<QLineEdit*>(field.editor)) {
            line->setText(value.toString());
        }
    };

    for (Field& field : fields_) {
        const auto& setting = field.setting;
        QWidget* editor = nullptr;
        const QString type = setting.type.toLower();

        if (type == QLatin1String("boolean")) {
            auto* check = new QCheckBox(container);
            editor = check;
        } else if (type == QLatin1String("enum")) {
            auto* combo = new QComboBox(container);
            combo->addItems(setting.options);
            editor = combo;
        } else if (type == QLatin1String("number")
                   || type == QLatin1String("integer")) {
            if (isIntegral(setting.defaultValue)) {
                auto* spin = new QSpinBox(container);
                spin->setRange(-1000000000, 1000000000);
                editor = spin;
            } else {
                auto* spin = new QDoubleSpinBox(container);
                spin->setRange(-1000000000.0, 1000000000.0);
                spin->setDecimals(4);
                editor = spin;
            }
        } else if (type == QLatin1String("path")) {
            auto* row = new QWidget(container);
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(4);
            auto* line = new QLineEdit(row);
            auto* browse = new QPushButton(tr("Browse…"), row);
            rowLayout->addWidget(line, 1);
            rowLayout->addWidget(browse, 0);
            QObject::connect(browse, &QPushButton::clicked, row,
                             [this, line, label = setting.label] {
                                 const QString chosen =
                                     QFileDialog::getOpenFileName(
                                         this, tr("Select %1").arg(label),
                                         line->text());
                                 if (!chosen.isEmpty()) {
                                     line->setText(chosen);
                                 }
                             });
            editor = line;
            field.row = row;
        } else {
            auto* line = new QLineEdit(container);
            editor = line;
        }

        if (editor == nullptr) {
            editor = new QLabel(tr("(not editable in this host)"), container);
        }
        field.editor = editor;
        editor->setObjectName(QStringLiteral("pluginSettings.%1").arg(setting.key));
        if (!setting.description.isEmpty()) {
            editor->setToolTip(setting.description);
        }
        if (field.row == nullptr) {
            field.row = editor;
        } else if (auto* line = qobject_cast<QLineEdit*>(editor)) {
            // Keep the objectName on the line edit; the row is only the
            // composite widget added to the form.
            line->setObjectName(
                QStringLiteral("pluginSettings.%1").arg(setting.key));
        }

        const QVariant stored = valueFor(
            setting.key, setting.defaultValue.toVariant());
        setEditorValue(field, stored);

        auto* label = new QLabel(setting.label, container);
        if (!setting.description.isEmpty()) {
            label->setToolTip(setting.description);
        }
        form_->addRow(label, field.row);
    }

    scroll->setWidget(container);
    root->addWidget(scroll, 1);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel
            | QDialogButtonBox::RestoreDefaults,
        this);
    buttons->setObjectName(QStringLiteral("pluginSettingsButtons"));
    connect(buttons, &QDialogButtonBox::accepted, this,
            &PluginSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this,
            &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults),
            &QPushButton::clicked, this,
            &PluginSettingsDialog::restoreDefaults);
    root->addWidget(buttons);
}

void PluginSettingsDialog::applyDefault(Field& field)
{
    if (field.editor == nullptr) {
        return;
    }
    const QVariant value = field.setting.defaultValue.toVariant();
    if (auto* check = qobject_cast<QCheckBox*>(field.editor)) {
        check->setChecked(value.toBool());
    } else if (auto* spin = qobject_cast<QSpinBox*>(field.editor)) {
        spin->setValue(value.toInt());
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(field.editor)) {
        spin->setValue(value.toDouble());
    } else if (auto* combo = qobject_cast<QComboBox*>(field.editor)) {
        const int index = combo->findText(value.toString());
        if (index >= 0) {
            combo->setCurrentIndex(index);
        }
    } else if (auto* line = qobject_cast<QLineEdit*>(field.editor)) {
        line->setText(value.toString());
    }
}

void PluginSettingsDialog::restoreDefaults()
{
    for (Field& field : fields_) {
        applyDefault(field);
    }
}

QVariant PluginSettingsDialog::currentValue(const Field& field) const
{
    if (auto* check = qobject_cast<QCheckBox*>(field.editor)) {
        return check->isChecked();
    }
    if (auto* spin = qobject_cast<QSpinBox*>(field.editor)) {
        return spin->value();
    }
    if (auto* spin = qobject_cast<QDoubleSpinBox*>(field.editor)) {
        return spin->value();
    }
    if (auto* combo = qobject_cast<QComboBox*>(field.editor)) {
        return combo->currentText();
    }
    if (auto* line = qobject_cast<QLineEdit*>(field.editor)) {
        return line->text();
    }
    return {};
}

void PluginSettingsDialog::accept()
{
    for (const Field& field : fields_) {
        if (field.editor == nullptr) {
            continue;
        }
        const QString type = field.setting.type.toLower();
        if (type != QLatin1String("boolean") && type != QLatin1String("number")
            && type != QLatin1String("integer")
            && type != QLatin1String("enum") && type != QLatin1String("path")
            && type != QLatin1String("string")) {
            continue;
        }
        setValueFor(field.setting.key, currentValue(field));
    }
    QDialog::accept();
}

}  // namespace LightCpp::App
