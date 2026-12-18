#include "CppBasePlugin.hpp"

#include "CppDiagnosticsParser.hpp"
#include "CppSyntaxHighlighter.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFileInfo>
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

QString CppBasePlugin::displayName() const
{
    return QStringLiteral("C++");
}

QString CppBasePlugin::displayNameForFile(const QString& path) const
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QLatin1String("c")) {
        return QStringLiteral("C");
    }
    if (suffix == QLatin1String("h") || suffix == QLatin1String("hh")
        || suffix == QLatin1String("hpp") || suffix == QLatin1String("hxx")
        || suffix == QLatin1String("h++")) {
        return QStringLiteral("C/C++ Header");
    }
    return displayName();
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

QList<ProjectTemplate> CppBasePlugin::templates() const
{
    ProjectTemplate item;
    item.id = QStringLiteral("cmake-console");
    item.name = tr("C++ (CMake console app)");
    item.description = tr("A CMakeLists.txt and src/main.cpp that build with "
                          "the active kit's compiler.");
    item.defaultProjectName = QStringLiteral("cpp-app");
    item.descriptorFileName = QStringLiteral("CMakeLists.txt");
    return {item};
}

QString CppBasePlugin::createProject(const QString& targetDirectory,
                                     const QString& templateId,
                                     const QString& projectName, QString* error)
{
    Q_UNUSED(templateId);
    QString name = projectName.trimmed();
    if (name.isEmpty()) {
        name = QStringLiteral("cpp-app");
    }
    const QString cmake =
        QStringLiteral("cmake_minimum_required(VERSION 3.20)\n"
                       "project(%1 LANGUAGES CXX)\n\n"
                       "set(CMAKE_CXX_STANDARD 20)\n"
                       "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                       "add_executable(%1 src/main.cpp)\n")
            .arg(name);
    const QString main =
        QStringLiteral("#include <iostream>\n\n"
                       "int main()\n{\n"
                       "    std::cout << \"Hello, world!\" << std::endl;\n"
                       "    return 0;\n"
                       "}\n");
    QString writeError;
    if (!LightCpp::Plugins::Support::writeTextFile(
            QDir(targetDirectory).filePath(QStringLiteral("CMakeLists.txt")),
            cmake, &writeError)
        || !LightCpp::Plugins::Support::writeTextFile(
            QDir(targetDirectory).filePath(QStringLiteral("src/main.cpp")),
            main, &writeError)) {
        if (error != nullptr) {
            *error = writeError;
        }
        return {};
    }
    return QFileInfo(QDir(targetDirectory)
                         .filePath(QStringLiteral("CMakeLists.txt")))
        .absoluteFilePath();
}

}  // namespace LightCpp::Plugin::CppBase
