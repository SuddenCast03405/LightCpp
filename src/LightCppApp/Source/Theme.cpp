// Theme — full-token appearance model implementation.

#include "LightCpp/App/Theme.hpp"

#include "LightCpp/Settings/SettingsStore.hpp"

#include <QAction>
#include <QApplication>
#include <QColorDialog>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <memory>

namespace LightCpp::App::Theme {
namespace {

QString themePath()
{
    return QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
        .filePath(QStringLiteral("theme.json"));
}

QColor paletteColor(const QString& role)
{
    const QPalette palette = QApplication::palette();
    if (role == QLatin1String("base")) return palette.color(QPalette::Base);
    if (role == QLatin1String("alternateBase")) {
        return palette.color(QPalette::AlternateBase);
    }
    if (role == QLatin1String("text")) return palette.color(QPalette::Text);
    if (role == QLatin1String("button")) return palette.color(QPalette::Button);
    if (role == QLatin1String("buttonText")) {
        return palette.color(QPalette::ButtonText);
    }
    if (role == QLatin1String("highlight")) {
        return palette.color(QPalette::Highlight);
    }
    if (role == QLatin1String("highlightedText")) {
        return palette.color(QPalette::HighlightedText);
    }
    if (role == QLatin1String("mid")) return palette.color(QPalette::Mid);
    if (role == QLatin1String("dark")) return palette.color(QPalette::Dark);
    if (role == QLatin1String("shadow")) return palette.color(QPalette::Shadow);
    if (role == QLatin1String("toolTipBase")) {
        return palette.color(QPalette::ToolTipBase);
    }
    if (role == QLatin1String("toolTipText")) {
        return palette.color(QPalette::ToolTipText);
    }
    if (role == QLatin1String("link")) return palette.color(QPalette::Link);
    return palette.color(QPalette::Window);
}

QColor fallback(QColor color, const QColor& other)
{
    return color.isValid() ? color : other;
}

}  // namespace

const QList<ColorToken>& colorTokens()
{
    static const QList<ColorToken> tokens = {
        // --- base surfaces -------------------------------------------------
        {QStringLiteral("window"), QStringLiteral("Window background"),
         QStringLiteral("Base surfaces"), QStringLiteral("window")},
        {QStringLiteral("windowText"), QStringLiteral("Window text"),
         QStringLiteral("Base surfaces"), QStringLiteral("text")},
        {QStringLiteral("base"), QStringLiteral("Input / list background"),
         QStringLiteral("Base surfaces"), QStringLiteral("base")},
        {QStringLiteral("alternateBase"), QStringLiteral("Alternate row"),
         QStringLiteral("Base surfaces"), QStringLiteral("alternateBase")},
        {QStringLiteral("text"), QStringLiteral("Input / list text"),
         QStringLiteral("Base surfaces"), QStringLiteral("text")},
        {QStringLiteral("border"), QStringLiteral("Borders"),
         QStringLiteral("Base surfaces"), QStringLiteral("mid")},
        {QStringLiteral("accent"), QStringLiteral("Accent"),
         QStringLiteral("Base surfaces"), QStringLiteral("highlight")},
        // --- regions --------------------------------------------------------
        {QStringLiteral("menuBarBackground"), QStringLiteral("Menu bar background"),
         QStringLiteral("Regions"), QStringLiteral("window")},
        {QStringLiteral("menuBarText"), QStringLiteral("Menu bar text"),
         QStringLiteral("Regions"), QStringLiteral("text")},
        {QStringLiteral("toolBarBackground"), QStringLiteral("Tool bar background"),
         QStringLiteral("Regions"), QStringLiteral("window")},
        {QStringLiteral("toolBarText"), QStringLiteral("Tool bar text"),
         QStringLiteral("Regions"), QStringLiteral("text")},
        {QStringLiteral("statusBarBackground"),
         QStringLiteral("Status bar background"), QStringLiteral("Regions"),
         QStringLiteral("window")},
        {QStringLiteral("statusBarText"), QStringLiteral("Status bar text"),
         QStringLiteral("Regions"), QStringLiteral("text")},
        {QStringLiteral("sidebarBackground"), QStringLiteral("Sidebar background"),
         QStringLiteral("Regions"), QStringLiteral("window")},
        {QStringLiteral("sidebarText"), QStringLiteral("Sidebar text"),
         QStringLiteral("Regions"), QStringLiteral("text")},
        {QStringLiteral("editorBackground"), QStringLiteral("Editor background"),
         QStringLiteral("Regions"), QStringLiteral("base")},
        {QStringLiteral("editorText"), QStringLiteral("Editor text"),
         QStringLiteral("Regions"), QStringLiteral("text")},
        {QStringLiteral("outputBackground"), QStringLiteral("Output background"),
         QStringLiteral("Regions"), QStringLiteral("base")},
        {QStringLiteral("outputText"), QStringLiteral("Output text"),
         QStringLiteral("Regions"), QStringLiteral("text")},
        {QStringLiteral("dialogBackground"), QStringLiteral("Dialog background"),
         QStringLiteral("Regions"), QStringLiteral("window")},
        // --- tabs ------------------------------------------------------------
        {QStringLiteral("tabBarBackground"), QStringLiteral("Tab bar background"),
         QStringLiteral("Tabs"), QStringLiteral("window")},
        {QStringLiteral("tabBarSelected"), QStringLiteral("Selected tab"),
         QStringLiteral("Tabs"), QStringLiteral("base")},
        {QStringLiteral("tabBarText"), QStringLiteral("Tab text"),
         QStringLiteral("Tabs"), QStringLiteral("text")},
        // --- buttons ---------------------------------------------------------
        {QStringLiteral("buttonBackground"), QStringLiteral("Button background"),
         QStringLiteral("Buttons"), QStringLiteral("button")},
        {QStringLiteral("buttonText"), QStringLiteral("Button text"),
         QStringLiteral("Buttons"), QStringLiteral("buttonText")},
        {QStringLiteral("buttonHover"), QStringLiteral("Button hover"),
         QStringLiteral("Buttons"), QStringLiteral("alternateBase")},
        {QStringLiteral("primaryButtonBackground"),
         QStringLiteral("Primary button background"), QStringLiteral("Buttons"),
         QStringLiteral("highlight")},
        {QStringLiteral("primaryButtonText"), QStringLiteral("Primary button text"),
         QStringLiteral("Buttons"), QStringLiteral("highlightedText")},
        {QStringLiteral("dangerButtonBackground"),
         QStringLiteral("Danger button background"), QStringLiteral("Buttons"),
         QStringLiteral("highlight")},
        {QStringLiteral("dangerButtonText"), QStringLiteral("Danger button text"),
         QStringLiteral("Buttons"), QStringLiteral("highlightedText")},
        // --- selection / hover ----------------------------------------------
        {QStringLiteral("selectionBackground"),
         QStringLiteral("Selection background"), QStringLiteral("Selection"),
         QStringLiteral("highlight")},
        {QStringLiteral("selectionText"), QStringLiteral("Selection text"),
         QStringLiteral("Selection"), QStringLiteral("highlightedText")},
        {QStringLiteral("hoverBackground"), QStringLiteral("Hover background"),
         QStringLiteral("Selection"), QStringLiteral("alternateBase")},
        // --- tooltips --------------------------------------------------------
        {QStringLiteral("toolTipBackground"), QStringLiteral("Tooltip background"),
         QStringLiteral("Tooltips"), QStringLiteral("toolTipBase")},
        {QStringLiteral("toolTipText"), QStringLiteral("Tooltip text"),
         QStringLiteral("Tooltips"), QStringLiteral("toolTipText")},
    };
    return tokens;
}

Tokens defaults()
{
    Tokens tokens;
    for (const ColorToken& token : colorTokens()) {
        tokens.colors.insert(token.key, paletteColor(token.paletteRole));
    }
    return tokens;
}

Tokens load()
{
    Tokens tokens = defaults();
    QFile file(themePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return tokens;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonObject colors = root.value(QStringLiteral("colors")).toObject();
    for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
        const QColor color(it.value().toString());
        if (color.isValid()) {
            tokens.colors.insert(it.key(), color);
        }
    }
    const QJsonObject icons =
        root.value(QStringLiteral("actionIcons")).toObject();
    for (auto it = icons.constBegin(); it != icons.constEnd(); ++it) {
        const QString path = it.value().toString();
        if (!path.isEmpty()) {
            tokens.actionIcons.insert(it.key(), path);
        }
    }
    return tokens;
}

void save(const Tokens& tokens)
{
    QJsonObject colors;
    for (auto it = tokens.colors.constBegin(); it != tokens.colors.constEnd();
         ++it) {
        colors.insert(it.key(), it.value().name(QColor::HexArgb));
    }
    QJsonObject icons;
    for (auto it = tokens.actionIcons.constBegin();
         it != tokens.actionIcons.constEnd(); ++it) {
        if (!it.value().isEmpty()) {
            icons.insert(it.key(), it.value());
        }
    }
    QJsonObject root;
    root.insert(QStringLiteral("type"), QStringLiteral("theme"));
    root.insert(QStringLiteral("colors"), colors);
    root.insert(QStringLiteral("actionIcons"), icons);
    LightCpp::Settings::SettingsStore::writeDocument(
        themePath(), QJsonDocument(root));
}

QString styleSheet(const Tokens& tokens)
{
    const auto c = [&tokens](const char* key, const QColor& other) {
        return fallback(tokens.colors.value(QLatin1String(key)), other).name();
    };
    const QColor window = fallback(tokens.colors.value(QStringLiteral("window")),
                                   paletteColor(QStringLiteral("window")));
    const QColor text = fallback(tokens.colors.value(QStringLiteral("text")),
                                 paletteColor(QStringLiteral("text")));
    const QColor base = fallback(tokens.colors.value(QStringLiteral("base")),
                                 paletteColor(QStringLiteral("base")));

    QString qss;
    qss += QStringLiteral(
        "QMainWindow, QDialog { background: %1; color: %2; }\n"
        "QMenuBar { background: %3; color: %4; }\n"
        "QMenuBar::item:selected { background: %5; color: %4; }\n"
        "QMenu { background: %6; color: %7; border: 1px solid %8; }\n"
        "QMenu::item:selected { background: %5; }\n"
        "QToolBar { background: %9; color: %10; border: none; }\n"
        "QToolButton { color: %10; }\n"
        "QStatusBar { background: %11; color: %12; }\n"
        "QTabWidget::pane { border: 1px solid %8; }\n"
        "QTabBar::tab { background: %13; color: %14; padding: 6px 10px; }\n"
        "QTabBar::tab:selected { background: %15; }\n"
        "QPushButton { background: %16; color: %17; border: 1px solid %8; "
        "border-radius: 4px; padding: 4px 10px; }\n"
        "QPushButton:hover { background: %18; }\n"
        "QPushButton:disabled { color: %8; }\n"
        "QPushButton[role=\"primary\"] { background: %19; color: %20; }\n"
        "QPushButton[role=\"danger\"] { background: %21; color: %22; }\n"
        "QLineEdit, QPlainTextEdit, QTextEdit, QSpinBox, QDoubleSpinBox, "
        "QComboBox, QKeySequenceEdit { background: %23; color: %24; "
        "border: 1px solid %8; border-radius: 3px; "
        "selection-background-color: %25; selection-color: %26; }\n"
        "QTreeView, QListView, QTableView { background: %6; color: %7; "
        "alternate-background-color: %27; border: 1px solid %8; "
        "selection-background-color: %25; selection-color: %26; }\n"
        "QHeaderView::section { background: %16; color: %17; "
        "border: 1px solid %8; padding: 3px; }\n"
        "QToolTip { background: %28; color: %29; border: 1px solid %8; }\n"
        "QWidget#sideTabs { background: %30; color: %31; }\n"
        "QWidget#sideTabs QTabBar::tab { background: %30; color: %31; }\n"
        "QWidget#outputPanel { background: %32; color: %33; }\n"
        "QPlainTextEdit#outputText { background: %32; color: %33; }\n")
        .arg(c("window", window))                       // 1
        .arg(c("windowText", text))                     // 2
        .arg(c("menuBarBackground", window))            // 3
        .arg(c("menuBarText", text))                    // 4
        .arg(c("hoverBackground", paletteColor(QStringLiteral("alternateBase"))))  // 5
        .arg(c("base", base))                           // 6
        .arg(c("text", text))                           // 7
        .arg(c("border", paletteColor(QStringLiteral("mid"))))  // 8
        .arg(c("toolBarBackground", window))            // 9
        .arg(c("toolBarText", text))                    // 10
        .arg(c("statusBarBackground", window))          // 11
        .arg(c("statusBarText", text))                  // 12
        .arg(c("tabBarBackground", window))             // 13
        .arg(c("tabBarText", text))                     // 14
        .arg(c("tabBarSelected", base))                 // 15
        .arg(c("buttonBackground", paletteColor(QStringLiteral("button"))))  // 16
        .arg(c("buttonText", paletteColor(QStringLiteral("buttonText"))))    // 17
        .arg(c("buttonHover", paletteColor(QStringLiteral("alternateBase"))))// 18
        .arg(c("primaryButtonBackground", paletteColor(QStringLiteral("highlight"))))  // 19
        .arg(c("primaryButtonText", paletteColor(QStringLiteral("highlightedText"))))   // 20
        .arg(c("dangerButtonBackground", paletteColor(QStringLiteral("highlight"))))    // 21
        .arg(c("dangerButtonText", paletteColor(QStringLiteral("highlightedText"))))     // 22
        .arg(c("editorBackground", base))               // 23
        .arg(c("editorText", text))                     // 24
        .arg(c("selectionBackground", paletteColor(QStringLiteral("highlight"))))  // 25
        .arg(c("selectionText", paletteColor(QStringLiteral("highlightedText"))))  // 26
        .arg(c("alternateBase", paletteColor(QStringLiteral("alternateBase"))))    // 27
        .arg(c("toolTipBackground", paletteColor(QStringLiteral("toolTipBase"))))  // 28
        .arg(c("toolTipText", paletteColor(QStringLiteral("toolTipText"))))        // 29
        .arg(c("sidebarBackground", window))            // 30
        .arg(c("sidebarText", text))                    // 31
        .arg(c("outputBackground", base))               // 32
        .arg(c("outputText", text));                    // 33
    return qss;
}

void apply(QApplication* app, const Tokens& tokens)
{
    if (app == nullptr) {
        return;
    }
    app->setStyleSheet(styleSheet(tokens));
    // Per-action icon overrides are looked up by objectName. Top-level
    // windows are not QObject children of QApplication, so walk them.
    QList<QAction*> actions = app->findChildren<QAction*>();
    for (QWidget* window : app->topLevelWidgets()) {
        actions.append(window->findChildren<QAction*>());
    }
    for (QAction* action : actions) {
        if (action == nullptr) {
            continue;
        }
        const QString objectName = action->objectName();
        if (objectName.isEmpty()) {
            continue;
        }
        const QString path = tokens.actionIcons.value(objectName);
        if (!path.isEmpty()) {
            action->setIcon(QIcon(path));
        }
    }
}

Tokens applyStored(QApplication* app)
{
    const Tokens tokens = load();
    apply(app, tokens);
    return tokens;
}

QWidget* createSettingsPage(QWidget* parent)
{
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    auto* intro = new QLabel(
        QObject::tr("Every region and action icon is a separate token. Changes "
                    "apply immediately and are saved to theme.json."),
        page);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto tokens = std::make_shared<Tokens>(load());

    auto* colors = new QTableWidget(colorTokens().size(), 2, page);
    colors->setHorizontalHeaderLabels(
        {QObject::tr("Token"), QObject::tr("Colour")});
    colors->verticalHeader()->setVisible(false);
    colors->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    colors->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    colors->setEditTriggers(QAbstractItemView::NoEditTriggers);
    colors->setSelectionMode(QAbstractItemView::NoSelection);
    int row = 0;
    for (const ColorToken& token : colorTokens()) {
        colors->setItem(row, 0,
                        new QTableWidgetItem(QStringLiteral("%1 — %2")
                                                 .arg(token.group, token.label)));
        colors->setItem(row, 1, new QTableWidgetItem(token.key));
        row++;
    }
    layout->addWidget(colors, 1);

    auto* buttons = new QGridLayout;
    const auto pickColor = [colors, tokens](int tableRow) {
        const ColorToken& token = colorTokens().at(tableRow);
        const QColor initial = tokens->colors.value(token.key);
        const QColor chosen = QColorDialog::getColor(
            initial, colors, QObject::tr("Choose %1").arg(token.label));
        if (!chosen.isValid()) {
            return;
        }
        tokens->colors.insert(token.key, chosen);
        save(*tokens);
        apply(qobject_cast<QApplication*>(QApplication::instance()), *tokens);
        auto* item = colors->item(tableRow, 1);
        if (item != nullptr) {
            item->setText(QStringLiteral("%1  (%2)")
                              .arg(token.key, chosen.name()));
            item->setBackground(chosen);
        }
    };
    QObject::connect(colors, &QTableWidget::cellDoubleClicked, colors,
                     [pickColor](int r, int) { pickColor(r); });
    colors->setToolTip(QObject::tr("Double-click a row to choose a colour."));

    auto* reset = new QPushButton(QObject::tr("Reset to defaults"), page);
    QObject::connect(reset, &QPushButton::clicked, page, [colors, tokens, page] {
        *tokens = defaults();
        save(*tokens);
        apply(qobject_cast<QApplication*>(QApplication::instance()), *tokens);
        for (int r = 0; r < colors->rowCount(); ++r) {
            const ColorToken& token = colorTokens().at(r);
            auto* item = colors->item(r, 1);
            if (item != nullptr) {
                item->setText(token.key);
            }
        }
        page->update();
    });
    buttons->addWidget(reset, 0, 0);

    auto* iconsGroup = new QGroupBox(
        QObject::tr("Action icons"), page);
    auto* iconsLayout = new QVBoxLayout(iconsGroup);
    auto* iconTable = new QTableWidget(0, 3, iconsGroup);
    iconTable->setHorizontalHeaderLabels(
        {QObject::tr("Action"), QObject::tr("Text"), QObject::tr("Icon")});
    iconTable->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::Stretch);
    iconTable->verticalHeader()->setVisible(false);
    iconTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    const QList<QAction*> actionList = [] {
        QList<QAction*> list;
        if (QApplication* app = qobject_cast<QApplication*>(QApplication::instance())) {
            list = app->findChildren<QAction*>();
            for (QWidget* window : app->topLevelWidgets()) {
                list.append(window->findChildren<QAction*>());
            }
        }
        return list;
    }();
    for (QAction* action : actionList) {
        if (action->objectName().isEmpty()) {
            continue;
        }
        const int r = iconTable->rowCount();
        iconTable->insertRow(r);
        iconTable->setItem(r, 0, new QTableWidgetItem(action->objectName()));
        iconTable->setItem(r, 1, new QTableWidgetItem(action->text()));
        const QString stored =
            tokens->actionIcons.value(action->objectName());
        iconTable->setItem(r, 2, new QTableWidgetItem(
                                    stored.isEmpty()
                                        ? QObject::tr("(default)")
                                        : stored));
    }
    iconsLayout->addWidget(iconTable, 1);
    auto* iconButtons = new QGridLayout;
    auto* setIcon = new QPushButton(QObject::tr("Choose icon..."), iconsGroup);
    auto* clearIcon = new QPushButton(QObject::tr("Clear icon"), iconsGroup);
    iconButtons->addWidget(setIcon, 0, 0);
    iconButtons->addWidget(clearIcon, 0, 1);
    iconsLayout->addLayout(iconButtons);
    QObject::connect(setIcon, &QPushButton::clicked, iconsGroup,
                     [iconTable, tokens] {
                         const int r = iconTable->currentRow();
                         if (r < 0) {
                             return;
                         }
                         const QString actionName =
                             iconTable->item(r, 0)->text();
                         const QString path = QFileDialog::getOpenFileName(
                             iconTable, QObject::tr("Choose an icon"), QString(),
                             QObject::tr("Images (*.svg *.png *.ico *.xpm);;All files (*)"));
                         if (path.isEmpty()) {
                             return;
                         }
                         tokens->actionIcons.insert(actionName, path);
                         save(*tokens);
                         apply(qobject_cast<QApplication*>(QApplication::instance()),
                               *tokens);
                         iconTable->item(r, 2)->setText(path);
                     });
    QObject::connect(clearIcon, &QPushButton::clicked, iconsGroup,
                     [iconTable, tokens] {
                         const int r = iconTable->currentRow();
                         if (r < 0) {
                             return;
                         }
                         tokens->actionIcons.remove(iconTable->item(r, 0)->text());
                         save(*tokens);
                         iconTable->item(r, 2)->setText(QObject::tr("(default)"));
                     });
    layout->addWidget(iconsGroup, 1);
    layout->addLayout(buttons);
    return page;
}

}  // namespace LightCpp::App::Theme
