// MarkdownPlugin — implementation.

#include "MarkdownPlugin.hpp"

#include <QFileInfo>
#include <QJsonObject>
#include <QStandardPaths>

#include "MarkdownCore.hpp"
#include "MarkdownSyntaxHighlighter.hpp"

namespace LightCpp::Plugin::Markdown {

namespace {

constexpr const char* kPreviewPanelId = "markdown-preview";
constexpr const char* kOutlinePanelId = "markdown-outline";
constexpr const char* kStatsPanelId = "markdown-stats";

[[nodiscard]] QString resolveExecutable(const QString& overridePath,
                                        const QString& fallbackName)
{
    if (!overridePath.trimmed().isEmpty()) {
        const QFileInfo info(overridePath.trimmed());
        if (info.isAbsolute() && info.exists() && info.isExecutable()) {
            return info.absoluteFilePath();
        }
        return QStandardPaths::findExecutable(overridePath.trimmed());
    }
    return QStandardPaths::findExecutable(fallbackName);
}

}  // namespace

MarkdownPlugin::MarkdownPlugin(QObject* parent) : QObject(parent) {}

MarkdownPlugin::~MarkdownPlugin()
{
    shutdown();
}

QString MarkdownPlugin::name() const
{
    return QStringLiteral("Markdown");
}

QString MarkdownPlugin::version() const
{
    return QStringLiteral("1.0.0");
}

QString MarkdownPlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool MarkdownPlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ == nullptr) {
        return false;
    }

    services_->registerCommand(
        name(), QStringLiteral("preview"), tr("Preview Markdown"),
        QStringLiteral("Ctrl+Shift+M"), [this]() { showPreview(); });
    services_->registerCommand(
        name(), QStringLiteral("outline"), tr("Markdown Outline"), QString(),
        [this]() { showOutline(); });
    services_->registerCommand(
        name(), QStringLiteral("stats"), tr("Markdown Statistics"), QString(),
        [this]() { showStats(); });

    savedSubId_ = services_->subscribe(
        name(), QStringLiteral("file.saved"),
        [this](const QJsonObject& payload) {
            const QString path =
                payload.value(QStringLiteral("path")).toString();
            if (isMarkdownFile(path)) {
                refreshOpenPanels();
            }
        });
    activeChangedSubId_ = services_->subscribe(
        name(), QStringLiteral("editor.activeChanged"),
        [this](const QJsonObject& payload) {
            const QString path =
                payload.value(QStringLiteral("path")).toString();
            if (isMarkdownFile(path)) {
                refreshOpenPanels();
            }
        });

    services_->log(tr(
        "Markdown plugin ready (highlighting, preview, outline, stats, markdownlint, marksman)."));
    return true;
}

void MarkdownPlugin::shutdown()
{
    if (services_ == nullptr) {
        return;
    }
    if (savedSubId_ != 0) {
        services_->unsubscribe(savedSubId_);
        savedSubId_ = 0;
    }
    if (activeChangedSubId_ != 0) {
        services_->unsubscribe(activeChangedSubId_);
        activeChangedSubId_ = 0;
    }
    services_->closePluginPanel(name(), QString::fromLatin1(kPreviewPanelId));
    services_->closePluginPanel(name(), QString::fromLatin1(kOutlinePanelId));
    services_->closePluginPanel(name(), QString::fromLatin1(kStatsPanelId));
    services_->removePluginCommands(name());
    previewOpen_ = false;
    outlineOpen_ = false;
    services_ = nullptr;
}

QString MarkdownPlugin::languageId() const
{
    return QStringLiteral("markdown");
}

QString MarkdownPlugin::displayName() const
{
    return tr("Markdown");
}

QString MarkdownPlugin::displayNameForFile(const QString& path) const
{
    if (isMarkdownFile(path)) {
        return tr("Markdown Document");
    }
    return displayName();
}

QStringList MarkdownPlugin::filePatterns() const
{
    return markdownFilePatterns();
}

QSyntaxHighlighter*
MarkdownPlugin::createHighlighter(QTextDocument* document) const
{
    return new MarkdownSyntaxHighlighter(document);
}

QString MarkdownPlugin::id() const
{
    return QStringLiteral("marksman");
}

bool MarkdownPlugin::isAvailable() const
{
    return !QStandardPaths::findExecutable(QStringLiteral("marksman")).isEmpty();
}

LanguageServerLaunch
MarkdownPlugin::launch(const LanguageServerContext& context) const
{
    LanguageServerLaunch out;
    out.id = id();
    out.languageId = languageId();
    out.program =
        resolveExecutable(context.toolPath, QStringLiteral("marksman"));
    if (out.program.isEmpty()) {
        out.notes.append(QStringLiteral("marksman not found on PATH."));
        return out;
    }
    out.arguments = {QStringLiteral("server")};
    out.notes.append(QStringLiteral("marksman: %1").arg(out.program));
    return out;
}

bool MarkdownPlugin::isAvailable(const FormatOptions& options) const
{
    return !resolveExecutable(options.toolPath, QStringLiteral("prettier"))
                .isEmpty();
}

FormatCommand
MarkdownPlugin::commandForBuffer(const QString& filePath,
                                 const FormatOptions& options) const
{
    FormatCommand cmd;
    cmd.program =
        resolveExecutable(options.toolPath, QStringLiteral("prettier"));
    if (cmd.program.isEmpty()) {
        cmd.program = QStringLiteral("prettier");
    }
    cmd.arguments = {QStringLiteral("--parser"), QStringLiteral("markdown")};
    if (!filePath.isEmpty()) {
        cmd.arguments.append(QStringLiteral("--stdin-filepath"));
        cmd.arguments.append(filePath);
    }
    return cmd;
}

FormatCommand
MarkdownPlugin::commandForFile(const QString& filePath,
                               const FormatOptions& options) const
{
    FormatCommand cmd;
    cmd.program =
        resolveExecutable(options.toolPath, QStringLiteral("prettier"));
    if (cmd.program.isEmpty()) {
        cmd.program = QStringLiteral("prettier");
    }
    cmd.arguments = {QStringLiteral("--parser"), QStringLiteral("markdown"),
                     QStringLiteral("--write"), filePath};
    return cmd;
}

bool MarkdownPlugin::parseLine(const QString& line, PluginDiagnostic* out) const
{
    return parseMarkdownLintLine(line, out);
}

void MarkdownPlugin::showPreview()
{
    if (services_ == nullptr) {
        return;
    }
    const QString path = services_->activeEditorPath();
    const QString title = path.isEmpty()
                              ? tr("Markdown Preview")
                              : QStringLiteral("%1 — %2")
                                    .arg(tr("Markdown Preview"),
                                         QFileInfo(path).fileName());
    const QString html = wrapPreviewDocument(
        renderMarkdownHtml(services_->editorText()), title);
    previewOpen_ = true;
    services_->showPluginPanel(name(), QString::fromLatin1(kPreviewPanelId),
                               title, html);
}

void MarkdownPlugin::showOutline()
{
    if (services_ == nullptr) {
        return;
    }
    const auto headings = parseOutline(services_->editorText());
    outlineOpen_ = true;
    services_->showPluginPanel(
        name(), QString::fromLatin1(kOutlinePanelId), tr("Markdown Outline"),
        wrapPreviewDocument(buildOutlineHtml(headings), tr("Markdown Outline")));
}

void MarkdownPlugin::showStats()
{
    if (services_ == nullptr) {
        return;
    }
    const QString path = services_->activeEditorPath();
    const QString fileName = QFileInfo(path).fileName();
    const MarkdownStats stats = computeStats(services_->editorText());
    services_->showPluginPanel(
        name(), QString::fromLatin1(kStatsPanelId), tr("Markdown Statistics"),
        wrapPreviewDocument(buildStatsHtml(stats, fileName),
                            tr("Markdown Statistics")));
}

void MarkdownPlugin::refreshOpenPanels()
{
    if (previewOpen_) {
        showPreview();
    }
    if (outlineOpen_) {
        showOutline();
    }
}

}  // namespace LightCpp::Plugin::Markdown
