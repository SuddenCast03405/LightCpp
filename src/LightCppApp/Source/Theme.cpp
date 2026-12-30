// Theme — full-token appearance model implementation.

#include "LightCpp/App/Theme.hpp"

#include "LightCpp/Settings/SettingsStore.hpp"

#include <QAction>
#include <QApplication>
#include <QColorDialog>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QRegularExpression>
#include <algorithm>
#include <QIcon>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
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

const QString kDefaultThemeId = QStringLiteral("default");

/// The application palette and font Qt created at start-up (before any
/// theme was applied). Switching back to Default (system) restores them so
/// the whole application is once again painted by Qt's own style.
const QPalette& initialPalette()
{
    static const QPalette palette = QApplication::palette();
    return palette;
}

const QFont& initialFont()
{
    static const QFont font = QApplication::font();
    return font;
}

/// Per-action icon overrides: an action whose objectName is named in
/// `tokens.actionIcons` gets that icon; an action named nowhere keeps the
/// icon it was created with.
void applyActionIcons(QApplication* app, const Tokens& tokens)
{
    if (app == nullptr) {
        return;
    }
    // Top-level windows are not QObject children of QApplication, so walk
    // them too.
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

/// The built-in theme: always present, always derived from the palette.
ThemeEntry builtinTheme()
{
    ThemeEntry entry;
    entry.id = kDefaultThemeId;
    entry.name = QObject::tr("Default (system)");
    entry.tokens = defaults();
    return entry;
}

/// `base` when no theme uses it yet, else the first free "base-N".
QString uniqueId(const QList<ThemeEntry>& entries, const QString& base)
{
    const QString stem = base.trimmed().isEmpty() ? QStringLiteral("theme")
                                                  : base.trimmed();
    const auto taken = [&entries](const QString& id) {
        if (id == kDefaultThemeId) {
            return true;
        }
        for (const ThemeEntry& entry : entries) {
            if (entry.id == id) {
                return true;
            }
        }
        return false;
    };
    if (!taken(stem)) {
        return stem;
    }
    for (int suffix = 2;; ++suffix) {
        const QString candidate = QStringLiteral("%1-%2").arg(stem).arg(suffix);
        if (!taken(candidate)) {
            return candidate;
        }
    }
}

/// Stored overrides on top of defaults(), so a hand-written theme that names
/// only a few tokens still yields a complete set.
Tokens tokensFromJson(const QJsonObject& root)
{
    Tokens tokens = defaults();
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

ThemeEntry* findTheme(Store& store, const QString& id)
{
    for (ThemeEntry& entry : store.themes) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

/// Whether `id` is the built-in Default (system) theme. That theme means
/// "follow the platform": no stylesheet is loaded and the palette Qt created
/// for the current style stays in place, so buttons and every other control
/// are painted exactly as the system style paints them.
bool isSystemThemeId(const QString& id)
{
    return id.isEmpty() || id == kDefaultThemeId;
}

/// Apply one theme id to the running application. The single place that
/// decides whether a stylesheet is loaded at all:
///   * Default (system) → no QSS; the application palette goes back to the
///     one Qt started with (the previous theme may have replaced it);
///   * any other theme  → its generated stylesheet.
void applyThemeId(QApplication* app, const Store& store, const QString& id)
{
    if (app == nullptr) {
        return;
    }
    applyStoreWithFallback(app, store, id);
}

/// Apply the theme `id` of `store` to the running application. Default
/// (system) loads no stylesheet at all; every other theme loads its
/// generated one.
void applyStoreTheme(const Store& store, const QString& id)
{
    applyThemeId(qobject_cast<QApplication*>(QApplication::instance()), store,
                 id);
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

Store loadStore()
{
    Store store;
    store.themes.append(builtinTheme());
    store.currentId = kDefaultThemeId;

    QFile file(themePath());
    if (!file.open(QIODevice::ReadOnly)) {
        return store;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        return store;
    }
    const QJsonObject root = document.object();

    QList<ThemeEntry> loaded;
    QString preferred;
    const QJsonValue themes = root.value(QStringLiteral("themes"));
    if (themes.isArray()) {
        const QJsonArray themeArray = themes.toArray();
        for (const QJsonValue& value : themeArray) {
            if (!value.isObject()) {
                continue;
            }
            const QJsonObject object = value.toObject();
            const QString id = object.value(QStringLiteral("id")).toString();
            if (id.trimmed() == kDefaultThemeId) {
                continue;  // the built-in definition always wins
            }
            ThemeEntry entry;
            entry.id = id;
            entry.name = object.value(QStringLiteral("name")).toString();
            entry.tokens = tokensFromJson(object);
            loaded.append(entry);
        }
        preferred = root.value(QStringLiteral("current")).toString();
    } else if (root.contains(QStringLiteral("colors"))
               || root.contains(QStringLiteral("actionIcons"))) {
        // Legacy: one unnamed token set.
        ThemeEntry entry;
        entry.id = QStringLiteral("custom");
        entry.name = QStringLiteral("Custom");
        entry.tokens = tokensFromJson(root);
        loaded.append(entry);
        preferred = entry.id;
    } else {
        return store;
    }

    if (root.contains(QStringLiteral("renderMode"))) {
        store.renderMode = LightCpp::Plugin::windowRenderModeFromId(
            root.value(QStringLiteral("renderMode")).toString());
    }
    if (root.contains(QStringLiteral("windowOpacity"))) {
        store.windowOpacity = std::clamp(
            root.value(QStringLiteral("windowOpacity")).toDouble(1.0),
            0.1, 1.0);
    }
    if (root.contains(QStringLiteral("useCustomTitleBar"))) {
        store.useCustomTitleBar =
            root.value(QStringLiteral("useCustomTitleBar")).toBool(false);
    }
    if (root.contains(QStringLiteral("enableOsBlur"))) {
        store.enableOsBlur =
            root.value(QStringLiteral("enableOsBlur")).toBool(false);
    }
    if (root.value(QStringLiteral("surfaceStyles")).isObject()) {
        const QJsonObject surfaces =
            root.value(QStringLiteral("surfaceStyles")).toObject();
        for (auto it = surfaces.constBegin(); it != surfaces.constEnd(); ++it) {
            bool ok = false;
            const auto role =
                LightCpp::Plugin::surfaceRoleFromId(it.key(), &ok);
            if (ok && it.value().isObject()) {
                store.surfaceStyles.insert(
                    role, LightCpp::Plugin::SurfaceRoleStyle::fromJson(
                              it.value().toObject()));
            }
        }
    }
    if (loaded.isEmpty()) {
        return store;
    }

    for (const ThemeEntry& entry : loaded) {
        ThemeEntry normalized = entry;
        normalized.id = uniqueId(store.themes, entry.id);
        if (normalized.name.trimmed().isEmpty()) {
            normalized.name = normalized.id;
        }
        if (entry.id == preferred) {
            preferred = normalized.id;
        }
        store.themes.append(normalized);
    }
    if (!preferred.isEmpty() && preferred != store.currentId
        && findTheme(store, preferred) != nullptr) {
        store.currentId = preferred;
    }
    return store;
}

void saveStore(const Store& store)
{
    QJsonArray themes;
    const auto appendEntry = [&themes](const ThemeEntry& entry) {
        // The built-in theme follows the palette; its overrides never reach
        // the file.
        const Tokens tokens =
            entry.id == kDefaultThemeId ? defaults() : entry.tokens;
        QJsonObject colors;
        for (auto it = tokens.colors.constBegin();
             it != tokens.colors.constEnd(); ++it) {
            if (it.value().isValid()) {
                colors.insert(it.key(), it.value().name(QColor::HexArgb));
            }
        }
        QJsonObject icons;
        for (auto it = tokens.actionIcons.constBegin();
             it != tokens.actionIcons.constEnd(); ++it) {
            if (!it.value().isEmpty()) {
                icons.insert(it.key(), it.value());
            }
        }
        QJsonObject object;
        object.insert(QStringLiteral("id"), entry.id);
        object.insert(QStringLiteral("name"),
                      entry.name.trimmed().isEmpty() ? entry.id : entry.name);
        object.insert(QStringLiteral("colors"), colors);
        object.insert(QStringLiteral("actionIcons"), icons);
        themes.append(object);
    };
    appendEntry(builtinTheme());
    for (const ThemeEntry& entry : store.themes) {
        if (entry.id == kDefaultThemeId) {
            continue;
        }
        appendEntry(entry);
    }

    QJsonObject root;
    root.insert(QStringLiteral("type"), QStringLiteral("theme"));
    root.insert(QStringLiteral("current"),
                store.currentId.isEmpty() ? kDefaultThemeId : store.currentId);
    root.insert(QStringLiteral("themes"), themes);
    if (store.hasVisualOverrides()) {
        root.insert(QStringLiteral("renderMode"),
                    LightCpp::Plugin::windowRenderModeToId(store.renderMode));
        root.insert(QStringLiteral("windowOpacity"),
                    std::clamp(store.windowOpacity, 0.1, 1.0));
        root.insert(QStringLiteral("useCustomTitleBar"),
                    store.useCustomTitleBar);
        root.insert(QStringLiteral("enableOsBlur"), store.enableOsBlur);
        QJsonObject surfaces;
        for (auto it = store.surfaceStyles.constBegin();
             it != store.surfaceStyles.constEnd(); ++it) {
            if (it.value().hasCustomVisuals()) {
                surfaces.insert(
                    LightCpp::Plugin::surfaceRoleToId(it.key()),
                    it.value().toJson());
            }
        }
        if (!surfaces.isEmpty()) {
            root.insert(QStringLiteral("surfaceStyles"), surfaces);
        }
    }
    LightCpp::Settings::SettingsStore::writeDocument(
        themePath(), QJsonDocument(root));
}

Tokens tokensFor(const Store& store, const QString& id)
{
    if (id.isEmpty() || id == kDefaultThemeId) {
        return defaults();
    }
    for (const ThemeEntry& entry : store.themes) {
        if (entry.id == id) {
            return entry.tokens;
        }
    }
    return defaults();
}

Tokens load()
{
    const Store store = loadStore();
    return tokensFor(store, store.currentId);
}

void save(const Tokens& tokens)
{
    Store store = loadStore();
    if (ThemeEntry* entry = findTheme(store, store.currentId)) {
        entry->tokens = tokens;
    }
    saveStore(store);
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

QJsonObject tokenJson(const Tokens& tokens)
{
    QJsonObject out;
    for (auto it = tokens.colors.constBegin();
         it != tokens.colors.constEnd(); ++it) {
        if (it.value().isValid()) {
            out.insert(it.key(), it.value().name(QColor::HexArgb));
        }
    }
    return out;
}

QString sanitizeQssFragment(const QString& qss, QString* reason)
{
    const QString trimmed = qss.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.size() > 64 * 1024) {
        if (reason != nullptr) {
            *reason = QStringLiteral("QSS fragment exceeds 64 KiB limit");
        }
        return {};
    }
    // Reject remote or arbitrary file:// URL references.
    static const QRegularExpression kUnsafeUrl(
        QStringLiteral(R"(url\s*\(\s*['"]?\s*(?:https?|ftp|file):)"),
        QRegularExpression::CaseInsensitiveOption);
    if (kUnsafeUrl.match(trimmed).hasMatch()) {
        if (reason != nullptr) {
            *reason = QStringLiteral("Disallowed URL scheme in QSS fragment");
        }
        return {};
    }
    // Reject @import directives and unbalanced braces / unclosed comments.
    if (trimmed.contains(QStringLiteral("@import"), Qt::CaseInsensitive)) {
        if (reason != nullptr) {
            *reason = QStringLiteral("@import is not allowed in QSS fragments");
        }
        return {};
    }
    int braceDepth = 0;
    bool inComment = false;
    for (qsizetype i = 0; i < trimmed.size(); ++i) {
        const QChar c = trimmed.at(i);
        const QChar next = (i + 1 < trimmed.size()) ? trimmed.at(i + 1) : QChar();
        if (inComment) {
            if (c == QLatin1Char('*') && next == QLatin1Char('/')) {
                inComment = false;
                ++i;
            }
            continue;
        }
        if (c == QLatin1Char('/') && next == QLatin1Char('*')) {
            inComment = true;
            ++i;
            continue;
        }
        if (c == QLatin1Char('{')) {
            ++braceDepth;
        } else if (c == QLatin1Char('}')) {
            --braceDepth;
            if (braceDepth < 0) {
                if (reason != nullptr) {
                    *reason = QStringLiteral("Unbalanced '}' in QSS fragment");
                }
                return {};
            }
        }
    }
    if (inComment || braceDepth != 0) {
        if (reason != nullptr) {
            *reason = inComment
                          ? QStringLiteral("Unclosed comment in QSS fragment")
                          : QStringLiteral("Unbalanced '{' in QSS fragment");
        }
        return {};
    }
    return trimmed;
}

QString surfaceOverlayStyleSheet(const Store& store)
{
    if (!store.hasVisualOverrides()) {
        return {};
    }
    QStringList rules;
    // Standardized role selectors (UI-04 / UI-07)
    rules << QStringLiteral(
        "QLabel#gitHintLabel { color: palette(placeholder-text); }");
    rules << QStringLiteral(
        "QLabel#gitSectionLabel, QLabel#gitBranchLabel { font-weight: 600; }");
    rules << QStringLiteral(
        "QLabel#pluginCardTitle { font-weight: bold; }");
    rules << QStringLiteral(
        "QLabel#pluginChipLabel { color: white; border-radius: 7px; "
        "padding: 1px 8px; font-size: 11px; }");
    rules << QStringLiteral(
        "QFrame[toastCard=\"true\"] { background: palette(window); "
        "border: 1px solid palette(mid); border-radius: 6px; }");

    if (store.renderMode
        == LightCpp::Plugin::WindowRenderMode::BackdropTranslucentContentOpaque) {
        rules << QStringLiteral(
            "QMainWindow, QSplitter, QStackedWidget#outputStack, "
            "QWidget#outputPanel, QPlainTextEdit#outputText, "
            "QWidget#customTitleBar { background: transparent; }");
    }

    for (auto it = store.surfaceStyles.constBegin();
         it != store.surfaceStyles.constEnd(); ++it) {
        const auto& st = it.value();
        if (st.tintColor.isEmpty()) {
            continue;
        }
        const QColor color(st.tintColor);
        if (!color.isValid()) {
            continue;
        }
        const int alpha = qBound(0, static_cast<int>(st.clampedOpacity() * 255.0), 255);
        const QString rgba = QStringLiteral("rgba(%1, %2, %3, %4)")
                                 .arg(color.red())
                                 .arg(color.green())
                                 .arg(color.blue())
                                 .arg(alpha);
        switch (it.key()) {
        case LightCpp::Plugin::SurfaceRole::OutputText:
            rules << QStringLiteral("QPlainTextEdit#outputText { background: %1; }")
                         .arg(rgba);
            break;
        case LightCpp::Plugin::SurfaceRole::BottomPanel:
            rules << QStringLiteral("QWidget#outputPanel { background: %1; }")
                         .arg(rgba);
            break;
        case LightCpp::Plugin::SurfaceRole::TitleBar:
            rules << QStringLiteral("QWidget#customTitleBar { background: %1; }")
                         .arg(rgba);
            break;
        case LightCpp::Plugin::SurfaceRole::StatusBar:
            rules << QStringLiteral("QStatusBar { background: %1; }").arg(rgba);
            break;
        case LightCpp::Plugin::SurfaceRole::MenuBar:
            rules << QStringLiteral("QMenuBar { background: %1; }").arg(rgba);
            break;
        case LightCpp::Plugin::SurfaceRole::IconRail:
            rules << QStringLiteral("QWidget#sideTabs { background: %1; }")
                         .arg(rgba);
            break;
        default:
            break;
        }
    }
    return rules.join(QLatin1Char('\n'));
}

QString composeStyleSheet(const QString& baseQss,
                          const QString& overlayQss,
                          const QStringList& pluginQssFragments)
{
    QStringList parts;
    if (!baseQss.trimmed().isEmpty()) {
        parts.append(baseQss.trimmed());
    }
    if (!overlayQss.trimmed().isEmpty()) {
        parts.append(overlayQss.trimmed());
    }
    for (const QString& raw : pluginQssFragments) {
        const QString clean = sanitizeQssFragment(raw);
        if (!clean.isEmpty()) {
            parts.append(clean);
        }
    }
    return parts.join(QStringLiteral("\n\n"));
}

void apply(QApplication* app, const Tokens& tokens)
{
    if (app == nullptr) {
        return;
    }
    app->setStyleSheet(styleSheet(tokens));
    applyActionIcons(app, tokens);
}

bool applyStoreWithFallback(QApplication* app, const Store& store,
                            const QString& id,
                            const QStringList& pluginQssFragments,
                            QString* errorOut)
{
    if (app == nullptr) {
        return false;
    }
    QStringList rejected;
    QStringList accepted;
    for (const QString& raw : pluginQssFragments) {
        if (raw.trimmed().isEmpty()) {
            continue;
        }
        QString reason;
        const QString clean = sanitizeQssFragment(raw, &reason);
        if (clean.isEmpty()) {
            rejected.append(reason);
        } else {
            accepted.append(clean);
        }
    }
    const QString overlay = surfaceOverlayStyleSheet(store);
    if (isSystemThemeId(id)) {
        app->setPalette(initialPalette());
        app->setFont(initialFont());
        applyActionIcons(app, Tokens{});
        const QString merged = composeStyleSheet(QString(), overlay, accepted);
        app->setStyleSheet(merged);
    } else {
        const Tokens tokens = tokensFor(store, id);
        const QString base = styleSheet(tokens);
        const QString merged = composeStyleSheet(base, overlay, accepted);
        app->setStyleSheet(merged);
        applyActionIcons(app, tokens);
    }
    if (!rejected.isEmpty()) {
        if (errorOut != nullptr) {
            *errorOut = rejected.join(QStringLiteral("; "));
        }
        return false;
    }
    return true;
}

Tokens applyStored(QApplication* app)
{
    const Store store = loadStore();
    applyThemeId(app, store, store.currentId);
    return tokensFor(store, store.currentId);
}

QWidget* createSettingsPage(QWidget* parent)
{
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    auto* intro = new QLabel(
        QObject::tr("Themes are named token sets: pick one and it is applied "
                    "at once. Every edit is saved to theme.json."),
        page);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto store = std::make_shared<Store>(loadStore());

    auto* selectorRow = new QHBoxLayout;
    auto* selectorLabel = new QLabel(QObject::tr("Theme:"), page);
    auto* selector = new QComboBox(page);
    selectorRow->addWidget(selectorLabel);
    selectorRow->addWidget(selector, 1);
    layout->addLayout(selectorRow);

    auto* customTitleBar = new QCheckBox(
        QObject::tr("Use the custom title bar (frameless window)"), page);
    customTitleBar->setObjectName(QStringLiteral("themeCustomTitleBar"));
    customTitleBar->setChecked(store->useCustomTitleBar);
    layout->addWidget(customTitleBar);

    auto* themeButtons = new QGridLayout;
    auto* newTheme = new QPushButton(QObject::tr("New theme"), page);
    auto* duplicate = new QPushButton(QObject::tr("Duplicate"), page);
    auto* rename = new QPushButton(QObject::tr("Rename..."), page);
    auto* remove = new QPushButton(QObject::tr("Delete"), page);
    auto* reset = new QPushButton(QObject::tr("Reset to defaults"), page);
    themeButtons->addWidget(newTheme, 0, 0);
    themeButtons->addWidget(duplicate, 0, 1);
    themeButtons->addWidget(rename, 0, 2);
    themeButtons->addWidget(remove, 0, 3);
    themeButtons->addWidget(reset, 1, 0);
    layout->addLayout(themeButtons);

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
    colors->setToolTip(QObject::tr("Double-click a row to choose a colour."));
    layout->addWidget(colors, 1);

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
        iconTable->setItem(r, 2, new QTableWidgetItem());
    }
    iconsLayout->addWidget(iconTable, 1);
    auto* iconButtons = new QGridLayout;
    auto* setIcon = new QPushButton(QObject::tr("Choose icon..."), iconsGroup);
    auto* clearIcon = new QPushButton(QObject::tr("Clear icon"), iconsGroup);
    iconButtons->addWidget(setIcon, 0, 0);
    iconButtons->addWidget(clearIcon, 0, 1);
    iconsLayout->addLayout(iconButtons);
    layout->addWidget(iconsGroup, 1);

    // --- views over the selected theme --------------------------------------
    const auto refreshColors = [colors, store] {
        const Tokens tokens = tokensFor(*store, store->currentId);
        for (int r = 0; r < colors->rowCount(); ++r) {
            const ColorToken& token = colorTokens().at(r);
            auto* item = colors->item(r, 1);
            if (item == nullptr) {
                continue;
            }
            const QColor color = tokens.colors.value(token.key);
            if (!color.isValid()) {
                item->setText(token.key);
                continue;
            }
            item->setText(
                QStringLiteral("%1  (%2)").arg(token.key, color.name()));
            item->setBackground(color);
            item->setForeground(color.lightness() > 127 ? QColor(Qt::black)
                                                       : QColor(Qt::white));
        }
    };
    const auto refreshIcons = [iconTable, store] {
        const Tokens tokens = tokensFor(*store, store->currentId);
        for (int r = 0; r < iconTable->rowCount(); ++r) {
            auto* nameItem = iconTable->item(r, 0);
            auto* iconItem = iconTable->item(r, 2);
            if (nameItem == nullptr || iconItem == nullptr) {
                continue;
            }
            const QString path = tokens.actionIcons.value(nameItem->text());
            iconItem->setText(path.isEmpty() ? QObject::tr("(default)") : path);
        }
    };
    // The built-in theme cannot be renamed or deleted.
    const auto updateButtons = [store, rename, remove] {
        const bool editable = store->currentId != kDefaultThemeId;
        rename->setEnabled(editable);
        remove->setEnabled(editable);
    };
    const auto refreshAll = [refreshColors, refreshIcons, updateButtons] {
        refreshColors();
        refreshIcons();
        updateButtons();
    };
    const auto rebuildSelector = [selector, store] {
        const bool blocked = selector->blockSignals(true);
        selector->clear();
        for (const ThemeEntry& entry : store->themes) {
            selector->addItem(entry.name, entry.id);
        }
        const int index = selector->findData(store->currentId);
        selector->setCurrentIndex(index >= 0 ? index : 0);
        selector->blockSignals(blocked);
    };
    // Persist, and preview the result when the edited theme is selected.
    const auto commit = [store](const QString& editedId) {
        saveStore(*store);
        if (editedId == store->currentId) {
            applyStoreTheme(*store, editedId);
        }
    };

    QObject::connect(customTitleBar, &QCheckBox::toggled, page,
                     [store](bool checked) {
                         store->useCustomTitleBar = checked;
                         saveStore(*store);
                     });
    QObject::connect(selector, &QComboBox::currentIndexChanged, page,
                     [selector, store, refreshAll](int index) {
                         const QString id = selector->itemData(index).toString();
                         if (id.isEmpty() || id == store->currentId) {
                             return;
                         }
                         store->currentId = id;
                         saveStore(*store);
                         applyStoreTheme(*store, id);
                         refreshAll();
                     });
    QObject::connect(newTheme, &QPushButton::clicked, page,
                     [store, rebuildSelector, refreshAll] {
                         ThemeEntry entry;
                         entry.id = uniqueId(store->themes,
                                             QStringLiteral("theme"));
                         entry.name = QObject::tr("New theme");
                         entry.tokens = defaults();
                         store->themes.append(entry);
                         store->currentId = entry.id;
                         saveStore(*store);
                         applyStoreTheme(*store, entry.id);
                         rebuildSelector();
                         refreshAll();
                     });
    QObject::connect(duplicate, &QPushButton::clicked, page,
                     [store, rebuildSelector, refreshAll] {
                         const Tokens source =
                             tokensFor(*store, store->currentId);
                         QString sourceName = store->currentId;
                         if (const ThemeEntry* found =
                                 findTheme(*store, store->currentId)) {
                             sourceName = found->name;
                         }
                         ThemeEntry entry;
                         entry.id = uniqueId(store->themes,
                                             QStringLiteral("theme"));
                         entry.name = QObject::tr("%1 (copy)").arg(sourceName);
                         entry.tokens = source;
                         store->themes.append(entry);
                         store->currentId = entry.id;
                         saveStore(*store);
                         applyStoreTheme(*store, entry.id);
                         rebuildSelector();
                         refreshAll();
                     });
    QObject::connect(rename, &QPushButton::clicked, page,
                     [page, store, rebuildSelector] {
                         ThemeEntry* entry =
                             findTheme(*store, store->currentId);
                         if (entry == nullptr) {
                             return;
                         }
                         bool accepted = false;
                         const QString name = QInputDialog::getText(
                             page, QObject::tr("Rename theme"),
                             QObject::tr("Theme name:"), QLineEdit::Normal,
                             entry->name, &accepted);
                         if (!accepted || name.trimmed().isEmpty()) {
                             return;
                         }
                         entry->name = name.trimmed();
                         saveStore(*store);
                         rebuildSelector();
                     });
    QObject::connect(remove, &QPushButton::clicked, page,
                     [store, rebuildSelector, refreshAll] {
                         if (store->currentId == kDefaultThemeId) {
                             return;
                         }
                         for (int r = 0; r < store->themes.size(); ++r) {
                             if (store->themes.at(r).id == store->currentId) {
                                 store->themes.removeAt(r);
                                 break;
                             }
                         }
                         store->currentId = kDefaultThemeId;
                         saveStore(*store);
                         applyStoreTheme(*store, kDefaultThemeId);
                         rebuildSelector();
                         refreshAll();
                     });
    QObject::connect(reset, &QPushButton::clicked, page,
                     [store, refreshAll] {
                         ThemeEntry* entry =
                             findTheme(*store, store->currentId);
                         if (entry == nullptr) {
                             return;
                         }
                         entry->tokens = defaults();
                         saveStore(*store);
                         applyStoreTheme(*store, store->currentId);
                         refreshAll();
                     });
    QObject::connect(colors, &QTableWidget::cellDoubleClicked, colors,
                     [colors, store, refreshColors, commit](int row, int) {
                         if (row < 0 || row >= colorTokens().size()) {
                             return;
                         }
                         const ColorToken& token = colorTokens().at(row);
                         const QColor initial =
                             tokensFor(*store, store->currentId)
                                 .colors.value(token.key);
                         const QColor chosen = QColorDialog::getColor(
                             initial, colors,
                             QObject::tr("Choose %1").arg(token.label));
                         if (!chosen.isValid()) {
                             return;
                         }
                         ThemeEntry* entry =
                             findTheme(*store, store->currentId);
                         if (entry == nullptr) {
                             return;
                         }
                         entry->tokens.colors.insert(token.key, chosen);
                         commit(entry->id);
                         refreshColors();
                     });
    QObject::connect(setIcon, &QPushButton::clicked, iconsGroup,
                     [iconTable, store, refreshIcons, commit] {
                         const int r = iconTable->currentRow();
                         if (r < 0) {
                             return;
                         }
                         auto* nameItem = iconTable->item(r, 0);
                         ThemeEntry* entry =
                             findTheme(*store, store->currentId);
                         if (nameItem == nullptr || entry == nullptr) {
                             return;
                         }
                         const QString path = QFileDialog::getOpenFileName(
                             iconTable, QObject::tr("Choose an icon"), QString(),
                             QObject::tr("Images (*.svg *.png *.ico *.xpm);;All files (*)"));
                         if (path.isEmpty()) {
                             return;
                         }
                         entry->tokens.actionIcons.insert(nameItem->text(),
                                                         path);
                         commit(entry->id);
                         refreshIcons();
                     });
    QObject::connect(clearIcon, &QPushButton::clicked, iconsGroup,
                     [iconTable, store, refreshIcons, commit] {
                         const int r = iconTable->currentRow();
                         if (r < 0) {
                             return;
                         }
                         auto* nameItem = iconTable->item(r, 0);
                         ThemeEntry* entry =
                             findTheme(*store, store->currentId);
                         if (nameItem == nullptr || entry == nullptr) {
                             return;
                         }
                         entry->tokens.actionIcons.remove(nameItem->text());
                         commit(entry->id);
                         refreshIcons();
                     });

    rebuildSelector();
    refreshAll();
    return page;
}

}  // namespace LightCpp::App::Theme
