// ShellExtensionTests — every language plugin must actually contribute the
// three things the shell asks of it: a highlighter, a language server and a
// project creator. Loading the real DLLs is deliberate: the interfaces are
// crossed through qobject_cast, which a host-only fake would not exercise.

#include "LightCpp/Plugin/LanguageServer.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"

#include <gtest/gtest.h>

#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QSyntaxHighlighter>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTextDocument>

namespace {

class SilentServices final : public LightCpp::Plugin::IdeServices {
public:
    void log(const QString&) override {}
    [[nodiscard]] QString activeEditorPath() const override { return {}; }
    [[nodiscard]] QString editorText() const override { return {}; }
    void setEditorText(const QString&) override {}
    void insertAtCursor(const QString&) override {}
    void gotoLine(int) override {}
    [[nodiscard]] QStringList actionIds() const override { return {}; }
    [[nodiscard]] QString actionText(const QString&) const override { return {}; }
    void setActionText(const QString&, const QString&) override {}
    [[nodiscard]] QStringList menuIds() const override { return {}; }
    [[nodiscard]] QString menuTitle(const QString&) const override { return {}; }
    void setMenuTitle(const QString&, const QString&) override {}
    void registerCommand(const QString&, const QString&, const QString&,
                         const QString&, std::function<void()>) override
    {
    }
};

void loadAll(LightCpp::Plugin::PluginManager* manager, SilentServices* services)
{
    const QStringList errors =
        manager->loadSharedPlugins(QStringLiteral(LIGHTCPP_BUILT_PLUGIN_DIR),
                                   services);
    ASSERT_TRUE(errors.isEmpty())
        << errors.join(QStringLiteral("; ")).toStdString();
}

struct LanguageCase {
    QString file;
    QString languageId;
    QStringList serverIds;  ///< C++ has two interchangeable engines.
    QString creatorLanguageId;
};

}  // namespace

TEST(ShellExtensions, EveryLanguagePluginHighlightsServersAndCreates)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);
    if (manager.loaded().isEmpty()) {
        GTEST_SKIP() << "no IDE plugins were built in "
                     << LIGHTCPP_BUILT_PLUGIN_DIR;
    }

    const QList<LanguageCase> cases = {
        {QStringLiteral("main.cpp"), QStringLiteral("cpp"),
         {QStringLiteral("clangd"), QStringLiteral("ccls")},
         QStringLiteral("cpp")},
        {QStringLiteral("main.rs"), QStringLiteral("rust"),
         {QStringLiteral("rust-analyzer")}, QStringLiteral("rust")},
        {QStringLiteral("main.go"), QStringLiteral("go"),
         {QStringLiteral("gopls")}, QStringLiteral("go")},
        {QStringLiteral("main.zig"), QStringLiteral("zig"),
         {QStringLiteral("zls")}, QStringLiteral("zig")},
        {QStringLiteral("main.py"), QStringLiteral("python"),
         {QStringLiteral("pyright")}, QStringLiteral("python")},
    };

    for (const LanguageCase& item : cases) {
        const auto* highlighter = manager.highlighterFor(item.file);
        ASSERT_NE(highlighter, nullptr)
            << "no highlighter for " << item.file.toStdString();
        EXPECT_EQ(highlighter->languageId(), item.languageId);

        const auto* server = manager.languageServerFor(item.file);
        ASSERT_NE(server, nullptr)
            << "no language server for " << item.file.toStdString();
        EXPECT_TRUE(item.serverIds.contains(server->id()))
            << "unexpected engine " << server->id().toStdString();
        EXPECT_EQ(server->languageId(), item.languageId);

        LightCpp::Plugin::ProjectCreator* creator = nullptr;
        for (LightCpp::Plugin::ProjectCreator* candidate :
             manager.projectCreators()) {
            if (candidate->languageId() == item.creatorLanguageId) {
                creator = candidate;
                break;
            }
        }
        ASSERT_NE(creator, nullptr)
            << "no project creator for " << item.languageId.toStdString();
        const QList<LightCpp::Plugin::ProjectTemplate> templates =
            creator->templates();
        ASSERT_FALSE(templates.isEmpty());

        QTemporaryDir directory;
        ASSERT_TRUE(directory.isValid());
        QString error;
        const QString descriptor = creator->createProject(
            directory.path(), templates.first().id, QStringLiteral("demo"),
            &error);
        EXPECT_FALSE(descriptor.isEmpty()) << error.toStdString();
        EXPECT_TRUE(QFileInfo::exists(descriptor));
    }
}

namespace {

struct DocumentLanguageCase {
    QString file;
    QString languageId;
    QString serverId;
};

}  // namespace

TEST(ShellExtensions, DocumentLanguagesHighlightAndServe)
{
    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);
    if (manager.loaded().isEmpty()) {
        GTEST_SKIP() << "no IDE plugins were built in "
                     << LIGHTCPP_BUILT_PLUGIN_DIR;
    }

    const QList<DocumentLanguageCase> cases = {
        {QStringLiteral("main.json"), QStringLiteral("json"),
         QStringLiteral("vscode-json-language-server")},
        {QStringLiteral("settings.jsonc"), QStringLiteral("json"),
         QStringLiteral("vscode-json-language-server")},
        {QStringLiteral("data.jsonl"), QStringLiteral("json"),
         QStringLiteral("vscode-json-language-server")},
        {QStringLiteral("config.yaml"), QStringLiteral("yaml"),
         QStringLiteral("yaml-language-server")},
        {QStringLiteral("config.yml"), QStringLiteral("yaml"),
         QStringLiteral("yaml-language-server")},
        {QStringLiteral("style.css"), QStringLiteral("css"),
         QStringLiteral("vscode-css-language-server")},
        {QStringLiteral("index.html"), QStringLiteral("html"),
         QStringLiteral("vscode-html-language-server")},
        {QStringLiteral("app.js"), QStringLiteral("javascript"),
         QStringLiteral("typescript-language-server-js")},
        {QStringLiteral("app.ts"), QStringLiteral("typescript"),
         QStringLiteral("typescript-language-server-ts")},
        {QStringLiteral("Main.java"), QStringLiteral("java"),
         QStringLiteral("jdtls")},
        {QStringLiteral("sample.ini"), QStringLiteral("ini"),
         QStringLiteral("ini-language-server")},
        {QStringLiteral("app.properties"), QStringLiteral("ini"),
         QStringLiteral("ini-language-server")},
    };

    for (const DocumentLanguageCase& item : cases) {
        const auto* provider = manager.highlighterFor(item.file);
        ASSERT_NE(provider, nullptr)
            << "no highlighter for " << item.file.toStdString();
        EXPECT_EQ(provider->languageId(), item.languageId);

        EXPECT_TRUE(provider->filePatterns().contains(
            QStringLiteral("*.") + QFileInfo(item.file).suffix()))
            << "provider does not claim " << item.file.toStdString();

        const auto* server = manager.languageServerFor(item.file);
        ASSERT_NE(server, nullptr)
            << "no language server for " << item.file.toStdString();
        EXPECT_EQ(server->id(), item.serverId);
        EXPECT_EQ(server->languageId(), item.languageId);
    }
}

TEST(ShellExtensions, AssemblyIsHighlightedOnlyOnX86AndArmHosts)
{
    const QString arch = QSysInfo::currentCpuArchitecture().toLower();
    const bool supported = arch == QStringLiteral("x86_64")
                           || arch == QStringLiteral("i386")
                           || arch == QStringLiteral("arm")
                           || arch == QStringLiteral("arm64");

    SilentServices services;
    LightCpp::Plugin::PluginManager manager;
    loadAll(&manager, &services);
    if (manager.loaded().isEmpty()) {
        GTEST_SKIP() << "no IDE plugins were built in "
                     << LIGHTCPP_BUILT_PLUGIN_DIR;
    }

    const QStringList files = {QStringLiteral("boot.asm"), QStringLiteral("crt0.s"),
                               QStringLiteral("startup.S")};
    for (const QString& file : files) {
        const auto* provider = manager.highlighterFor(file);
        if (!supported) {
            EXPECT_EQ(provider, nullptr) << "asm claimed on " << arch.toStdString();
            continue;
        }
        ASSERT_NE(provider, nullptr) << "no highlighter for " << file.toStdString();
        EXPECT_EQ(provider->languageId(), QStringLiteral("asm"));
        EXPECT_TRUE(provider->filePatterns().contains(
            QStringLiteral("*.") + QFileInfo(file).suffix()))
            << "provider does not claim " << file.toStdString();

        QTextDocument document;
        QSyntaxHighlighter* highlighter = provider->createHighlighter(&document);
        EXPECT_NE(highlighter, nullptr);
        delete highlighter;

        // 汇编没有语言服务器：插件只报告 asm languageId，且不声明可用的服务器。
        const auto* server = manager.languageServerFor(file);
        ASSERT_NE(server, nullptr);
        EXPECT_EQ(server->id(), QStringLiteral("asm"));
        EXPECT_FALSE(server->isAvailable());
    }
}
