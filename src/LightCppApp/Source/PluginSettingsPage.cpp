#include "LightCpp/App/PluginSettingsPage.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace LightCpp::App {

PluginSettingsPage::PluginSettingsPage(
    LightCpp::Plugin::PluginSettingsSchema schema, const QJsonObject& values,
    QWidget* parent)
    : QWidget(parent), schema_(std::move(schema))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    // Fields that name an executable (toolRole is set) are collected into one
    // group per language page instead of staying scattered through the
    // language's other groups. The group is deliberately not called
    // "Toolchains": the reusable compiler/toolchain registry lives with the
    // C/C++ Toolchain page and "Kits" selects it; these fields only override
    // single executables for this language.
    LightCpp::Plugin::PluginSettingGroup toolchains;
    toolchains.title = tr("Executable overrides");
    toolchains.description =
        tr("Optional per-tool executable paths that override the active kit's "
           "toolchain and PATH for this language. Leave empty to use the kit.");
    for (LightCpp::Plugin::PluginSettingGroup& group : schema_.groups) {
        QList<LightCpp::Plugin::PluginSettingField> kept;
        for (const LightCpp::Plugin::PluginSettingField& field : group.fields) {
            if (!field.toolRole.isEmpty()) {
                toolchains.fields.append(field);
            } else {
                kept.append(field);
            }
        }
        group.fields = kept;
    }
    if (!toolchains.fields.isEmpty()) {
        schema_.groups.append(toolchains);
    }

    for (const LightCpp::Plugin::PluginSettingGroup& group : schema_.groups) {
        if (group.fields.isEmpty()) {
            continue;
        }
        layout->addWidget(buildGroup(group));
    }
    layout->addStretch(1);

    // Restore stored values now that every row exists.
    for (const Row& row : rows_) {
        const QString value = LightCpp::Plugin::settingValue(values, row.field);
        if (auto* check = qobject_cast<QCheckBox*>(row.editor); check != nullptr) {
            check->setChecked(value.compare(QLatin1String("true"),
                                            Qt::CaseInsensitive) == 0);
            continue;
        }
        if (auto* combo = qobject_cast<QComboBox*>(row.editor); combo != nullptr) {
            const int index = combo->findText(value);
            combo->setCurrentIndex(index >= 0 ? index : 0);
            continue;
        }
        if (auto* spin = qobject_cast<QSpinBox*>(row.editor); spin != nullptr) {
            spin->setValue(value.toInt());
            continue;
        }
        if (auto* keys = qobject_cast<QKeySequenceEdit*>(row.editor);
            keys != nullptr) {
            keys->setKeySequence(
                QKeySequence(value, QKeySequence::PortableText));
            continue;
        }
        if (auto* text = qobject_cast<QPlainTextEdit*>(row.editor); text != nullptr) {
            text->setPlainText(value);
            continue;
        }
        if (auto* line = row.editor->findChild<QLineEdit*>(); line != nullptr) {
            line->setText(value);
            continue;
        }
        if (auto* line = qobject_cast<QLineEdit*>(row.editor); line != nullptr) {
            line->setText(value);
        }
    }
}

QWidget* PluginSettingsPage::buildGroup(
    const LightCpp::Plugin::PluginSettingGroup& group)
{
    auto* box = new QGroupBox(group.title, this);
    auto* layout = new QVBoxLayout(box);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(6);
    if (!group.description.isEmpty()) {
        auto* description = new QLabel(group.description, box);
        description->setWordWrap(true);
        QFont font = description->font();
        font.setPointSizeF(font.pointSizeF() * 0.92);
        description->setFont(font);
        description->setStyleSheet(QStringLiteral("color: #666;"));
        layout->addWidget(description);
    }
    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(6);
    for (const LightCpp::Plugin::PluginSettingField& field : group.fields) {
        const QString value =
            LightCpp::Plugin::settingValue(QJsonObject{}, field);
        QWidget* editor = buildField(field, value);
        if (editor == nullptr) {
            continue;
        }
        form->addRow(field.label, editor);
        rows_.append(Row{field, editor});
    }
    layout->addLayout(form);
    return box;
}

QWidget* PluginSettingsPage::buildField(
    const LightCpp::Plugin::PluginSettingField& field, const QString& value)
{
    Q_UNUSED(value)  // filled from the stored object after construction
    const QString kind = field.kind.toLower();

    if (kind == QLatin1String("bool")) {
        auto* check = new QCheckBox(this);
        if (!field.tooltip.isEmpty()) {
            check->setToolTip(field.tooltip);
        }
        return check;
    }
    if (kind == QLatin1String("enum")) {
        auto* combo = new QComboBox(this);
        combo->addItems(field.options);
        if (!field.tooltip.isEmpty()) {
            combo->setToolTip(field.tooltip);
        }
        return combo;
    }
    if (kind == QLatin1String("int")) {
        auto* spin = new QSpinBox(this);
        spin->setRange(0, 1000000);
        return spin;
    }
    if (kind == QLatin1String("shortcut")) {
        auto* edit = new QKeySequenceEdit(this);
        if (!field.tooltip.isEmpty()) {
            edit->setToolTip(field.tooltip);
        }
        return edit;
    }
    if (kind == QLatin1String("multiline")) {
        auto* edit = new QPlainTextEdit(this);
        edit->setFixedHeight(76);
        edit->setPlaceholderText(field.placeholder);
        if (!field.tooltip.isEmpty()) {
            edit->setToolTip(field.tooltip);
        }
        return edit;
    }

    auto* line = new QLineEdit(this);
    line->setPlaceholderText(field.placeholder);
    if (!field.tooltip.isEmpty()) {
        line->setToolTip(field.tooltip);
    }
    if (kind == QLatin1String("password")) {
        line->setEchoMode(QLineEdit::Password);
    }
    if (kind != QLatin1String("path") && kind != QLatin1String("dir")) {
        return line;
    }

    // Path fields get a browse button; "dir" picks a folder, "path" a file.
    auto* container = new QWidget(this);
    auto* row = new QHBoxLayout(container);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);
    row->addWidget(line, 1);
    auto* browse = new QPushButton(QStringLiteral("…"), container);
    browse->setFixedWidth(28);
    browse->setToolTip(kind == QLatin1String("dir") ? tr("Choose a folder")
                                                    : tr("Choose a file"));
    row->addWidget(browse, 0);
    connect(browse, &QPushButton::clicked, this, [this, line, kind] {
        const QString start = QDir::fromNativeSeparators(line->text());
        const QString picked =
            kind == QLatin1String("dir")
                ? QFileDialog::getExistingDirectory(this, tr("Choose a folder"),
                                                    start)
                : QFileDialog::getOpenFileName(this, tr("Choose a file"), start);
        if (!picked.isEmpty()) {
            line->setText(QDir::toNativeSeparators(picked));
        }
    });
    if (!field.downloadUrl.isEmpty()) {
        auto* download = new QPushButton(tr("Download..."), container);
        download->setToolTip(
            tr("Download this tool. The IDE asks before opening the link and "
               "saves it under the executable's tools/ folder by default."));
        const QString suggested =
            field.key.section(QLatin1Char('.'), -1) + QStringLiteral(".zip");
        connect(download, &QPushButton::clicked, this,
                [this, url = field.downloadUrl, suggested] {
                    emit downloadRequested(url, suggested);
                });
        row->addWidget(download, 0);
    }
    return container;
}

QJsonObject PluginSettingsPage::values() const
{
    QJsonObject object;
    for (const Row& row : rows_) {
        if (auto* check = qobject_cast<QCheckBox*>(row.editor);
            check != nullptr) {
            object.insert(row.field.key, check->isChecked());
            continue;
        }
        if (auto* combo = qobject_cast<QComboBox*>(row.editor);
            combo != nullptr) {
            object.insert(row.field.key, combo->currentText());
            continue;
        }
        if (auto* spin = qobject_cast<QSpinBox*>(row.editor); spin != nullptr) {
            object.insert(row.field.key, spin->value());
            continue;
        }
        if (auto* keys = qobject_cast<QKeySequenceEdit*>(row.editor);
            keys != nullptr) {
            object.insert(row.field.key,
                          keys->keySequence().toString(
                              QKeySequence::PortableText));
            continue;
        }
        if (auto* text = qobject_cast<QPlainTextEdit*>(row.editor);
            text != nullptr) {
            object.insert(row.field.key, text->toPlainText());
            continue;
        }
        if (auto* line = row.editor->findChild<QLineEdit*>(); line != nullptr) {
            object.insert(row.field.key, line->text());
            continue;
        }
        if (auto* line = qobject_cast<QLineEdit*>(row.editor); line != nullptr) {
            object.insert(row.field.key, line->text());
        }
    }
    return object;
}

}  // namespace LightCpp::App
