// LuaPluginHostTests — scripts become plugins: metadata, lifecycle hooks,
// the `ide` API and the sandbox budgets applying to callbacks.

#include "LightCpp/Lua/LuaPluginHost.hpp"

#include "LightCpp/Plugin/PluginManager.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QKeySequence>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <functional>
#include <utility>

namespace {

// --- settings stub helpers --------------------------------------------------
//
// The real host reads and writes JSON documents; the stub does the same
// thing in miniature so the tests exercise the same contract (dot paths, JSON
// text values, a writable layer distinct from the effective view) instead of
// a simplified one that would let a wrong conversion pass.

QStringList stubSplitPath(const QString& key)
{
    if (key.isEmpty()) {
        return {};
    }
    const QStringList parts = key.split(QLatin1Char('.'));
    for (const QString& part : parts) {
        if (part.isEmpty()) {
            return {};
        }
    }
    return parts;
}

QJsonValue stubParseJson(const QString& text)
{
    const QByteArray wrapped = QByteArray("[") + text.toUtf8() + "]";
    const QJsonDocument document = QJsonDocument::fromJson(wrapped);
    if (!document.isArray() || document.array().size() != 1) {
        return {};
    }
    return document.array().at(0);
}

QString stubCompactJson(const QJsonValue& value)
{
    if (value.isUndefined()) {
        return {};
    }
    const QByteArray text =
        QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(text.mid(1, text.size() - 2));
}

QJsonValue stubValueAtPath(const QJsonObject& root, const QStringList& path)
{
    // Undefined means "not found": a default-constructed QJsonValue is Null,
    // and Null is a legitimate setting value.
    QJsonValue current = root;
    for (const QString& segment : path) {
        if (!current.isObject()) {
            return QJsonValue(QJsonValue::Undefined);
        }
        const QJsonObject object = current.toObject();
        if (!object.contains(segment)) {
            return QJsonValue(QJsonValue::Undefined);
        }
        current = object.value(segment);
    }
    return current;
}

/// Rebuild from the leaf up: QJsonObject's non-const operator[] hands back a
/// proxy, not a reference, so a pointer into the document cannot be carried
/// down the levels. Copying each level is cheap — these documents are tiny
/// and implicitly shared.
void stubSetAtPath(QJsonObject& root, const QStringList& path,
                   const QJsonValue& value)
{
    if (path.isEmpty()) {
        return;
    }
    if (path.size() == 1) {
        root.insert(path.first(), value);
        return;
    }
    const QJsonValue existing = root.value(path.first());
    QJsonObject child = existing.isObject() ? existing.toObject()
                                            : QJsonObject();
    stubSetAtPath(child, path.mid(1), value);
    root.insert(path.first(), child);
}

void stubRemoveAtPath(QJsonObject& root, const QStringList& path)
{
    if (path.isEmpty()) {
        return;
    }
    if (path.size() == 1) {
        root.remove(path.first());
        return;
    }
    const QJsonValue existing = root.value(path.first());
    if (!existing.isObject()) {
        return;
    }
    QJsonObject child = existing.toObject();
    stubRemoveAtPath(child, path.mid(1));
    root.insert(path.first(), child);
}

bool stubIsWritablePath(const QStringList& path)
{
    if (path.isEmpty()) {
        return false;
    }
    if (path.size() == 1
        && (path.first() == QLatin1String("type")
            || path.first() == QLatin1String("id"))) {
        return false;
    }
    return path.first() != QLatin1String("plugins");
}

void stubCollectKeys(const QJsonObject& object, const QString& prefix,
                     QStringList& out)
{
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (prefix.isEmpty()
            && (it.key() == QLatin1String("type")
                || it.key() == QLatin1String("id"))) {
            continue;
        }
        const QString path = prefix.isEmpty()
                                 ? it.key()
                                 : prefix + QLatin1Char('.') + it.key();
        if (it.value().isObject() && !it.value().toObject().isEmpty()) {
            stubCollectKeys(it.value().toObject(), path, out);
        } else {
            out.append(path);
        }
    }
}

/// Objects merge field by field, everything else the overlay replaces — the
/// rule SettingsStore documents for its layers.
QJsonObject stubMerge(const QJsonObject& base, const QJsonObject& overlay)
{
    QJsonObject result = base;
    for (auto it = overlay.constBegin(); it != overlay.constEnd(); ++it) {
        const QJsonValue existing = result.value(it.key());
        if (existing.isObject() && it.value().isObject()) {
            result.insert(it.key(),
                          stubMerge(existing.toObject(), it.value().toObject()));
        } else {
            result.insert(it.key(), it.value());
        }
    }
    return result;
}

QStringList stubSettingKeys(const QJsonObject& object, const QString& prefix)
{
    QStringList keys;
    stubCollectKeys(object, prefix, keys);
    keys.sort();
    return keys;
}

/// Records everything a plugin does to the IDE — no widgets involved.
class StubServices final : public LightCpp::Plugin::IdeServices {
public:
    QStringList logs;
    QList<QString> commandIds;
    /// Owner names passed to removePluginCommands(), in order. A script that
    /// fails mid-load must be rolled back under its file stem: its command
    /// callbacks capture internals that die with the load scope, so a menu
    /// entry left behind points at freed memory.
    QStringList removedCommands;
    std::vector<std::function<void()>> callbacks;

    QString editorPath = QStringLiteral("E:/tmp/main.cpp");
    QString editorBuffer = QStringLiteral("int main() {}\n");
    QString menuFileTitle = QStringLiteral("&File");
    QString actionNewText = QStringLiteral("&New");

    // --- IdeServices -------------------------------------------------------
    void log(const QString& message) override { logs.append(message); }
    [[nodiscard]] QString activeEditorPath() const override { return editorPath; }
    [[nodiscard]] QString editorText() const override { return editorBuffer; }
    void setEditorText(const QString& text) override { editorBuffer = text; }
    void insertAtCursor(const QString& text) override { editorBuffer += text; }
    void gotoLine(int) override {}
    [[nodiscard]] QStringList actionIds() const override
    {
        return {QStringLiteral("actionNew")};
    }
    [[nodiscard]] QString actionText(const QString& id) const override
    {
        return id == QStringLiteral("actionNew") ? actionNewText : QString();
    }
    void setActionText(const QString& id, const QString& text) override
    {
        if (id == QStringLiteral("actionNew")) {
            actionNewText = text;
        }
    }
    [[nodiscard]] QStringList menuIds() const override
    {
        return {QStringLiteral("menuFile")};
    }
    [[nodiscard]] QString menuTitle(const QString& id) const override
    {
        return id == QStringLiteral("menuFile") ? menuFileTitle : QString();
    }
    void setMenuTitle(const QString& id, const QString& title) override
    {
        if (id == QStringLiteral("menuFile")) {
            menuFileTitle = title;
        }
    }
    // --- the icon / visibility additions -----------------------------------
    struct IconCall {
        QString id;
        QString file;
    };
    struct VisibleCall {
        QString id;
        bool visible;
    };
    QHash<QString, QString> shortcuts = {
        {QStringLiteral("actionNew"), QStringLiteral("Ctrl+N")},
    };
    QHash<QString, QString> toolTips = {
        {QStringLiteral("actionNew"), QStringLiteral("New file")},
    };
    /// Ids passed to setActionShortcut(), in order, so a refusal is visible.
    QStringList shortcutCalls;
    [[nodiscard]] QString actionShortcut(const QString& id) const override
    {
        return shortcuts.value(id);
    }
    void setActionShortcut(const QString& id, const QString& sequence) override
    {
        shortcutCalls.append(id);
        // Like the real host: an unparsable sequence is refused, because Qt
        // accepts it and silently binds nothing.
        const QKeySequence parsed(sequence);
        if (!sequence.isEmpty() && parsed.isEmpty()) {
            return;
        }
        if (shortcuts.contains(id)) {
            shortcuts.insert(id, parsed.toString(QKeySequence::PortableText));
        }
    }
    [[nodiscard]] QString actionToolTip(const QString& id) const override
    {
        return toolTips.value(id);
    }
    void setActionToolTip(const QString& id, const QString& text) override
    {
        if (!toolTips.contains(id)) {
            return;
        }
        // Like QAction: an empty tooltip is "unset", so Qt regenerates one
        // from the action's own text — with the mnemonic '&' stripped, and
        // without the shortcut appended.
        if (text.isEmpty()) {
            toolTips.insert(id, actionNewText.remove(QLatin1Char('&')));
            return;
        }
        toolTips.insert(id, text);
    }
    QList<IconCall> icons;
    QList<VisibleCall> visibilities;
    /// Ids passed to restoreActionIcon(), in order.
    QStringList restoredIcons;
    void setActionIcon(const QString& id, const QString& iconFile) override
    {
        icons.append(IconCall{id, iconFile});
    }
    void restoreActionIcon(const QString& id) override
    {
        restoredIcons.append(id);
    }
    // --- appearance --------------------------------------------------------
    QHash<QString, QColor> syntax = {
        {QStringLiteral("keyword"), QColor(0xCF, 0x6A, 0x6A)},
        {QStringLiteral("comment"), QColor(0x80, 0x80, 0x80)},
    };
    QString fontFamily = QStringLiteral("Cascadia Mono");
    double fontSize = 11.0;
    [[nodiscard]] QHash<QString, QColor> syntaxColors() const override
    {
        return syntax;
    }
    void setSyntaxColors(const QHash<QString, QColor>& colors) override
    {
        // Only roles this host knows, like the real one: an unknown name is
        // ignored rather than stored.
        for (auto it = colors.constBegin(); it != colors.constEnd(); ++it) {
            if (syntax.contains(it.key())) {
                syntax.insert(it.key(), it.value());
            }
        }
    }
    QColor editorBg = QColor(0xFF, 0xFF, 0xFF);
    QColor editorFg = QColor(0x00, 0x00, 0x00);
    [[nodiscard]] QColor editorBackground() const override { return editorBg; }
    [[nodiscard]] QColor editorForeground() const override { return editorFg; }
    void setEditorColors(const QColor& background,
                         const QColor& foreground) override
    {
        if (background.isValid()) {
            editorBg = background;
        }
        if (foreground.isValid()) {
            editorFg = foreground;
        }
    }
    // --- output channels ---------------------------------------------------
    QStringList outputChannels;
    QHash<QString, QString> outputChannelTitles;
    /// Every title ever given, so a check after close() can still see it.
    QHash<QString, QString> outputChannelTitlesSeen;
    QList<QString> appendedOutput;
    QStringList clearedOutput;
    QStringList shownOutput;
    QStringList closedOutput;
    [[nodiscard]] QStringList outputChannelIds() const override
    {
        return outputChannels;
    }
    bool openOutputChannel(const QString& pluginName, const QString& id,
                           const QString& title) override
    {
        if (pluginName.isEmpty() || id.isEmpty()) {
            return false;
        }
        const QString key = pluginName + QLatin1Char('.') + id;
        if (outputChannels.contains(key)) {
            return false;
        }
        outputChannels.append(key);
        outputChannelTitles.insert(key, title);
        outputChannelTitlesSeen.insert(key, title);
        return true;
    }
    void appendOutput(const QString& pluginName, const QString& id,
                      const QString& text) override
    {
        const QString key = pluginName + QLatin1Char('.') + id;
        // Like the real host: writing to a channel that is not open is
        // ignored, so a script logging after close() cannot take the IDE down.
        if (!outputChannels.contains(key)) {
            return;
        }
        appendedOutput.append(key + QLatin1Char('=') + text);
    }
    void clearOutputChannel(const QString& pluginName,
                            const QString& id) override
    {
        const QString key = pluginName + QLatin1Char('.') + id;
        if (outputChannels.contains(key)) {
            clearedOutput.append(key);
        }
    }
    void showOutputChannel(const QString& pluginName,
                           const QString& id) override
    {
        const QString key = pluginName + QLatin1Char('.') + id;
        if (outputChannels.contains(key)) {
            shownOutput.append(key);
        }
    }
    void closeOutputChannel(const QString& pluginName,
                            const QString& id) override
    {
        const QString key = pluginName + QLatin1Char('.') + id;
        closedOutput.append(key);
        // The IDE's own channels are not in this list, and neither is another
        // plugin's: closing them is refused.
        outputChannels.removeAll(key);
        outputChannelTitles.remove(key);
    }
    // --- editor options ----------------------------------------------------
    QStringList editorOptions = {QStringLiteral("syntaxHighlighting"),
                                 QStringLiteral("semanticHighlighting"),
                                 QStringLiteral("longLinesWrap"),
                                 QStringLiteral("showWhitespaces"),
                                 QStringLiteral("showIndentGuides")};
    QHash<QString, bool> editorOptionState = {
        {QStringLiteral("syntaxHighlighting"), true},
        {QStringLiteral("semanticHighlighting"), true},
        {QStringLiteral("longLinesWrap"), false},
        {QStringLiteral("showWhitespaces"), false},
        {QStringLiteral("showIndentGuides"), false},
    };
    /// Names passed to setEditorOption() that the host does not know.
    QStringList refusedEditorOptions;
    [[nodiscard]] QStringList editorOptionNames() const override
    {
        return editorOptions;
    }
    [[nodiscard]] bool editorOption(const QString& name) const override
    {
        return editorOptionState.value(name, false);
    }
    void setEditorOption(const QString& name, bool enabled) override
    {
        // Like the real host: an unknown option is ignored, not stored.
        if (!editorOptionState.contains(name)) {
            refusedEditorOptions.append(name);
            return;
        }
        editorOptionState.insert(name, enabled);
    }
    QStringList panels = {QStringLiteral("side.explorer"),
                          QStringLiteral("output")};
    QHash<QString, bool> panelVisibility = {
        {QStringLiteral("side.explorer"), true},
        {QStringLiteral("output"), true},
    };
    [[nodiscard]] QStringList panelIds() const override { return panels; }
    [[nodiscard]] bool panelVisible(const QString& id) const override
    {
        return panelVisibility.value(id, false);
    }
    void setPanelVisible(const QString& id, bool visible) override
    {
        // Like the real host: an id it does not know is ignored, not added.
        if (panelVisibility.contains(id)) {
            panelVisibility.insert(id, visible);
        }
    }
    // --- menu bar / tool bar order ----------------------------------------
    QStringList menuBar = {QStringLiteral("menuFile"), QStringLiteral("menuEdit"),
                           QStringLiteral("menuProject"), QStringLiteral("menuHelp")};
    QStringList toolBar = {QStringLiteral("actionNew"), QStringLiteral("actionOpen"),
                           QStringLiteral("actionSave"),
                           QStringLiteral("actionCompile")};
    /// Every order ever asked for, so a refusal is visible afterwards.
    QStringList menuBarOrderCalls;
    QStringList toolBarOrderCalls;
    /// Ids a request may not name, standing in for a nested submenu.
    QStringList unknownMenuBarIds = {QStringLiteral("menuFolding")};
    [[nodiscard]] QStringList menuBarIds() const override { return menuBar; }
    void setMenuBarOrder(const QStringList& ids) override
    {
        menuBarOrderCalls.append(ids.join(QLatin1Char(',')));
        // Like the real host: resolve everything first, move nothing if any
        // id is unknown or repeated. A partial reorder would leave the bar in
        // a state neither side asked for.
        QSet<QString> seen;
        for (const QString& id : ids) {
            if (!menuBar.contains(id) || unknownMenuBarIds.contains(id)
                || seen.contains(id)) {
                return;
            }
            seen.insert(id);
        }
        QStringList next = ids;
        for (const QString& id : menuBar) {
            if (!seen.contains(id)) {
                next.append(id);
            }
        }
        menuBar = next;
    }
    [[nodiscard]] QStringList toolBarActionIds() const override
    {
        return toolBar;
    }
    void setToolBarActionOrder(const QStringList& ids) override
    {
        toolBarOrderCalls.append(ids.join(QLatin1Char(',')));
        QSet<QString> seen;
        for (const QString& id : ids) {
            if (!toolBar.contains(id) || seen.contains(id)) {
                return;
            }
            seen.insert(id);
        }
        QStringList next = ids;
        for (const QString& id : toolBar) {
            if (!seen.contains(id)) {
                next.append(id);
            }
        }
        toolBar = next;
    }
    [[nodiscard]] QString editorFontFamily() const override { return fontFamily; }
    [[nodiscard]] double editorFontPointSize() const override { return fontSize; }
    void setEditorFont(const QString& family, double pointSize) override
    {
        fontFamily = family;
        fontSize = pointSize;
    }
    void setActionVisible(const QString& id, bool visible) override
    {
        visibilities.append(VisibleCall{id, visible});
    }
    // --- settings ----------------------------------------------------------
    //
    // Two real layers, the way SettingsStore has them: `baseLayer` is what a
    // lower layer or a struct default says, `ownLayer` is what the IDE itself
    // writes. Clearing a key from the own layer has to fall back to the base
    // one — a stub that simply deleted the key would let a broken unwind pass.
    QJsonObject baseLayer = {
        {QStringLiteral("type"), QStringLiteral("preferences")},
        {QStringLiteral("id"), QStringLiteral("global")},
        {QStringLiteral("files"),
         QJsonObject{{QStringLiteral("longLineMode"),
                      QStringLiteral("scroll")},
                     {QStringLiteral("showWhitespaces"), false}}},
        {QStringLiteral("general"),
         QJsonObject{{QStringLiteral("autoSave"), false},
                     {QStringLiteral("autoSaveSeconds"), 30}}},
        {QStringLiteral("languageService"),
         QJsonObject{{QStringLiteral("clangd"),
                      QJsonObject{{QStringLiteral("completion"), true}}}}},
        {QStringLiteral("plugins"),
         QJsonObject{{QStringLiteral("disabled"), QJsonArray{}}}},
    };
    /// Starts empty, like a fresh install whose preferences.json has not been
    /// written yet — so every setting reads from the base layer until a
    /// plugin states one.
    QJsonObject ownLayer;
    /// Keys the host refused to write, in order.
    QStringList refusedSettings;
    /// Keys the host was asked to clear, in order.
    QStringList clearedSettings;

    /// The merged view: own layer on top of the base one, objects merged
    /// field by field, everything else replaced.
    [[nodiscard]] QJsonObject view() const
    {
        return stubMerge(baseLayer, ownLayer);
    }
    [[nodiscard]] QStringList settingKeys() const override
    {
        return stubSettingKeys(view(), QString());
    }
    [[nodiscard]] QString settingValue(const QString& key) const override
    {
        return stubCompactJson(
            stubValueAtPath(view(), stubSplitPath(key)));
    }
    [[nodiscard]] bool settingIsSet(const QString& key) const override
    {
        return !stubValueAtPath(ownLayer, stubSplitPath(key)).isUndefined();
    }
    bool setSettingValue(const QString& key, const QString& jsonValue) override
    {
        const QStringList path = stubSplitPath(key);
        if (path.isEmpty() || !stubIsWritablePath(path)) {
            refusedSettings.append(key);
            return false;
        }
        const QJsonValue value = stubParseJson(jsonValue);
        if (value.isUndefined()) {
            refusedSettings.append(key);
            return false;
        }
        stubSetAtPath(ownLayer, path, value);
        return true;
    }
    bool clearSettingValue(const QString& key) override
    {
        const QStringList path = stubSplitPath(key);
        if (path.isEmpty() || !stubIsWritablePath(path)) {
            refusedSettings.append(key);
            return false;
        }
        clearedSettings.append(key);
        stubRemoveAtPath(ownLayer, path);
        return true;
    }
    // --- status bar -------------------------------------------------------
    struct StatusCall {
        QString id;
        bool visible;
    };
    QStringList statusIds = {QStringLiteral("file"), QStringLiteral("cursor"),
                             QStringLiteral("encoding")};
    QHash<QString, QString> statusTexts = {
        {QStringLiteral("file"), QStringLiteral("main.cpp")},
        {QStringLiteral("cursor"), QStringLiteral("Ln 1, Col 1")},
        {QStringLiteral("encoding"), QStringLiteral("UTF-8")},
    };
    /// Ids the host refuses to write: the drop-downs show a choice the user
    /// made, so overwriting the text would fight the selection.
    QStringList unwritableStatusIds = {QStringLiteral("encoding")};
    QHash<QString, bool> statusVisibility = {
        {QStringLiteral("file"), true},
        {QStringLiteral("cursor"), true},
        {QStringLiteral("encoding"), true},
    };
    QList<StatusCall> statusVisibilityCalls;
    QStringList addedStatusItems;
    QStringList removedStatusItems;
    QString currentMessage;
    bool barVisible = true;

    [[nodiscard]] bool statusBarVisible() const override { return barVisible; }
    void setStatusBarVisible(bool visible) override { barVisible = visible; }
    [[nodiscard]] QString statusMessage() const override { return currentMessage; }
    void showStatusMessage(const QString& text, int) override
    {
        currentMessage = text;
    }
    void clearStatusMessage() override { currentMessage.clear(); }
    [[nodiscard]] QStringList statusItemIds() const override { return statusIds; }
    [[nodiscard]] QString statusItemText(const QString& id) const override
    {
        return statusTexts.value(id);
    }
    void setStatusItemText(const QString& id, const QString& text) override
    {
        // Like the real host: a drop-down is not writable, and an unknown id
        // is ignored rather than created.
        if (statusTexts.contains(id)
            && !unwritableStatusIds.contains(id)) {
            statusTexts.insert(id, text);
        }
    }
    [[nodiscard]] bool statusItemVisible(const QString& id) const override
    {
        return statusVisibility.value(id, false);
    }
    void setStatusItemVisible(const QString& id, bool visible) override
    {
        statusVisibilityCalls.append(StatusCall{id, visible});
        if (statusVisibility.contains(id)) {
            statusVisibility.insert(id, visible);
        }
    }
    bool addStatusItem(const QString& pluginName, const QString& id,
                       const QString& text, bool) override
    {
        if (pluginName.isEmpty() || id.isEmpty()) {
            return false;
        }
        const QString key = pluginName + QLatin1Char('.') + id;
        if (statusTexts.contains(key)) {
            return false;
        }
        statusIds.append(key);
        statusTexts.insert(key, text);
        statusVisibility.insert(key, true);
        addedStatusItems.append(key);
        return true;
    }
    void removeStatusItem(const QString& pluginName, const QString& id) override
    {
        const QString key = pluginName + QLatin1Char('.') + id;
        removedStatusItems.append(key);
        if (!addedStatusItems.contains(key)) {
            return;  // not this plugin's item; the host leaves it alone
        }
        addedStatusItems.removeAll(key);
        statusIds.removeAll(key);
        statusTexts.remove(key);
        statusVisibility.remove(key);
    }
    // --- layout -----------------------------------------------------------
    QStringList layouts = {QStringLiteral("main"), QStringLiteral("outer")};
    QHash<QString, QList<int>> layoutSizesState = {
        {QStringLiteral("main"), {260, 1020}},
        {QStringLiteral("outer"), {600, 190}},
    };
    /// How many panes each splitter has, so the stub can refuse a short list
    /// the way the real host does.
    QHash<QString, int> layoutPaneCount = {
        {QStringLiteral("main"), 2},
        {QStringLiteral("outer"), 2},
    };
    QStringList refusedLayouts;
    QString tabPosition = QStringLiteral("west");

    [[nodiscard]] QStringList layoutIds() const override { return layouts; }
    [[nodiscard]] QList<int> layoutSizes(const QString& id) const override
    {
        return layoutSizesState.value(id);
    }
    void setLayoutSizes(const QString& id, const QList<int>& sizes) override
    {
        if (!layoutSizesState.contains(id)
            || sizes.size() != layoutPaneCount.value(id, -1)) {
            refusedLayouts.append(id);
            return;
        }
        for (const int size : sizes) {
            if (size < 0) {
                refusedLayouts.append(id);
                return;
            }
        }
        layoutSizesState.insert(id, sizes);
    }
    [[nodiscard]] QString sidePanelTabPosition() const override
    {
        return tabPosition;
    }
    void setSidePanelTabPosition(const QString& position) override
    {
        static const QStringList known = {QStringLiteral("west"),
                                          QStringLiteral("north"),
                                          QStringLiteral("south"),
                                          QStringLiteral("east")};
        if (!known.contains(position)) {
            refusedLayouts.append(position);
            return;
        }
        tabPosition = position;
    }
    void registerCommand(const QString&, const QString& id, const QString&,
                         const QString&,
                         std::function<void()> callback) override
    {
        commandIds.append(id);
        callbacks.push_back(std::move(callback));
    }
    void removePluginCommands(const QString& pluginName) override
    {
        removedCommands.append(pluginName);
    }
    // --- dialog text maps ---------------------------------------------------
    /// Owner -> { English: replacement }, in submission order.
    QList<QString> widgetTextOwners;
    QHash<QString, QHash<QString, QString>> widgetTextMaps;
    QStringList removedWidgetTextOwners;
    bool setWidgetTexts(const QString& pluginName,
                        const QHash<QString, QString>& texts) override
    {
        // Like the real host: an empty map or a protected key is refused.
        if (pluginName.isEmpty() || texts.isEmpty()
            || texts.contains(QStringLiteral("(built-in default)"))) {
            return false;
        }
        if (!widgetTextOwners.contains(pluginName)) {
            widgetTextOwners.append(pluginName);
        }
        widgetTextMaps.insert(pluginName, texts);
        return true;
    }
    void removeWidgetTexts(const QString& pluginName) override
    {
        removedWidgetTextOwners.append(pluginName);
        widgetTextOwners.removeAll(pluginName);
        widgetTextMaps.remove(pluginName);
    }
};

/// Writes a script into a per-test directory and returns its full path.
QString writeScript(const QTemporaryDir& dir, const QString& fileName,
                    const QString& code)
{
    const QString path = dir.filePath(fileName);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return {};
    }
    file.write(code.toUtf8());
    return path;
}

LightCpp::Lua::SandboxLimits tightLimits()
{
    LightCpp::Lua::SandboxLimits limits;
    limits.instructionBudget = 1'000'000;
    limits.timeBudgetMs = 5'000;
    return limits;
}

}  // namespace

TEST(LuaPluginHost, ReadsMetadataAndRunsOnInit)
{
    StubServices services;
    const QTemporaryDir dir;

    const QString path = writeScript(dir, "meta.lua", R"lua(
plugin = { name = "TestPlugin", version = "9.9" }
function plugin.onInit()
    ide.log("hello from lua")
end
)lua");

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty())
        << loaded.error.toStdString();
    ASSERT_NE(loaded.plugin, nullptr);
    EXPECT_EQ(loaded.plugin->name(), QStringLiteral("TestPlugin"));
    EXPECT_EQ(loaded.plugin->version(), QStringLiteral("9.9"));

    // onInit runs at initialize, and ide.log landed in the stub.
    EXPECT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("hello from lua")));
}

TEST(LuaPluginHost, ExposesTheIdeApiWithDotInvocation)
{
    StubServices services;
    const QTemporaryDir dir;

    const QString path = writeScript(dir, "api.lua", R"lua(
plugin = { name = "api" }
function plugin.onInit()
    -- The shipped language pack's idiom: alias the namespace first, then call
    -- through the alias. Both hops are Lua table reads — the members are raw
    -- fields of the namespace table — so this has to keep working.
    local ui = ide.ui
    ui.setMenuTitle("menuFile", "文件")
    ui.setActionText("actionNew", "新建")
    ide.editor.insert("/* inserted */")
    local who = ide.editor.activePath()
    ide.log("path=" .. who)
    ide.log("title=" .. ui.menuTitle("menuFile"))
    ide.commands.register("greet", "Greet", function()
        ide.log("greeted")
    end)
end
)lua");

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_EQ(services.menuFileTitle, QStringLiteral("文件"));
    EXPECT_EQ(services.actionNewText, QStringLiteral("新建"));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("title=文件")));
    EXPECT_TRUE(services.editorBuffer.contains(QStringLiteral("/* inserted */")));
    EXPECT_TRUE(services.editorBuffer.contains(QStringLiteral("int main()")));
    ASSERT_EQ(services.commandIds.size(), 1);
    EXPECT_EQ(services.commandIds.first(), QStringLiteral("greet"));

    // Triggering the registered command runs the Lua callback, sandboxed.
    services.callbacks.front()();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("greeted")));
}

TEST(LuaPluginHost, SnippetsRegisterInsertingCommands)
{
    StubServices services;
    const QTemporaryDir dir;

    const QString path = writeScript(dir, "snippets.lua", R"lua(
plugin = { name = "snip" }
function plugin.onInit()
    ide.snippets.register("forloop", "for i = 1, 10 do\n\t\nend\n")
end
)lua");

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    ASSERT_EQ(services.commandIds.size(), 1);
    EXPECT_EQ(services.commandIds.first(), QStringLiteral("snippet.forloop"));

    services.callbacks.front()();
    EXPECT_TRUE(services.editorBuffer.contains(
        QStringLiteral("for i = 1, 10 do")));
}

TEST(LuaPluginHost, PrintingWithoutServicesIsHarmless)
{
    const QTemporaryDir dir;

    // print runs at load *and* from the lifecycle hook; both go through the
    // same sink. R2-49: the sink dereferenced the services pointer the host
    // was called with, unlike every other ide.* entry point, so a script
    // loaded without services died on its first print.
    const QString path = writeScript(dir, "noisy.lua", R"lua(
plugin = { name = "noisy" }
print("at load")
function plugin.onInit()
    print("during onInit", 42)
end
)lua");

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, nullptr,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_NE(loaded.plugin, nullptr);
    EXPECT_EQ(loaded.plugin->name(), QStringLiteral("noisy"));
    EXPECT_TRUE(loaded.plugin->initialize(nullptr));
    // The sandbox's own sink still has to work with services present.
    StubServices services;
    const QString other = writeScript(dir, "noisy2.lua", R"lua(
plugin = { name = "noisy2" }
print("with services")
)lua");
    auto second = LightCpp::Lua::LuaPluginHost::loadPlugin(other, &services,
                                                           tightLimits());
    ASSERT_TRUE(second.error.isEmpty()) << second.error.toStdString();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("[lua print] with services")));
}

TEST(LuaPluginHost, SnippetsStopFiringAfterShutdown)
{
    StubServices services;
    const QTemporaryDir dir;

    const QString path = writeScript(dir, "snip.lua", R"lua(
plugin = { name = "snip" }
function plugin.onInit()
    ide.snippets.register("after", "/* after */")
end
)lua");

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    ASSERT_EQ(services.callbacks.size(), 1);
    services.callbacks.front()();
    EXPECT_TRUE(services.editorBuffer.contains(QStringLiteral("/* after */")));

    // R2-49: a snippet callback needs nothing from the Lua state, so it kept
    // writing through the IDE services after the plugin was gone — the
    // command entry may still be resident when the host unloads.
    const qsizetype before = services.editorBuffer.size();
    loaded.plugin->shutdown();
    services.callbacks.front()();
    EXPECT_EQ(services.editorBuffer.size(), before);
}

TEST(LuaPluginHost, ASecondRewriteIsRestoredToTheFirst)
{
    StubServices services;
    const QTemporaryDir dir;

    // Two language packs, the second loaded while the first is still active.
    const QString packA = writeScript(dir, "pack_a.lua", R"lua(
plugin = { name = "packA" }
function plugin.onInit()
    ide.ui.setMenuTitle("menuFile", "File A")
    ide.ui.setActionText("actionNew", "New A")
end
)lua");
    const QString packB = writeScript(dir, "pack_b.lua", R"lua(
plugin = { name = "packB" }
function plugin.onInit()
    ide.ui.setMenuTitle("menuFile", "File B")
    ide.ui.setActionText("actionNew", "New B")
end
)lua");

    auto a = LightCpp::Lua::LuaPluginHost::loadPlugin(packA, &services,
                                                      tightLimits());
    ASSERT_TRUE(a.error.isEmpty()) << a.error.toStdString();
    ASSERT_TRUE(a.plugin->initialize(&services));
    EXPECT_EQ(services.menuFileTitle, QStringLiteral("File A"));

    auto b = LightCpp::Lua::LuaPluginHost::loadPlugin(packB, &services,
                                                      tightLimits());
    ASSERT_TRUE(b.error.isEmpty()) << b.error.toStdString();
    ASSERT_TRUE(b.plugin->initialize(&services));
    EXPECT_EQ(services.menuFileTitle, QStringLiteral("File B"));
    EXPECT_EQ(services.actionNewText, QStringLiteral("New B"));

    // Switching B off has to fall back to A, which is still loaded.
    // R2-49: B's rewrite was not recorded (the undo table remembered each id
    // only once), so unloading B left its texts in place — half the IDE in a
    // language pack that is no longer loaded.
    b.plugin->shutdown();
    EXPECT_EQ(services.menuFileTitle, QStringLiteral("File A"));
    EXPECT_EQ(services.actionNewText, QStringLiteral("New A"));

    // And A's own unload unwinds back to the original texts.
    a.plugin->shutdown();
    EXPECT_EQ(services.menuFileTitle, QStringLiteral("&File"));
    EXPECT_EQ(services.actionNewText, QStringLiteral("&New"));
}

TEST(LuaPluginHost, CallbacksRunInsideTheSandboxBudgets)
{
    StubServices services;
    const QTemporaryDir dir;

    LightCpp::Lua::SandboxLimits limits;
    limits.instructionBudget = 2'000'000;
    limits.timeBudgetMs = 30'000;  // the step counter is the bound here

    const QString path = writeScript(dir, "runaway.lua", R"lua(
plugin = { name = "runaway" }
function plugin.onInit()
    ide.commands.register("spin", "Spin", function()
        local t = 0
        while true do t = t + 1 end
    end)
end
)lua");

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           limits);
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // The infinite loop must come back under budget control, and the error
    // is reported instead of taking the process down.
    services.callbacks.front()();
    bool budgetError = false;
    for (const QString& line : services.logs) {
        if (line.contains(QStringLiteral("budget exceeded"))) {
            budgetError = true;
        }
    }
    EXPECT_TRUE(budgetError);
}

TEST(LuaPluginHost, BrokenScriptsAreRejectedWithReasons)
{
    StubServices services;
    const QTemporaryDir dir;

    const QString syntax = writeScript(dir, "broken.lua", "this is not ) lua");
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
        syntax, &services, tightLimits());
    EXPECT_TRUE(loaded.plugin == nullptr);
    EXPECT_TRUE(loaded.error.contains(QStringLiteral("script failed")));
    // The rollback: a script that dies mid-load may already have registered
    // menu entries (LuaPluginHost.cpp's `services->removePluginCommands(stem)`),
    // and those callbacks point into the load scope that is about to go away.
    // The stub used to be silent here, so this half of the fix had no
    // assertion at all.
    ASSERT_EQ(services.removedCommands.size(), 1);
    EXPECT_EQ(services.removedCommands.first(), QStringLiteral("broken"));

    const QString runtime = writeScript(
        dir, "runtime.lua",
        "plugin = { name = 'x' }\nerror('boom at load time')\n");
    auto failed = LightCpp::Lua::LuaPluginHost::loadPlugin(
        runtime, &services, tightLimits());
    EXPECT_TRUE(failed.plugin == nullptr);
    EXPECT_TRUE(failed.error.contains(QStringLiteral("boom at load time")));
    // Rolled back under the *file* stem, not under plugin.name — the name is
    // only known after the script has run, and this one never got that far.
    ASSERT_EQ(services.removedCommands.size(), 2);
    EXPECT_EQ(services.removedCommands.at(1), QStringLiteral("runtime"));
}

TEST(LuaPluginHost, DirectoryScanRegistersEveryScript)
{
    StubServices services;
    const QTemporaryDir dir;

    writeScript(dir, "aaa.lua", "plugin = { name = 'first' }\n");
    writeScript(dir, "bbb.lua", "plugin = { name = 'second' }\n");
    writeScript(dir, "ccc.lua", "not even close)\n");
    writeScript(dir, "notes.txt", "not a script at all\n");

    LightCpp::Plugin::PluginManager manager;
    const QStringList errors =
        LightCpp::Lua::LuaPluginHost::loadPluginsFromDirectory(
            dir.path(), &services, &manager, tightLimits());

    EXPECT_EQ(manager.loaded().size(), 2);  // aaa + bbb; ccc failed, txt skipped
    ASSERT_EQ(errors.size(), 1);
    EXPECT_TRUE(errors.first().startsWith(QStringLiteral("ccc.lua")));
    EXPECT_EQ(manager.loaded().first().name, QStringLiteral("first"));
    EXPECT_EQ(manager.loaded().at(1).name, QStringLiteral("second"));
}

TEST(LuaPluginHost, AMemberThatIsNotThereReadsAsNil)
{
    // The language pack probes for capabilities it may not have:
    // src/LightCppPlugins/lua/zh-cn.lua does `if type(ui.setWidgetTexts) ~= "function"
    // then ... log ... end`. The `ide` namespaces are LuaBridge namespaces,
    // whose __index is a metamethod, so that probe depends on the metamethod
    // answering nil instead of raising — a raise would turn every language
    // pack's capability check into a load failure.
    //
    // The "present" half is what keeps this test honest: an empty `ide.ui`
    // would satisfy a missing-member check all by itself.
    StubServices services;
    const QTemporaryDir dir;

    const QString path = writeScript(dir, "probe.lua", R"lua(
plugin = { name = "probe" }
function plugin.onInit()
    local ui = ide.ui
    ide.log("absent=" .. tostring(ui.setWidgetTextsThatDoesNotExist))
    ide.log("present=" .. type(ui.setMenuTitle))
    ide.log("top=" .. type(ide.noSuchMember))
    ide.log("log=" .. type(ide.log))
end
)lua");

    auto loaded =
        LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                 tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("absent=nil")))
        << services.logs.join(QStringLiteral(" | ")).toStdString();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("present=function")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("top=nil")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("log=function")));
}

TEST(LuaPluginHost, AnArgumentOfTheWrongTypeFailsTheScriptNotTheProcess)
{
    // LuaBridge raises a bad argument with lua_error, i.e. a longjmp out of
    // the C function, so it only stays inside the sandbox because every
    // entry point runs under pcall. That is the property this test holds
    // down: a script that hands `ide` a table gets a script error with a
    // line number, and the host survives to load the next plugin.
    //
    // It is also the one visible behaviour change of using typed arguments:
    // the hand-written closures ran every value through luaL_tolstring, so
    // this call used to succeed and quietly retitle a menu whose id was the
    // string "table: 0x...".
    StubServices services;
    const QTemporaryDir dir;

    const QString tableArg = writeScript(dir, "table_arg.lua", R"lua(
plugin = { name = "tableArg" }
ide.ui.setMenuTitle({}, "x")
)lua");
    auto first = LightCpp::Lua::LuaPluginHost::loadPlugin(
        tableArg, &services, tightLimits());
    EXPECT_TRUE(first.plugin == nullptr);
    EXPECT_TRUE(first.error.contains(QStringLiteral("script failed")))
        << first.error.toStdString();
    // The IDE was not touched on the way out.
    EXPECT_EQ(services.menuFileTitle, QStringLiteral("&File"));

    const QString notAFunction = writeScript(dir, "not_fn.lua", R"lua(
plugin = { name = "notFn" }
ide.commands.register("id", "label", 42)
)lua");
    auto second = LightCpp::Lua::LuaPluginHost::loadPlugin(
        notAFunction, &services, tightLimits());
    EXPECT_TRUE(second.plugin == nullptr);
    EXPECT_TRUE(second.error.contains(
        QStringLiteral("expects (id, label, function)")))
        << second.error.toStdString();
    EXPECT_TRUE(services.commandIds.isEmpty());
}

TEST(LuaPluginHost, WritingToTheIdeNamespaceIsAScriptError)
{
    // A LuaBridge namespace answers __newindex with an error instead of
    // storing the value. That is a deliberate difference from the plain
    // tables this surface used to be: a typo such as
    // `ide.ui.setMenuTitel = ...` would otherwise create a field nobody
    // reads and fail silently. The error stays inside the sandbox's pcall,
    // so the script is rejected and the IDE keeps running.
    StubServices services;
    const QTemporaryDir dir;

    const QString path = writeScript(dir, "write.lua", R"lua(
plugin = { name = "write" }
ide.notARealMember = 1
)lua");

    auto loaded =
        LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                 tightLimits());
    EXPECT_TRUE(loaded.plugin == nullptr);
    EXPECT_TRUE(loaded.error.contains(QStringLiteral("script failed")))
        << loaded.error.toStdString();
}

// --- the language pack that ships with the IDE -----------------------------

TEST(LuaPluginHost, TheShippedLanguagePackLoadsAndRenamesTheUi)
{
    // Everything else in this file writes its own toy script, so nothing
    // proved that the file the build actually stages into dist/plugins/lua
    // loads at all — `zh-cn.lua` was only audited by reading it and by
    // running an equivalent script. It is the one plugin every user of the
    // Chinese build runs, and it is the only caller of the contract this
    // suite pins (the `local ui = ide.ui` alias, feature-detected
    // `type(ui.setWidgetTexts) ~= "function"`, menu/action ids by objectName).
    const QDir pluginDir(QStringLiteral(LIGHTCPP_LUA_PLUGIN_DIR));
    const QString path = pluginDir.filePath(QStringLiteral("zh-cn.lua"));
    ASSERT_TRUE(QFileInfo::exists(path))
        << "the language pack is missing from the source tree: "
        << path.toStdString();

    StubServices services;
    auto loaded =
        LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                 tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_NE(loaded.plugin, nullptr);
    EXPECT_EQ(loaded.plugin->name(), QStringLiteral("zh-CN 简体中文"));
    EXPECT_EQ(loaded.plugin->version(), QStringLiteral("1.1.0"));

    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // The two ids the stub knows about: an untranslated title here means
    // onInit ran but its writes went nowhere.
    EXPECT_EQ(services.menuFileTitle, QStringLiteral("文件(&F)"));
    EXPECT_EQ(services.actionNewText, QStringLiteral("新建(&N)"));
    EXPECT_TRUE(services.logs.join(QLatin1Char('\n'))
                    .contains(QStringLiteral("简体中文语言包已加载")))
        << services.logs.join(QLatin1Char('\n')).toStdString();

    // The settings-dialog table is now submitted through the capability the
    // pack feature-detects. The stub host accepts it; the real host applies
    // the map when it next constructs the dialog.
    EXPECT_TRUE(services.logs.join(QLatin1Char('\n'))
                    .contains(QStringLiteral("已提交")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
    EXPECT_FALSE(services.widgetTextOwners.isEmpty());
    EXPECT_EQ(services.widgetTextOwners.first(),
              QStringLiteral("zh-cn"));
}

// --- the enumeration and visual API (added so scripts stop guessing) -------

TEST(LuaPluginHost, ScriptsCanEnumerateActionAndMenuIds)
{
    // The language pack used to hard-code object names; the ones it got wrong
    // were silently dropped. With actionIds()/menuIds() a script can diff its
    // own table against the live IDE.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("enum.lua"),
                                     QStringLiteral(R"(
plugin = { name = "enum", version = "1.0" }
local actions, menus = 0, 0
for i, id in ipairs(ide.ui.actionIds()) do
    if id == "actionNew" then actions = actions + 1 end
end
for j, id in ipairs(ide.ui.menuIds()) do
    if id == "menuFile" then menus = menus + 1 end
end
ide.log("actions=" .. actions .. " menus=" .. menus)
)"));

    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    const QString joined = services.logs.join(QLatin1Char('\n'));
    EXPECT_TRUE(joined.contains(QStringLiteral("actions=1")));
    EXPECT_TRUE(joined.contains(QStringLiteral("menus=1")));
}

TEST(LuaPluginHost, IconPathsResolveAgainstTheScriptDirectory)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("icon.lua"),
                                     QStringLiteral(R"(
plugin = { name = "icon", version = "1.0" }
ide.ui.setActionIcon("actionNew", "icons/new.svg")
)"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_EQ(services.icons.size(), 1);
    EXPECT_EQ(services.icons.first().id, QStringLiteral("actionNew"));
    // A relative path becomes an absolute one under the script's directory.
    EXPECT_TRUE(QFileInfo(services.icons.first().file).isAbsolute())
        << services.icons.first().file.toStdString();
    EXPECT_TRUE(services.icons.first().file.endsWith(
        QStringLiteral("icons/new.svg")));
}

TEST(LuaPluginHost, HiddenActionsComeBackWhenThePluginIsShutDown)
{
    // Visibility now has a getter, so the journal stores the real prior
    // value and the replay restores that value rather than assuming visible.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("hide.lua"),
                                     QStringLiteral(R"(
plugin = { name = "hide", version = "1.0" }
ide.ui.setActionVisible("actionToggleOutput", false)
ide.ui.setActionIcon("actionNew", "")
)"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    ASSERT_EQ(services.visibilities.size(), 1);
    EXPECT_FALSE(services.visibilities.first().visible);

    loaded.plugin->shutdown();
    // One hide happened at load, one restore at shutdown.
    EXPECT_EQ(services.visibilities.size(), 2);
    EXPECT_TRUE(services.visibilities.last().visible);

    // The icon rewrite is undone through restoreActionIcon(), not by writing
    // an empty path back: the original is a theme icon only the host holds.
    ASSERT_EQ(services.restoredIcons.size(), 1);
    EXPECT_EQ(services.restoredIcons.first(), QStringLiteral("actionNew"));
}

TEST(LuaPluginHost, ScriptsCanRestoreIconAndWithdrawDialogTextsOnDemand)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("undo.lua"),
                                     QStringLiteral(R"(
plugin = { name = "undo", version = "1.0" }
ide.ui.restoreActionIcon("actionNew")
ide.ui.setWidgetTexts({ ["Settings"] = "设置" })
ide.ui.removeWidgetTexts()
)"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // The two bindings the language pack could not reach before: the icon
    // restore runs immediately, and the dialog map can be withdrawn without
    // waiting for shutdown.
    EXPECT_EQ(services.restoredIcons.size(), 1);
    EXPECT_EQ(services.restoredIcons.first(), QStringLiteral("actionNew"));
    EXPECT_EQ(services.removedWidgetTextOwners.size(), 1);
    EXPECT_EQ(services.removedWidgetTextOwners.first(), QStringLiteral("undo"));
    EXPECT_TRUE(services.widgetTextOwners.isEmpty());
}

// --- appearance: theme colours and the editor font -------------------------

TEST(LuaPluginHost, ScriptsCanReadAndRewriteTheSyntaxTable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("theme.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "theme", version = "1.0" }
local before = ide.ui.syntaxColors()
local seen = 0
for _, colour in pairs(before) do
    if type(colour) == "string" and string.sub(colour, 1, 1) == "#" then
        seen = seen + 1
    end
end
ide.log("roles=" .. seen)
ide.ui.setSyntaxColors({ keyword = "#ff0000", nosuchrole = "#00ff00" })
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();

    // Both stub roles came back as "#rrggbb" strings.
    EXPECT_TRUE(services.logs.join(QLatin1Char('\n'))
                    .contains(QStringLiteral("roles=2")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
    EXPECT_EQ(services.syntax.value(QStringLiteral("keyword")),
              QColor(0xFF, 0x00, 0x00));
    // An unknown role is ignored, not inserted and not fatal.
    EXPECT_FALSE(services.syntax.contains(QStringLiteral("nosuchrole")));
    // The role the script did not touch keeps its old colour.
    EXPECT_EQ(services.syntax.value(QStringLiteral("comment")),
              QColor(0x80, 0x80, 0x80));
}

TEST(LuaPluginHost, AThemeIsUndoneWhenThePluginShutsDown)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("undo-theme.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "undo-theme", version = "1.0" }
ide.ui.setSyntaxColors({ keyword = "#00ff00" })
ide.editor.setFont("Fira Code", 14)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_EQ(services.syntax.value(QStringLiteral("keyword")),
              QColor(0x00, 0xFF, 0x00));
    EXPECT_EQ(services.fontFamily, QStringLiteral("Fira Code"));
    EXPECT_DOUBLE_EQ(services.fontSize, 14.0);

    loaded.plugin->shutdown();

    // Both the theme and the font go back to what they were before.
    EXPECT_EQ(services.syntax.value(QStringLiteral("keyword")),
              QColor(0xCF, 0x6A, 0x6A));
    EXPECT_EQ(services.fontFamily, QStringLiteral("Cascadia Mono"));
    EXPECT_DOUBLE_EQ(services.fontSize, 11.0);
}

TEST(LuaPluginHost, SetSyntaxColorsRejectsANonTableWithoutCrashing)
{
    // The argument is checked in C code, so a wrong type has to be a Lua
    // error at the calling line — not a crash and not a silent no-op.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("bad-theme.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "bad-theme", version = "1.0" }
ide.ui.setSyntaxColors("not a table")
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    EXPECT_FALSE(loaded.error.isEmpty());
    EXPECT_TRUE(loaded.error.contains(QStringLiteral("table")))
        << loaded.error.toStdString();
}

TEST(LuaPluginHost, EditorPaperAndInkAreSettableAndUndone)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("paper.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "paper", version = "1.0" }
ide.log("bg=" .. ide.editor.background())
ide.editor.setColors("#1e1e1e", "#d4d4d4")
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // The getter reports the current paper as "#rrggbb".
    EXPECT_TRUE(services.logs.join(QLatin1Char('\n'))
                    .contains(QStringLiteral("bg=#ffffff")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
    EXPECT_EQ(services.editorBg, QColor(0x1E, 0x1E, 0x1E));
    EXPECT_EQ(services.editorFg, QColor(0xD4, 0xD4, 0xD4));

    loaded.plugin->shutdown();
    EXPECT_EQ(services.editorBg, QColor(0xFF, 0xFF, 0xFF));
    EXPECT_EQ(services.editorFg, QColor(0x00, 0x00, 0x00));
}

TEST(LuaPluginHost, PanelsCanBeListedHiddenAndRestored)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("panels.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "panels", version = "1.0" }
local ids = ide.ui.panelIds()
ide.log("panels=" .. #ids)
ide.ui.setPanelVisible("output", false)
ide.log("output=" .. tostring(ide.ui.panelVisible("output")))
ide.ui.setPanelVisible("no.such.panel", false)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    const QString joined = services.logs.join(QLatin1Char('\n'));
    EXPECT_TRUE(joined.contains(QStringLiteral("panels=2"))) << joined.toStdString();
    EXPECT_TRUE(joined.contains(QStringLiteral("output=false"))) << joined.toStdString();
    // An id the host does not know is a no-op, not a crash.
    EXPECT_FALSE(services.panelVisibility.contains(
        QStringLiteral("no.such.panel")));

    loaded.plugin->shutdown();
    // The panel the script hid comes back.
    EXPECT_TRUE(services.panelVisibility.value(QStringLiteral("output")));
}

TEST(LuaPluginHost, HidingTheSamePanelTwiceStillRestoresIt)
{
    // The journal records each id once: hiding twice must not leave two
    // restore steps that end up toggling the panel back to hidden.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("twice.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "twice", version = "1.0" }
ide.ui.setPanelVisible("output", false)
ide.ui.setPanelVisible("output", false)
ide.ui.setPanelVisible("side.explorer", false)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    loaded.plugin->shutdown();

    EXPECT_TRUE(services.panelVisibility.value(QStringLiteral("output")));
    EXPECT_TRUE(services.panelVisibility.value(QStringLiteral("side.explorer")));
}

// ---------------------------------------------------------------------------
// ide.settings — the preferences document by dot path
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, SettingsAreReadAsNativeLuaValues)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("read.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "read", version = "1.0" }
local s = ide.settings
ide.log("mode=" .. s.get("files.longLineMode"))
ide.log("autoSave=" .. tostring(s.get("general.autoSave")))
ide.log("seconds=" .. tostring(s.get("general.autoSaveSeconds")))
ide.log("secondsIsInt=" .. tostring(math.type(s.get("general.autoSaveSeconds")) == "integer"))
ide.log("completion=" .. tostring(s.get("languageService.clangd.completion")))
ide.log("missing=" .. tostring(s.get("no.such.key")))
ide.log("leaf=" .. type(s.get("files")))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // Values come back as Lua values, not as JSON text: no quotes around the
    // string, a real boolean, a real integer.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("mode=scroll")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("autoSave=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("seconds=30")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("secondsIsInt=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("completion=true")));
    // An unknown path is nil, not an error and not an empty string.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("missing=nil")));
    // A path that names a container rather than a leaf reads as a table.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("leaf=table")));
}

TEST(LuaPluginHost, SettingsAreWrittenFromNativeLuaValues)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("write.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "write", version = "1.0" }
local s = ide.settings
ide.log("setMode=" .. tostring(s.set("files.longLineMode", "wrap")))
ide.log("setBool=" .. tostring(s.set("files.showWhitespaces", true)))
ide.log("setInt=" .. tostring(s.set("general.autoSaveSeconds", 45)))
ide.log("setNested=" .. tostring(s.set("languageService.clangd.diagnostics", false)))
ide.log("setList=" .. tostring(s.set("general.recentFiles", { "a.cpp", "b.cpp" })))
ide.log("setMap=" .. tostring(s.set("run.terminals", { { id = "sh" } })))
ide.log("setNil=" .. tostring(s.set("shortcuts.clangd", nil)))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    for (const QString& line : services.logs) {
        EXPECT_FALSE(line.endsWith(QStringLiteral("=false"))) << line.toStdString();
    }
    // The host holds JSON; a whole number must not have become 45.0, which
    // some readers would take for a string and others for a float.
    EXPECT_EQ(services.view()
                  .value(QStringLiteral("files")).toObject()
                  .value(QStringLiteral("longLineMode")).toString(),
              QStringLiteral("wrap"));
    EXPECT_TRUE(services.view()
                    .value(QStringLiteral("files")).toObject()
                    .value(QStringLiteral("showWhitespaces")).toBool());
    EXPECT_EQ(services.view()
                  .value(QStringLiteral("general")).toObject()
                  .value(QStringLiteral("autoSaveSeconds")).toInt(),
              45);
    EXPECT_FALSE(services.view()
                     .value(QStringLiteral("languageService")).toObject()
                     .value(QStringLiteral("clangd")).toObject()
                     .value(QStringLiteral("diagnostics")).toBool());
    // A Lua array becomes a JSON array, a Lua map a JSON object — not both
    // turned into one or the other by accident.
    const QJsonArray recent = services.view()
                                  .value(QStringLiteral("general")).toObject()
                                  .value(QStringLiteral("recentFiles")).toArray();
    ASSERT_EQ(recent.size(), 2);
    EXPECT_EQ(recent.at(0).toString(), QStringLiteral("a.cpp"));
    const QJsonArray terminals = services.view()
                                     .value(QStringLiteral("run")).toObject()
                                     .value(QStringLiteral("terminals")).toArray();
    ASSERT_EQ(terminals.size(), 1);
    EXPECT_EQ(terminals.at(0).toObject().value(QStringLiteral("id")).toString(),
              QStringLiteral("sh"));
    // nil is JSON null, not "delete the key": that is what clear() is for.
    EXPECT_TRUE(services.view()
                    .value(QStringLiteral("shortcuts")).toObject()
                    .value(QStringLiteral("clangd")).isNull());
}

TEST(LuaPluginHost, SettingsEnumerateLeafPathsAndReportWhatIsStated)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("keys.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "keys", version = "1.0" }
local s = ide.settings
local keys = s.keys()
table.sort(keys)
ide.log("count=" .. #keys)
ide.log("hasMode=" .. tostring(table.concat(keys, "|")))
ide.log("statedBefore=" .. tostring(s.isSet("files.longLineMode")))
s.set("files.longLineMode", "wrap")
ide.log("statedAfter=" .. tostring(s.isSet("files.longLineMode")))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // Leaves only, header keys excluded, containers walked into.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("count=6")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("hasMode=files.longLineMode|files.showWhitespaces|"
                       "general.autoSave|general.autoSaveSeconds|"
                       "languageService.clangd.completion|plugins.disabled")));
    // A value can exist without the layer stating it — that is the whole
    // reason isSet() is a separate question from get().
    EXPECT_TRUE(services.logs.contains(QStringLiteral("statedBefore=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("statedAfter=true")));
}

TEST(LuaPluginHost, SettingsRefusePluginManagementAndHeaderWrites)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("refuse.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "refuse", version = "1.0" }
local s = ide.settings
ide.log("plugins=" .. tostring(s.set("plugins.disabled", { "lua/zh-cn.lua" })))
ide.log("pending=" .. tostring(s.set("plugins.pendingDeletes", { "x.dll" })))
ide.log("type=" .. tostring(s.set("type", "kit")))
ide.log("id=" .. tostring(s.set("id", "other")))
ide.log("malformed=" .. tostring(s.set("files..mode", "wrap")))
ide.log("clearPlugins=" .. tostring(s.clear("plugins.disabled")))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    for (const QString& line : services.logs) {
        EXPECT_TRUE(line.endsWith(QStringLiteral("=false"))) << line.toStdString();
    }
    EXPECT_EQ(services.refusedSettings.size(), 6);
    // Nothing was written: a plugin must not get to switch itself or its
    // neighbours off.
    EXPECT_TRUE(services.ownLayer.isEmpty());
}

TEST(LuaPluginHost, SettingsRejectValuesJsonCannotHold)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("bad.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "bad", version = "1.0" }
local ok, err = pcall(function()
    ide.settings.set("files.longLineMode", function() end)
end)
ide.log("caught=" .. tostring(ok))
ide.log("hasMessage=" .. tostring(type(err) == "string"))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // A function has no JSON spelling: the script gets a catchable Lua error
    // instead of a half-written setting.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("caught=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("hasMessage=true")));
    EXPECT_TRUE(services.ownLayer.isEmpty());
}

TEST(LuaPluginHost, UnloadingAPluginPutsSettingsBack)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "undo", version = "1.0" }
local s = ide.settings
-- A key the layer never stated: unloading must clear it, not pin it.
s.set("files.longLineMode", "wrap")
-- Written twice: the unwind has to reach the pre-script value, not the
-- script's own first attempt.
s.set("general.autoSaveSeconds", 10)
s.set("general.autoSaveSeconds", 20)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_EQ(services.view().value(QStringLiteral("files")).toObject()
                  .value(QStringLiteral("longLineMode")).toString(),
              QStringLiteral("wrap"));

    loaded.plugin->shutdown();

    EXPECT_TRUE(services.clearedSettings.contains(
        QStringLiteral("files.longLineMode")));
    EXPECT_EQ(services.view().value(QStringLiteral("general")).toObject()
                  .value(QStringLiteral("autoSaveSeconds")).toInt(),
              30);
}

// ---------------------------------------------------------------------------
// ide.status — the status bar
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, StatusBarMessageAndItemsAreReadable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("status_read.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "statusRead", version = "1.0" }
local s = ide.status
local ids = s.itemIds()
table.sort(ids)
ide.log("ids=" .. table.concat(ids, "|"))
ide.log("file=" .. s.itemText("file"))
ide.log("cursor=" .. s.itemText("cursor"))
ide.log("visible=" .. tostring(s.itemVisible("cursor")))
ide.log("bar=" .. tostring(s.barVisible()))
ide.log("message=" .. tostring(s.message()))
ide.log("unknown=" .. tostring(s.itemText("nope")))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("ids=cursor|encoding|file")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("file=main.cpp")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("cursor=Ln 1, Col 1")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("visible=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("bar=true")));
    // No message was ever shown: an empty string, not nil, so a script can
    // concatenate it without a guard.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("message=")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("unknown=")));
}

TEST(LuaPluginHost, StatusBarMessageCanBeShownAndCleared)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("status_msg.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "statusMsg", version = "1.0" }
local s = ide.status
s.show("building…", 3000)
ide.log("after=" .. s.message())
s.clear()
ide.log("cleared=" .. s.message())
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("after=building…")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("cleared=")));
}

TEST(LuaPluginHost, StatusItemsCanBeRestyledHiddenAndAdded)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("status_write.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "statusWrite", version = "1.0" }
local s = ide.status
s.setItemText("file", "main.cpp — 已修改")
ide.log("text=" .. s.itemText("file"))
-- The drop-down is the user's choice, not a label: the host refuses.
s.setItemText("encoding", "GBK")
ide.log("combo=" .. s.itemText("encoding"))
s.setItemVisible("cursor", false)
ide.log("cursorVisible=" .. tostring(s.itemVisible("cursor")))
-- The host namespaces the id, so addItem hands back the one to address.
local mine = s.addItem("build", "idle")
ide.log("added=" .. tostring(mine))
ide.log("addedTwice=" .. tostring(s.addItem("build", "again")))
ide.log("mine=" .. s.itemText(mine))
s.setBarVisible(false)
ide.log("bar=" .. tostring(s.barVisible()))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("text=main.cpp — 已修改")));
    // Refused, so the user's choice survives.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("combo=UTF-8")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("cursorVisible=false")));
    // The namespaced id comes back, and it is the plugin's file stem — the
    // same owner name commands use — not the declared plugin.name.
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("added=status_write.build")));
    // A second add with the same id cannot take the first one's slot.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("addedTwice=nil")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("mine=idle")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("bar=false")));
    EXPECT_EQ(services.addedStatusItems.size(), 1);
}

TEST(LuaPluginHost, UnloadingAPluginRestoresTheStatusBar)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("status_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "statusUndo", version = "1.0" }
local s = ide.status
s.setItemText("file", "translated")
s.setItemText("file", "translated twice")
s.setItemVisible("cursor", false)
s.setItemVisible("cursor", false)
s.addItem("build", "idle", true)
s.setBarVisible(false)
s.show("a message that never expires", 0)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_EQ(services.statusTexts.value(QStringLiteral("file")),
              QStringLiteral("translated twice"));
    EXPECT_FALSE(services.barVisible);

    loaded.plugin->shutdown();

    // Every text rewrite unwinds, so two rewrites of one item land back on
    // the original rather than on the script's first attempt.
    EXPECT_EQ(services.statusTexts.value(QStringLiteral("file")),
              QStringLiteral("main.cpp"));
    // What the script added is gone, and it is removed exactly once.
    EXPECT_EQ(services.removedStatusItems.size(), 1);
    EXPECT_TRUE(services.removedStatusItems.first().endsWith(
        QStringLiteral(".build")));
    EXPECT_FALSE(services.statusIds.contains(
        QStringLiteral("statusUndo.build")));
    // A hidden item comes back, and hiding it twice journaled one restore
    // rather than two that would fight: the host is told about both hides,
    // but the unwind only puts it back once.
    EXPECT_TRUE(services.statusVisibility.value(QStringLiteral("cursor")));
    EXPECT_EQ(services.statusVisibilityCalls.size(), 3);
    EXPECT_EQ(std::count_if(services.statusVisibilityCalls.cbegin(),
                            services.statusVisibilityCalls.cend(),
                            [](const StubServices::StatusCall& call) {
                                return call.visible;
                            }),
              1);
    EXPECT_TRUE(services.barVisible);
    // A message shown with timeout 0 would sit there forever.
    EXPECT_TRUE(services.currentMessage.isEmpty());
}

TEST(LuaPluginHost, UnloadingLeavesAMessageTheIdeOverwroteAlone)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("status_msg_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "statusMsgUndo", version = "1.0" }
ide.status.show("from the plugin", 0)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // The IDE's own commands share the line: by unload time a user action has
    // replaced the script's message, and clearing that would be worse than
    // leaving a stale one.
    services.currentMessage = QStringLiteral("from the IDE");

    loaded.plugin->shutdown();
    EXPECT_EQ(services.currentMessage, QStringLiteral("from the IDE"));
}

// ---------------------------------------------------------------------------
// ide.layout — the two nested splitters
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, LayoutSplittersAreReadableAndResizable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("layout.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "layout", version = "1.0" }
local l = ide.layout
local ids = l.ids()
table.sort(ids)
ide.log("ids=" .. table.concat(ids, "|"))
local main = l.sizes("main")
ide.log("mainCount=" .. #main)
ide.log("mainFirst=" .. tostring(main[1]))
ide.log("unknown=" .. tostring(#l.sizes("nope")))
ide.log("tabs=" .. l.tabPosition())
l.setSizes("main", { 400, 880 })
local after = l.sizes("main")
ide.log("afterFirst=" .. tostring(after[1]))
ide.log("afterSecond=" .. tostring(after[2]))
l.setTabPosition("north")
ide.log("tabsAfter=" .. l.tabPosition())
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("ids=main|outer")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("mainCount=2")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("mainFirst=260")));
    // An unknown id yields an empty list, not an error.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("unknown=0")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("tabs=west")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("afterFirst=400")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("afterSecond=880")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("tabsAfter=north")));
    EXPECT_TRUE(services.refusedLayouts.isEmpty());
}

TEST(LuaPluginHost, LayoutRefusesListsQtWouldSilentlyRescale)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("layout_bad.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "layoutBad", version = "1.0" }
local l = ide.layout
l.setSizes("main", { 400 })          -- one pane short
l.setSizes("main", { 400, 880, 1 }) -- one pane too many
l.setSizes("main", { 400, -1 })     -- negative
l.setSizes("nope", { 1, 2 })        -- unknown splitter
l.setTabPosition("up")              -- unknown position
ide.log("unchanged=" .. tostring(l.sizes("main")[1]))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    // Every one of those would have been quietly turned into something the
    // plugin never asked for; the sizes are untouched instead.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("unchanged=260")));
    EXPECT_EQ(services.refusedLayouts.size(), 5);
    EXPECT_EQ(services.tabPosition, QStringLiteral("west"));
}

TEST(LuaPluginHost, LayoutSetSizesRejectsANonTableOrNonNumber)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("layout_types.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "layoutTypes", version = "1.0" }
local okTable, errTable = pcall(function()
    ide.layout.setSizes("main", 400)
end)
local okNumber, errNumber = pcall(function()
    ide.layout.setSizes("main", { 400, "wide" })
end)
ide.log("tableCaught=" .. tostring(okTable))
ide.log("numberCaught=" .. tostring(okNumber))
ide.log("unchanged=" .. tostring(ide.layout.sizes("main")[1]))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("tableCaught=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("numberCaught=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("unchanged=260")));
    EXPECT_TRUE(services.refusedLayouts.isEmpty());
}

TEST(LuaPluginHost, UnloadingAPluginRestoresTheLayout)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("layout_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "layoutUndo", version = "1.0" }
local l = ide.layout
l.setSizes("main", { 400, 880 })
l.setSizes("main", { 500, 780 })
l.setSizes("outer", { 700, 90 })
l.setTabPosition("north")
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_EQ(services.layoutSizesState.value(QStringLiteral("main")).first(), 500);

    loaded.plugin->shutdown();

    // One snapshot per splitter, so resizing twice still unwinds to the
    // window as it was before the script ran.
    EXPECT_EQ(services.layoutSizesState.value(QStringLiteral("main")),
              (QList<int>{260, 1020}));
    EXPECT_EQ(services.layoutSizesState.value(QStringLiteral("outer")),
              (QList<int>{600, 190}));
    EXPECT_EQ(services.tabPosition, QStringLiteral("west"));
}

// ---------------------------------------------------------------------------
// ide.ui.actionShortcut / actionToolTip — keybindings and tooltips
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, ActionShortcutsAndToolTipsAreReadableAndWritable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("keys.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "keys", version = "1.0" }
local ui = ide.ui
ide.log("before=" .. ui.actionShortcut("actionNew"))
ide.log("tipBefore=" .. ui.actionToolTip("actionNew"))
ide.log("unknown=" .. tostring(ui.actionShortcut("nope")))
ui.setActionShortcut("actionNew", "Ctrl+Alt+N")
ide.log("after=" .. ui.actionShortcut("actionNew"))
ui.setActionToolTip("actionNew", "新建文件")
ide.log("tipAfter=" .. ui.actionToolTip("actionNew"))
-- An empty sequence removes the binding.
ui.setActionShortcut("actionNew", "")
ide.log("cleared=[" .. ui.actionShortcut("actionNew") .. "]")
-- Nonsense is refused rather than accepted as a silent no-op.
ui.setActionShortcut("actionNew", "not a key sequence")
ide.log("stillCleared=[" .. ui.actionShortcut("actionNew") .. "]")
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("before=Ctrl+N")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("tipBefore=New file")));
    // An unknown action reads as the empty string, not nil.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("unknown=")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("after=Ctrl+Alt+N")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("tipAfter=新建文件")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("cleared=[]")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("stillCleared=[]")));
}

TEST(LuaPluginHost, UnloadingAPluginHandsTheKeybindingsBack)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("keys_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "keysUndo", version = "1.0" }
local ui = ide.ui
ui.setActionShortcut("actionNew", "Ctrl+Alt+N")
ui.setActionShortcut("actionNew", "Ctrl+Alt+M")
ui.setActionToolTip("actionNew", "translated")
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_EQ(services.shortcuts.value(QStringLiteral("actionNew")),
              QStringLiteral("Ctrl+Alt+M"));

    loaded.plugin->shutdown();

    // Two rebinds unwind back through both, landing on the original.
    EXPECT_EQ(services.shortcuts.value(QStringLiteral("actionNew")),
              QStringLiteral("Ctrl+N"));
    EXPECT_EQ(services.toolTips.value(QStringLiteral("actionNew")),
              QStringLiteral("New file"));
}

// ---------------------------------------------------------------------------
// ide.editor.option / setOption — the per-editor display switches
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, EditorOptionsAreEnumerableReadableAndWritable)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("edopt.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "edopt", version = "1.0" }
local e = ide.editor
local names = e.optionNames()
table.sort(names)
ide.log("names=" .. table.concat(names, "|"))
ide.log("syntax=" .. tostring(e.option("syntaxHighlighting")))
ide.log("wrap=" .. tostring(e.option("longLinesWrap")))
-- An option this build does not know reads as false and is ignored.
ide.log("unknown=" .. tostring(e.option("minimap")))
e.setOption("longLinesWrap", true)
e.setOption("showIndentGuides", true)
e.setOption("syntaxHighlighting", false)
ide.log("wrapAfter=" .. tostring(e.option("longLinesWrap")))
ide.log("guidesAfter=" .. tostring(e.option("showIndentGuides")))
ide.log("syntaxAfter=" .. tostring(e.option("syntaxHighlighting")))
e.setOption("minimap", true)
ide.log("stillUnknown=" .. tostring(e.option("minimap")))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral(
        "names=longLinesWrap|semanticHighlighting|showIndentGuides|"
        "showWhitespaces|syntaxHighlighting")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("syntax=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("wrap=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("unknown=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("wrapAfter=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("guidesAfter=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("syntaxAfter=false")));
    // Ignored rather than stored: a plugin written for a newer build must
    // not grow an option this one has never heard of.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("stillUnknown=false")));
    EXPECT_EQ(services.refusedEditorOptions, QStringList{QStringLiteral("minimap")});
}

TEST(LuaPluginHost, UnloadingAPluginRestoresTheEditorOptions)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("edopt_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "edoptUndo", version = "1.0" }
local e = ide.editor
e.setOption("longLinesWrap", true)
e.setOption("longLinesWrap", false)
e.setOption("syntaxHighlighting", false)
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_FALSE(services.editorOptionState.value(
        QStringLiteral("longLinesWrap")));

    loaded.plugin->shutdown();

    // One snapshot per option, so flipping the same switch twice still lands
    // on the state from before the script ran.
    EXPECT_FALSE(services.editorOptionState.value(
        QStringLiteral("longLinesWrap")));
    EXPECT_TRUE(services.editorOptionState.value(
        QStringLiteral("syntaxHighlighting")));
    // The options it never touched stay exactly as they were.
    EXPECT_TRUE(services.editorOptionState.value(
        QStringLiteral("semanticHighlighting")));
    EXPECT_FALSE(services.editorOptionState.value(
        QStringLiteral("showWhitespaces")));
}

// ---------------------------------------------------------------------------
// ide.output — log channels of the plugin's own
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, OutputChannelsCanBeOpenedWrittenAndClosed)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("out.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "out", version = "1.0" }
local o = ide.output
ide.log("before=" .. #o.channelIds())
ide.log("opened=" .. tostring(o.openChannel("build", "My Build")))
ide.log("ids=" .. table.concat(o.channelIds(), "|"))
-- A second open with the same id must not shadow the first.
ide.log("again=" .. tostring(o.openChannel("build", "Other")))
o.append("build", "compiling…")
o.append("build", "done")
o.clearChannel("build")
o.showChannel("build")
-- Writing to a channel that is not open is ignored, not an error.
o.append("nope", "ignored")
-- An empty id is refused.
ide.log("empty=" .. tostring(o.openChannel("", "x")))
ide.log("closed=" .. tostring(#o.channelIds()))
o.closeChannel("build")
ide.log("after=" .. #o.channelIds())
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("before=0")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("opened=true")));
    // Namespaced by the plugin's file stem, like commands and status items.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("ids=out.build")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("again=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("empty=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("closed=1")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("after=0")));

    EXPECT_EQ(services.outputChannelTitlesSeen.value(QStringLiteral("out.build")),
              QStringLiteral("My Build"));
    EXPECT_EQ(services.appendedOutput.size(), 2);
    EXPECT_EQ(services.appendedOutput.first(),
              QStringLiteral("out.build=compiling…"));
    EXPECT_EQ(services.clearedOutput, QStringList{QStringLiteral("out.build")});
    EXPECT_EQ(services.shownOutput, QStringList{QStringLiteral("out.build")});
    // Writing to a channel that was never opened never reached the panel.
    EXPECT_EQ(services.appendedOutput.size(), 2);
    EXPECT_TRUE(services.outputChannels.isEmpty());
}

TEST(LuaPluginHost, UnloadingAPluginClosesTheChannelsItOpened)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("out_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "outUndo", version = "1.0" }
local o = ide.output
o.openChannel("build", "My Build")
o.openChannel("tests", "My Tests")
-- Closing one of its own means there is nothing left for the unload to do.
o.closeChannel("tests")
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_EQ(services.outputChannels.size(), 1);

    loaded.plugin->shutdown();

    // A channel left behind would keep a plugin the user just switched off in
    // the drop-down, so it is closed rather than restored.
    EXPECT_TRUE(services.outputChannels.isEmpty());
    // Only the one still open is closed on unload; the one the script closed
    // itself is not closed twice.
    // Keyed by the file stem, not the declared plugin.name — the same owner
    // name commands and status items use.
    EXPECT_EQ(services.closedOutput.count(QStringLiteral("out_undo.tests")), 1);
    EXPECT_EQ(services.closedOutput.count(QStringLiteral("out_undo.build")), 1);
}

TEST(LuaPluginHost, NamespacedIdsAreAcceptedByEveryMutator)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("roundtrip.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "roundTrip", version = "1.0" }
local o = ide.output
local s = ide.status
-- channelIds() and addItem() hand back the namespaced key, and every
-- accessor addresses an item by it — so the mutators have to take it too,
-- or the natural round-trip silently misses.
o.openChannel("build", "My Build")
local key = o.channelIds()[1]
o.append(key, "via key")
o.clearChannel(key)
o.showChannel(key)
o.closeChannel(key)
ide.log("channels=" .. #o.channelIds())

local mine = s.addItem("build", "idle")
s.removeItem(mine)
-- The bare form still works, so scripts written against the old contract
-- keep running.
s.addItem("test", "idle")
s.removeItem("test")
ide.log("items=" .. #s.itemIds())
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("channels=0")));
    // Keyed once, by the file stem — not by a doubled "<plugin>.<plugin>."
    // prefix, which is what a mutator that re-applied the namespace would
    // have produced.
    EXPECT_EQ(services.appendedOutput,
              QStringList{QStringLiteral("roundtrip.build=via key")});
    EXPECT_EQ(services.clearedOutput,
              QStringList{QStringLiteral("roundtrip.build")});
    EXPECT_EQ(services.shownOutput,
              QStringList{QStringLiteral("roundtrip.build")});
    // Both items went away under their own key, and nothing is left behind
    // for the unload pass to remove a second time.
    EXPECT_EQ(services.removedStatusItems,
              (QStringList{QStringLiteral("roundtrip.build"),
                           QStringLiteral("roundtrip.test")}));
    EXPECT_TRUE(services.addedStatusItems.isEmpty());
    // Only the three built-ins remain.
    EXPECT_TRUE(services.logs.contains(QStringLiteral("items=3")));
}

// ---------------------------------------------------------------------------
// ide.ui.menuBarIds / setMenuBarOrder / toolBarActionIds / setToolBarActionOrder
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, MenuBarAndToolBarCanBeReordered)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("order.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "order", version = "1.0" }
local ui = ide.ui
ide.log("bar=" .. table.concat(ui.menuBarIds(), "|"))
ide.log("tb=" .. table.concat(ui.toolBarActionIds(), "|"))
-- Named ids come first, in the order given; the rest keep their order.
ui.setMenuBarOrder({ "menuHelp", "menuFile" })
ide.log("bar2=" .. table.concat(ui.menuBarIds(), "|"))
ui.setToolBarActionOrder({ "actionCompile", "actionNew" })
ide.log("tb2=" .. table.concat(ui.toolBarActionIds(), "|"))
-- A nested submenu is not on the bar and must not be accepted.
ui.setMenuBarOrder({ "menuHelp", "menuFolding" })
ide.log("bar3=" .. table.concat(ui.menuBarIds(), "|"))
-- Neither may a repeated id.
ui.setToolBarActionOrder({ "actionNew", "actionNew" })
ide.log("tb3=" .. table.concat(ui.toolBarActionIds(), "|"))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("bar=menuFile|menuEdit|menuProject|menuHelp")));
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("tb=actionNew|actionOpen|actionSave|actionCompile")));
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("bar2=menuHelp|menuFile|menuEdit|menuProject")));
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("tb2=actionCompile|actionNew|actionOpen|actionSave")));
    // Both refusals left the order exactly as it was.
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("bar3=menuHelp|menuFile|menuEdit|menuProject")));
    EXPECT_TRUE(services.logs.contains(
        QStringLiteral("tb3=actionCompile|actionNew|actionOpen|actionSave")));
    // The host was asked three times each; it is the host that refuses.
    EXPECT_EQ(services.menuBarOrderCalls.size(), 2);
    EXPECT_EQ(services.toolBarOrderCalls.size(), 2);
}

TEST(LuaPluginHost, UnloadingAPluginPutsTheOrdersBack)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("order_undo.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "orderUndo", version = "1.0" }
local ui = ide.ui
ui.setMenuBarOrder({ "menuHelp", "menuFile" })
ui.setMenuBarOrder({ "menuEdit", "menuHelp" })
ui.setToolBarActionOrder({ "actionSave" })
ui.setToolBarActionOrder({ "actionCompile", "actionSave" })
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));
    EXPECT_EQ(services.menuBar,
              (QStringList{QStringLiteral("menuEdit"), QStringLiteral("menuHelp"),
                           QStringLiteral("menuFile"),
                           QStringLiteral("menuProject")}));

    loaded.plugin->shutdown();

    // One snapshot each, so two reorders of the same bar unwind to the order
    // from before the script ran rather than to its first attempt.
    EXPECT_EQ(services.menuBar,
              (QStringList{QStringLiteral("menuFile"), QStringLiteral("menuEdit"),
                           QStringLiteral("menuProject"),
                           QStringLiteral("menuHelp")}));
    EXPECT_EQ(services.toolBar,
              (QStringList{QStringLiteral("actionNew"), QStringLiteral("actionOpen"),
                           QStringLiteral("actionSave"),
                           QStringLiteral("actionCompile")}));
}

// ---------------------------------------------------------------------------
// ide.ui.setWidgetTexts — dialog translations submitted before the dialog exists
// ---------------------------------------------------------------------------

TEST(LuaPluginHost, DialogTextsAreSubmittedAndWithdrawnOnUnload)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeScript(dir, QStringLiteral("texts.lua"),
                                     QStringLiteral(R"LUA(
plugin = { name = "texts", version = "1.0" }
local ui = ide.ui
ide.log("ok=" .. tostring(ui.setWidgetTexts({
  ["Settings"] = "设置",
  ["Edit:"] = "编辑：",
  ["Save"] = "保存",
})))
-- A second submission replaces the first for the same owner.
ui.setWidgetTexts({ ["Settings"] = "設定" })
ide.log("bad=" .. tostring(ui.setWidgetTexts({
  ["(built-in default)"] = "内置默认",
})))
ide.log("empty=" .. tostring(ui.setWidgetTexts({})))
)LUA"));
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("ok=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("bad=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("empty=false")));
    // One owner, and only the last submission's map survives.
    EXPECT_EQ(services.widgetTextOwners,
              QStringList{QStringLiteral("texts")});
    EXPECT_EQ(services.widgetTextMaps.value(QStringLiteral("texts")).size(), 1);
    EXPECT_EQ(services.widgetTextMaps.value(QStringLiteral("texts"))
                  .value(QStringLiteral("Settings")),
              QStringLiteral("設定"));

    loaded.plugin->shutdown();
    // The map is withdrawn; a dialog opened afterwards sees English again.
    EXPECT_TRUE(services.widgetTextOwners.isEmpty());
    EXPECT_TRUE(services.widgetTextMaps.isEmpty());
    EXPECT_EQ(services.removedWidgetTextOwners,
              QStringList{QStringLiteral("texts")});
}

TEST(LuaPluginHost, TwoLanguagePacksKeepTheirOrder)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const auto write = [&dir](const char* name, const char* translation) {
        return writeScript(dir, QString::fromLatin1(name),
                           QString::fromLatin1(R"LUA(
plugin = { name = "pack", version = "1.0" }
ide.ui.setWidgetTexts({ ["Settings"] = ")LUA")
                               + QString::fromUtf8(translation)
                               + QStringLiteral("\" })"));
    };
    StubServices services;
    auto first = LightCpp::Lua::LuaPluginHost::loadPlugin(
        write("pack_a.lua", "甲"), &services, tightLimits());
    ASSERT_TRUE(first.error.isEmpty()) << first.error.toStdString();
    ASSERT_TRUE(first.plugin->initialize(&services));
    auto second = LightCpp::Lua::LuaPluginHost::loadPlugin(
        write("pack_b.lua", "乙"), &services, tightLimits());
    ASSERT_TRUE(second.error.isEmpty()) << second.error.toStdString();
    ASSERT_TRUE(second.plugin->initialize(&services));

    EXPECT_EQ(services.widgetTextOwners,
              (QStringList{QStringLiteral("pack_a"), QStringLiteral("pack_b")}));

    // Unloading the later pack withdraws only its map; the earlier one is
    // still there for the next dialog.
    second.plugin->shutdown();
    EXPECT_EQ(services.widgetTextOwners,
              QStringList{QStringLiteral("pack_a")});
    EXPECT_EQ(services.widgetTextMaps.value(QStringLiteral("pack_a"))
                  .value(QStringLiteral("Settings")),
              QStringLiteral("甲"));
}
