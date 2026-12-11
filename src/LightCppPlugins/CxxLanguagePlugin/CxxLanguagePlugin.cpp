// CxxLanguagePlugin — C 与 C++ 的"语言户口"。
//
// 它只负责"这是不是 C/C++、怎么显示"，不负责编译器：编译器位置与选项在
// CppToolchainPlugin 里（后者依赖本插件）。这样拆开，是因为两者变化节奏
// 完全不同 —— 语言规则几乎不动，工具链设置天天被用户改。
//
// 本插件提供：
//   * languages: "lang-c"、"lang-cpp"，primaryLanguage: "lang-cpp"
//   * fileExtensions: c/cpp/cc/cxx/h/hpp/hh/hxx/inl/ipp/ixx/cppm/hxx
//   * displayName: "C++" / "C"
//   * languageIdForFile: c/h → "c"，其余 → "cpp"
//   * switchHeaderSource: .h ↔ .cpp 等（核心不再知道这条规则）
//   * createHighlighter: 把 CppSyntaxHighlighter 交给编辑器

#include "CppSyntaxHighlighter.hpp"
#include "LightCpp/Plugin/LanguageSupport.hpp"
#include "LightCpp/Plugin/Plugin.hpp"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QTextDocument>
#include <QObject>
#include <QStringList>

namespace LightCpp::Plugins::Cxx {

namespace {

const QStringList kCppExtensions = {
    QStringLiteral("cpp"), QStringLiteral("cc"),  QStringLiteral("cxx"),
    QStringLiteral("c++"), QStringLiteral("hpp"), QStringLiteral("hh"),
    QStringLiteral("hxx"), QStringLiteral("h++"), QStringLiteral("inl"),
    QStringLiteral("ipp"), QStringLiteral("ixx"), QStringLiteral("cppm")};

const QStringList kCExtensions = {QStringLiteral("c")};

}  // namespace

class CxxLanguagePlugin final : public QObject,
                                public LightCpp::Plugin::Plugin,
                                public LightCpp::Plugin::LanguageSupport {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)

public:
    QString name() const override { return QStringLiteral("CxxLanguage"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(tr("C/C++ language support ready (%1 extensions).")
                               .arg(kCppExtensions.size() + kCExtensions.size()));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    // --- LanguageSupport -----------------------------------------------------
    QStringList languages() const override
    {
        return {QStringLiteral("lang-cpp"), QStringLiteral("lang-c")};
    }

    QStringList fileExtensions() const override
    {
        return kCppExtensions + kCExtensions;
    }

    QString primaryLanguage() const override { return QStringLiteral("lang-cpp"); }

    QString displayName() const override { return QStringLiteral("C/C++"); }

    QString languageIdForFile(const QString& filePath) const override
    {
        const QString suffix = QFileInfo(filePath).suffix().toLower();
        if (suffix == QLatin1String("c") || suffix == QLatin1String("h")) {
            return QStringLiteral("c");  // .h is ambiguous; clangd resolves it
        }
        return QStringLiteral("cpp");
    }

    QString switchHeaderSource(const QString& filePath) const override
    {
        const QFileInfo info(filePath);
        const QString dir = info.absolutePath();
        const QString stem = info.completeBaseName();
        const QString suffix = info.suffix().toLower();

        static const QHash<QString, QStringList> pairs = {
            {QStringLiteral("h"), {QStringLiteral("c"), QStringLiteral("cpp"),
                                   QStringLiteral("cc"), QStringLiteral("cxx")}},
            {QStringLiteral("hpp"), {QStringLiteral("cpp"), QStringLiteral("cc")}},
            {QStringLiteral("hh"), {QStringLiteral("cc")}},
            {QStringLiteral("hxx"), {QStringLiteral("cxx")}},
        };
        const auto header = pairs.constFind(suffix);
        if (header != pairs.constEnd()) {
            for (const QString& candidate : *header) {
                const QString path =
                    QDir(dir).filePath(stem + QLatin1Char('.') + candidate);
                if (QFileInfo::exists(path)) {
                    return path;
                }
            }
            // No existing source: propose the first one so "switch" can also
            // create the sibling when the editor chooses to.
            return QDir(dir).filePath(stem + QLatin1Char('.') + header->first());
        }

        static const QHash<QString, QString> reverse = {
            {QStringLiteral("c"), QStringLiteral("h")},
            {QStringLiteral("cpp"), QStringLiteral("hpp")},
            {QStringLiteral("cc"), QStringLiteral("hh")},
            {QStringLiteral("cxx"), QStringLiteral("hxx")},
        };
        const auto source = reverse.constFind(suffix);
        if (source != reverse.constEnd()) {
            const QString path =
                QDir(dir).filePath(stem + QLatin1Char('.') + source.value());
            if (QFileInfo::exists(path)) {
                return path;
            }
        }
        return {};
    }

    LightCpp::Plugin::LanguageHighlighter* createHighlighter(
        void* textDocument) const override
    {
        auto* document = static_cast<QTextDocument*>(textDocument);
        auto* highlighter = new CppSyntaxHighlighter(document);
        // 宿主按 LanguageHighlighter* 持有，文档归属已由构造函数建立。
        return highlighter;
    }

private:
    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::Cxx

#include "CxxLanguagePlugin.moc"
