// LuaPluginHostTests — scripts become plugins: metadata, lifecycle hooks,
// the `ide` API and the sandbox budgets applying to callbacks.

#include "LightCpp/Lua/LuaPluginHost.hpp"

#include "LightCpp/Plugin/PluginManager.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <functional>
#include <utility>

namespace {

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
    /// The fake file store ide.fs.* reads and writes.
    QHash<QString, QString> files;
    QString projectPath = QStringLiteral("E:/work/demo");
    QStringList directoryEntries{QStringLiteral("a.txt"),
                                 QStringLiteral("tests")};
    bool editorModified = true;
    bool savesSucceed = true;

    // --- 0.5: output, tasks, events, panels, async calls ------------------
    struct TaskRecord {
        QString pluginName;
        QString title;
        std::function<void()> onCancel;
    };
    QList<TaskRecord> tasks;
    QHash<int, int> taskPercents;
    QHash<int, QString> taskMessages;
    QList<int> finishedTasks;
    QHash<int, bool> finishedSuccess;
    QStringList outputChannels;
    QStringList outputTexts;
    QStringList clearedOutputs;

    struct Subscription {
        QString pluginName;
        QString event;
        std::function<void(const QJsonObject&)> callback;
    };
    QList<Subscription> subscriptions;
    QStringList unsubscribed;
    QStringList panelsShown;
    QStringList panelsClosed;

    std::function<void(const LightCpp::Plugin::HttpResponse&)> pendingHttp;
    std::function<void(const LightCpp::Plugin::ProcessResult&)> pendingProcess;
    int nextTaskId = 1;
    int nextSubscriptionId = 1;

    // --- IdeServices -------------------------------------------------------
    void log(const QString& message) override { logs.append(message); }
    [[nodiscard]] QString activeEditorPath() const override { return editorPath; }
    [[nodiscard]] QString editorText() const override { return editorBuffer; }
    void setEditorText(const QString& text) override { editorBuffer = text; }
    void insertAtCursor(const QString& text) override { editorBuffer += text; }
    void gotoLine(int) override {}
    [[nodiscard]] bool isActiveEditorModified() const override
    {
        return editorModified;
    }
    bool saveActiveEditor(QString*) override
    {
        if (!savesSucceed) {
            return false;
        }
        editorModified = false;
        return true;
    }
    bool readFile(const QString& path, QByteArray* data,
                  QString* error) override
    {
        const auto it = files.constFind(path);
        if (it == files.constEnd()) {
            if (error != nullptr) {
                *error = QStringLiteral("not found");
            }
            return false;
        }
        *data = it.value().toUtf8();
        return true;
    }
    bool writeFile(const QString& path, const QByteArray& data,
                   QString*) override
    {
        files.insert(path, QString::fromUtf8(data));
        return true;
    }
    [[nodiscard]] QString activeProjectPath() const override
    {
        return projectPath;
    }
    [[nodiscard]] QStringList workspaceFolders() const override
    {
        return {projectPath};
    }
    [[nodiscard]] QString pluginConfigRoot() const override
    {
        return QStringLiteral("E:/config/lightcpp");
    }
    [[nodiscard]] QStringList listDirectory(const QString&) const override
    {
        return directoryEntries;
    }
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
    void appendOutput(const QString& channel, const QString& text) override
    {
        outputChannels.append(channel);
        outputTexts.append(text);
    }
    void clearOutput(const QString& channel) override
    {
        clearedOutputs.append(channel);
    }
    int beginTask(const QString& pluginName, const QString& title,
                  std::function<void()> onCancel) override
    {
        tasks.append(TaskRecord{pluginName, title, std::move(onCancel)});
        return nextTaskId++;
    }
    void reportTaskProgress(int taskId, int percent,
                            const QString& message) override
    {
        taskPercents.insert(taskId, percent);
        taskMessages.insert(taskId, message);
    }
    void finishTask(int taskId, bool success, const QString& message) override
    {
        finishedTasks.append(taskId);
        finishedSuccess.insert(taskId, success);
        taskMessages.insert(taskId, message);
    }
    int subscribe(const QString& pluginName, const QString& event,
                  std::function<void(const QJsonObject&)> callback) override
    {
        subscriptions.append(Subscription{pluginName, event,
                                          std::move(callback)});
        return nextSubscriptionId++;
    }
    void unsubscribe(int subscriptionId) override
    {
        unsubscribed.append(QString::number(subscriptionId));
    }
    void showPluginPanel(const QString& pluginName, const QString& panelId,
                         const QString& title, const QString& html) override
    {
        panelsShown.append(QStringLiteral("%1/%2/%3/%4")
                               .arg(pluginName, panelId, title, html));
    }
    void closePluginPanel(const QString& pluginName,
                          const QString& panelId) override
    {
        panelsClosed.append(QStringLiteral("%1/%2").arg(pluginName, panelId));
    }
    void httpRequest(const QString&,
                     const LightCpp::Plugin::HttpRequest&,
                     std::function<void(const LightCpp::Plugin::HttpResponse&)>
                         done) override
    {
        pendingHttp = std::move(done);
    }
    double opacity = 1.0;
    QMap<LightCpp::Plugin::SurfaceRole, LightCpp::Plugin::SurfaceRoleStyle>
        surfaces;
    QList<LightCpp::Plugin::SurfaceRole> repaintedRoles;
    QJsonObject tokens{{QStringLiteral("accent"), QStringLiteral("#3b82f6")}};

    void runProcess(const QString&,
                    const LightCpp::Plugin::ProcessRequest&,
                    std::function<void(const LightCpp::Plugin::ProcessResult&)>
                        done) override
    {
        pendingProcess = std::move(done);
    }
    double windowOpacity() const override { return opacity; }
    void setWindowOpacity(double value) override { opacity = value; }
    LightCpp::Plugin::SurfaceRoleStyle
    surfaceStyle(LightCpp::Plugin::SurfaceRole role) const override
    {
        return surfaces.value(role);
    }
    void setSurfaceStyle(
        LightCpp::Plugin::SurfaceRole role,
        const LightCpp::Plugin::SurfaceRoleStyle& style) override
    {
        surfaces.insert(role, style);
    }
    QString themeToken(const QString& key) const override
    {
        return tokens.value(key).toString();
    }
    QJsonObject themeTokens() const override { return tokens; }
    void repaintSurface(LightCpp::Plugin::SurfaceRole role) override
    {
        repaintedRoles.append(role);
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

TEST(LuaPluginHost, ScriptsReadWriteFilesAndSeeEditorState)
{
    StubServices services;
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    // exists() goes to the real filesystem; the read/write stubs are the
    // fake store, so the script proves both halves of ide.fs independently.
    const QString probePath = QDir::fromNativeSeparators(
        dir.filePath(QStringLiteral("probe.txt")));
    QFile probe(probePath);
    ASSERT_TRUE(probe.open(QIODevice::WriteOnly | QIODevice::Text));
    probe.write("on disk");
    probe.close();

    const QString code =
        QStringLiteral("-- lightcpp.permissions: filesystem.read, "
                       "filesystem.write\n")
        + QStringLiteral(R"lua(
plugin = { name = "fs-user" }
function plugin.onInit()
    local target = "%1/answer.txt"
    ide.log("write=" .. tostring(ide.fs.write(target, "42")))
    ide.log("read=" .. ide.fs.read(target))
    ide.log("exists=" .. tostring(ide.fs.exists("%2")))
    ide.log("modified=" .. tostring(ide.editor.isModified()))
    ide.log("saved=" .. tostring(ide.editor.save()))
    ide.log("modifiedAfter=" .. tostring(ide.editor.isModified()))
    ide.log("project=" .. ide.context.projectPath())
    local entries = ide.fs.list("E:/work/demo")
    local count = 0
    for _, name in ipairs(entries) do
        count = count + 1
        ide.log("entry=" .. name)
    end
    ide.log("entries=" .. count)
end
)lua")
              .arg(QDir::fromNativeSeparators(dir.path()), probePath);
    const QString path = writeScript(dir, "fs.lua", code);
    ASSERT_FALSE(path.isEmpty());

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("write=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("read=42")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("exists=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("modified=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("saved=true")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("modifiedAfter=false")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("project=E:/work/demo")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("entry=a.txt")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("entry=tests")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("entries=2")));
    EXPECT_FALSE(services.editorModified);
    ASSERT_TRUE(services.files.contains(
        QDir::fromNativeSeparators(dir.filePath(QStringLiteral("answer.txt")))));
    EXPECT_EQ(services.files.value(
                  QDir::fromNativeSeparators(dir.filePath(QStringLiteral("answer.txt")))),
              QStringLiteral("42"));
}

TEST(LuaPluginHost, FileAccessWithoutDeclarationIsRefused)
{
    StubServices services;
    const QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString target = QDir::fromNativeSeparators(
        dir.filePath(QStringLiteral("secret.txt")));

    const QString code = QStringLiteral(R"lua(
plugin = { name = "no-access" }
function plugin.onInit()
    ide.log("read=" .. ide.fs.read("%1"))
    ide.log("write=" .. tostring(ide.fs.write("%1", "nope")))
    local entries = ide.fs.list("%1")
    local count = 0
    for _, name in ipairs(entries) do count = count + 1 end
    ide.log("listed=" .. count)
end
)lua")
                          .arg(target);
    const QString path = writeScript(dir, "no-access.lua", code);
    ASSERT_FALSE(path.isEmpty());

    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(path, &services,
                                                           tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(loaded.plugin->initialize(&services));

    EXPECT_TRUE(services.logs.contains(QStringLiteral("read=")));
    EXPECT_TRUE(services.logs.contains(QStringLiteral("write=false")));
    const bool refusedRead = std::any_of(
        services.logs.cbegin(), services.logs.cend(), [](const QString& line) {
            return line.contains(QStringLiteral("read refused"));
        });
    const bool refusedWrite = std::any_of(
        services.logs.cbegin(), services.logs.cend(), [](const QString& line) {
            return line.contains(QStringLiteral("write refused"));
        });
    const bool refusedList = std::any_of(
        services.logs.cbegin(), services.logs.cend(), [](const QString& line) {
            return line.contains(QStringLiteral("list refused"));
        });
    EXPECT_TRUE(refusedRead);
    EXPECT_TRUE(refusedWrite);
    EXPECT_TRUE(refusedList);
    EXPECT_TRUE(services.logs.contains(QStringLiteral("listed=0")));
    EXPECT_FALSE(services.files.contains(target));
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
    // plugins/lua/zh-cn.lua does `if type(ui.setWidgetTexts) ~= "function"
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
    ide.log("absent=" .. tostring(ui.setWidgetTexts))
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

    // The settings-dialog table must be skipped, not fatal: this build has no
    // `ide.ui.setWidgetTexts`, which is exactly what the pack feature-detects.
    EXPECT_TRUE(services.logs.join(QLatin1Char('\n'))
                    .contains(QStringLiteral("setWidgetTexts")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
}

TEST(LuaPluginHost, OutputTasksAndPanelsReachTheHost)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString script = QStringLiteral(R"(
plugin = { name = "oj", version = "1.0" }
local id = ide.task.begin("Judging", function()
    ide.log("cancel requested")
end)
ide.output.append("OJ", "case 1: OK")
ide.task.progress(id, 40, "case 4/10")
ide.ui.showPanel("result", "Judge result", "<p>AC</p>")
ide.ui.closePanel("result")
)");
    const QString path = writeScript(dir, "oj.lua", script);
    ASSERT_FALSE(path.isEmpty());

    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
        path, &services, tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();

    ASSERT_EQ(services.tasks.size(), 1);
    EXPECT_EQ(services.tasks.first().title, QStringLiteral("Judging"));
    EXPECT_EQ(services.outputChannels, QStringList{QStringLiteral("OJ")});
    EXPECT_EQ(services.outputTexts, QStringList{QStringLiteral("case 1: OK")});
    EXPECT_EQ(services.taskPercents.value(1), 40);
    EXPECT_EQ(services.taskMessages.value(1), QStringLiteral("case 4/10"));
    ASSERT_EQ(services.panelsShown.size(), 1);
    EXPECT_TRUE(services.panelsShown.first().contains(
        QStringLiteral("<p>AC</p>")));
    EXPECT_EQ(services.panelsClosed, QStringList{QStringLiteral("oj/result")});

    // Cancel is the host calling back into Lua inside the sandbox budgets.
    services.tasks.first().onCancel();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("cancel requested")))
        << services.logs.join(QLatin1Char('\n')).toStdString();

    // Unloading finishes whatever the script left running.
    loaded.plugin->shutdown();
    EXPECT_EQ(services.finishedTasks, QList<int>{1});
    EXPECT_FALSE(services.finishedSuccess.value(1));
}

TEST(LuaPluginHost, EventsDeliverPayloadsToLua)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString script = QStringLiteral(R"(
plugin = { name = "watcher", version = "1.0" }
local id = ide.event.on("file.saved", function(payload)
    ide.log("saved:" .. payload.path)
end)
)");
    const QString path = writeScript(dir, "watcher.lua", script);
    ASSERT_FALSE(path.isEmpty());

    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
        path, &services, tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_EQ(services.subscriptions.size(), 1);
    EXPECT_EQ(services.subscriptions.first().event,
              QStringLiteral("file.saved"));

    services.subscriptions.first().callback(
        QJsonObject{{QStringLiteral("path"), QStringLiteral("E:/a.cpp")}});
    EXPECT_TRUE(services.logs.contains(QStringLiteral("saved:E:/a.cpp")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
}

TEST(LuaPluginHost, RequireStaysInsideThePluginDirectory)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_FALSE(writeScript(dir, QStringLiteral("helper.lua"), QStringLiteral(
                                 "return { value = 7 }"))
                     .isEmpty());
    const QString path = writeScript(dir, QStringLiteral("main.lua"), QStringLiteral(R"(
plugin = { name = "modular", version = "1.0" }
local h = require("helper")
ide.log("value=" .. h.value)
)"));
    ASSERT_FALSE(path.isEmpty());

    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
        path, &services, tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("value=7")))
        << services.logs.join(QLatin1Char('\n')).toStdString();

    const QString escape = writeScript(
        dir, QStringLiteral("escape.lua"), QStringLiteral(R"(
plugin = { name = "escape", version = "1.0" }
require("../outside")
)"));
    auto rejected = LightCpp::Lua::LuaPluginHost::loadPlugin(
        escape, &services, tightLimits());
    EXPECT_FALSE(rejected.error.isEmpty());
    EXPECT_NE(rejected.error.indexOf(QStringLiteral("outside the plugin "
                                                    "directory")),
              -1)
        << rejected.error.toStdString();
}

TEST(LuaPluginHost, AsyncNetworkAndProcessAnswerInLua)
{
    // The async answers are delivered through the event loop, so this test
    // needs the one QCoreApplication a process may have.
    int argc = 1;
    char name[] = "LightCppLuaTests";
    char* argv[] = {name, nullptr};
    QCoreApplication application(argc, argv);

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString script = QStringLiteral(R"(
plugin = { name = "async", version = "1.0" }
ide.net.request("https://example.com/x", function(status, body, error)
    ide.log("http:" .. status .. ":" .. body .. ":" .. error)
end)
ide.process.run("gcc", {"--version"}, function(code, out, err, error)
    ide.log("proc:" .. code .. ":" .. out .. ":" .. err .. ":" .. error)
end)
)");
    const QString path = writeScript(dir, "async.lua", script);
    ASSERT_FALSE(path.isEmpty());

    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
        path, &services, tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_TRUE(services.pendingHttp);
    ASSERT_TRUE(services.pendingProcess);

    LightCpp::Plugin::HttpResponse response;
    response.status = 200;
    response.body = "ok";
    services.pendingHttp(response);
    // The host answers asynchronously on purpose (see requestAsync), so the
    // test needs an event loop turn before the Lua callback runs.
    QCoreApplication::processEvents();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("http:200:ok:")))
        << services.logs.join(QLatin1Char('\n')).toStdString();

    LightCpp::Plugin::ProcessResult result;
    result.started = true;
    result.exitCode = 0;
    result.standardOutput = "v";
    services.pendingProcess(result);
    QCoreApplication::processEvents();
    EXPECT_TRUE(services.logs.contains(QStringLiteral("proc:0:v::")))
        << services.logs.join(QLatin1Char('\n')).toStdString();
}

TEST(LuaPluginHost, VisualApisRoundTripAndRestoreOnUnload)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString script = writeScript(
        dir, QStringLiteral("visual_test.lua"),
        QStringLiteral(
            "plugin = { name = 'VisualTest', version = '1.0' }\n"
            "ide.ui.setWindowOpacity(0.75)\n"
            "ide.ui.setSurfaceStyle('outputText', { opacity = 0.6, tintColor = '#112233' })\n"
            "local st = ide.ui.surfaceStyle('outputText')\n"
            "assert(st.tintColor == '#112233')\n"
            "assert(ide.ui.themeToken('accent') == '#3b82f6')\n"
            "local all = ide.ui.themeTokens()\n"
            "assert(all.accent == '#3b82f6')\n"
            "ide.ui.repaintSurface('outputText')\n"));
    ASSERT_FALSE(script.isEmpty());
    StubServices services;
    auto loaded = LightCpp::Lua::LuaPluginHost::loadPlugin(
        script, &services, tightLimits());
    ASSERT_TRUE(loaded.error.isEmpty()) << loaded.error.toStdString();
    ASSERT_NE(loaded.plugin, nullptr);
    EXPECT_DOUBLE_EQ(services.opacity, 0.75);
    EXPECT_EQ(services.surfaces
                  .value(LightCpp::Plugin::SurfaceRole::OutputText)
                  .tintColor,
              QStringLiteral("#112233"));
    EXPECT_FALSE(services.repaintedRoles.isEmpty());
    loaded.plugin->shutdown();
    EXPECT_DOUBLE_EQ(services.opacity, 1.0);
    EXPECT_TRUE(services.surfaces
                    .value(LightCpp::Plugin::SurfaceRole::OutputText)
                    .tintColor.isEmpty());
}
