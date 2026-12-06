#include "CppBasePlugin.hpp"

#include "CppDiagnosticsParser.hpp"
#include "CppSyntaxHighlighter.hpp"

#include <QTextDocument>

namespace LightCpp::Plugin::CppBase {

namespace {

/// The extensions the C/C++ base plugin colours. Header and inline-file
/// spellings that compilers accept are listed too; a project that uses a
/// private extension can still get colouring by adding a plugin, which is
/// the point of the split.
const QStringList kCppPatterns = {
    QStringLiteral("*.c"),    QStringLiteral("*.cc"),
    QStringLiteral("*.cpp"),  QStringLiteral("*.cxx"),
    QStringLiteral("*.c++"),  QStringLiteral("*.h"),
    QStringLiteral("*.hh"),   QStringLiteral("*.hpp"),
    QStringLiteral("*.hxx"),  QStringLiteral("*.h++"),
    QStringLiteral("*.inl"),  QStringLiteral("*.ipp"),
    QStringLiteral("*.tpp"),
};

}  // namespace

CppBasePlugin::CppBasePlugin(QObject* parent)
    : QObject(parent), diagnostics_(std::make_unique<CppDiagnosticsParser>()) {}

CppBasePlugin::~CppBasePlugin() = default;

QString CppBasePlugin::name() const
{
    return QStringLiteral("C/C++ Base");
}

QString CppBasePlugin::version() const
{
    return QStringLiteral("0.1.0");
}

QString CppBasePlugin::publisher() const
{
    return QStringLiteral("LightCpp");
}

bool CppBasePlugin::initialize(IdeServices* services)
{
    services_ = services;
    if (services_ != nullptr) {
        services_->log(QStringLiteral(
            "C/C++ Base: highlighting %1 file patterns, "
            "parsing GCC/Clang/MSVC diagnostics")
                           .arg(kCppPatterns.size()));
    }
    return true;
}

void CppBasePlugin::shutdown()
{
    services_ = nullptr;
}

QString CppBasePlugin::languageId() const
{
    return QStringLiteral("cpp");
}

QStringList CppBasePlugin::filePatterns() const
{
    return kCppPatterns;
}

QSyntaxHighlighter*
CppBasePlugin::createHighlighter(QTextDocument* document) const
{
    if (document == nullptr) {
        return nullptr;
    }
    // QSyntaxHighlighter parents itself to the document, so the editor needs
    // no extra ownership code: deleting the document deletes the highlighter.
    return new CppSyntaxHighlighter(document);
}

bool CppBasePlugin::parseLine(const QString& line, PluginDiagnostic* out) const
{
    return diagnostics_ != nullptr && diagnostics_->parseLine(line, out);
}

}  // namespace LightCpp::Plugin::CppBase
