// CppBasePlugin — the C/C++ base plugin: what `cpp-base` actually does.
//
// Until this plugin existed, `plugins/cpp-base/plugin.json` declared "C/C++
// syntax highlighting" while the colouring itself was compiled into the IDE
// (`LightCppApp/Source/CppSyntaxHighlighter.cpp`). The manifest was true in
// the catalogue and false in the binary. Moving the highlighter and its
// token scanner here makes the declaration honest: disable this plugin and
// the editor stops colouring C++, because nothing else knows the keyword
// table.
//
// Scope, matching lightcpp.1.md §1: syntax highlighting, compiler access,
// debug support. Two of the three are implemented here — highlighting and
// the diagnostic grammar the compiler family prints (the "basic compiler
// support" half). Debug support is the layer the debugger plugins build on:
// gdb / lldb / cdb each contribute their own DebuggerSupportProvider, and
// cpp-base is what they depend on, so "only available when a debugger plugin
// is installed" is a fact about the dependency graph rather than a comment.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/UiExtensions.hpp"

namespace LightCpp::Plugin::CppBase {

class CppDiagnosticsParser;

class CppBasePlugin : public QObject,
                      public Plugin,
                      public SyntaxHighlighterProvider,
                      public DiagnosticsParser,
                      public ProjectCreator,
                      public MenuBarActionProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::SyntaxHighlighterProvider
                     LightCpp::Plugin::DiagnosticsParser
                     LightCpp::Plugin::ProjectCreator
                     LightCpp::Plugin::MenuBarActionProvider)

public:
    explicit CppBasePlugin(QObject* parent = nullptr);
    ~CppBasePlugin() override;

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString version() const override;
    [[nodiscard]] QString publisher() const override;
    bool initialize(IdeServices* services) override;
    void shutdown() override;

    // --- SyntaxHighlighterProvider -----------------------------------------
    [[nodiscard]] QString languageId() const override;
    [[nodiscard]] QString displayName() const override;
    [[nodiscard]] QString displayNameForFile(const QString& path) const override;
    [[nodiscard]] QStringList filePatterns() const override;
    [[nodiscard]] QSyntaxHighlighter*
    createHighlighter(QTextDocument* document) const override;

    // --- DiagnosticsParser -------------------------------------------------
    // languageId() is shared with SyntaxHighlighterProvider above — one
    // plugin, one language, so the host routes "cpp" build output to the same
    // plugin that colours "cpp" source.
    bool parseLine(const QString& line, PluginDiagnostic* out) const override;

    // --- ProjectCreator ----------------------------------------------------
    // C++ projects are CMake projects: this writes a CMakeLists.txt and a
    // starter main.cpp; the CMake backend plugin then opens and builds it.
    [[nodiscard]] QList<ProjectTemplate> templates() const override;
    [[nodiscard]] QString createProject(const QString& targetDirectory,
                                        const QString& templateId,
                                        const QString& projectName,
                                        QString* error) override;

    // --- MenuBarActionProvider --------------------------------------------
    // Two C/C++ navigation actions that need no language server: switch
    // between a header and its source, and add the standard includes a file
    // uses but does not include.
    [[nodiscard]] QList<MenuBarAction> menuBarActions() const override;
    void triggerMenuBarAction(const QString& id) override;

private:
    void switchHeaderSource();
    void addMissingIncludes();
    IdeServices* services_ = nullptr;
    std::unique_ptr<CppDiagnosticsParser> diagnostics_;
};

}  // namespace LightCpp::Plugin::CppBase
