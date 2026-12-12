#include "LightCpp/App/ProjectScaffolding.hpp"

#include "LightCpp/App/ProjectWizard.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace LightCpp::App {

/// A CMake target/namespace-safe spelling of the user's project name.
QString sanitizedProjectName(const QString& name)
{
    QString out;
    out.reserve(name.size());
    for (const QChar ch : name) {
        const ushort code = ch.unicode();
        const bool asciiLetter = (code >= 'A' && code <= 'Z')
                                 || (code >= 'a' && code <= 'z');
        const bool asciiDigit = code >= '0' && code <= '9';
        out.append(asciiLetter || asciiDigit || code == '_' ? ch
                                                           : QLatin1Char('_'));
    }
    if (out.isEmpty()) {
        out = QStringLiteral("project");
    }
    if (out.front().isDigit()) {
        out.prepend(QLatin1Char('_'));
    }
    return out;
}

namespace {

bool isSafeRelativePath(const QString& relative)
{
    return !relative.isEmpty() && !QDir::isAbsolutePath(relative)
           && relative != QLatin1String("..")
           && !relative.startsWith(QLatin1String("../"))
           && !relative.contains(QLatin1String("/../"))
           && !relative.endsWith(QLatin1String("/.."));
}

bool writeTextFile(const QString& path, const QString& text, QString* error)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error != nullptr) {
            *error = QCoreApplication::translate("MainWindow", "Cannot create %1.")
                         .arg(QFileInfo(path).absolutePath());
        }
        return false;
    }
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)
        || out.write(text.toUtf8()) < 0 || !out.commit()) {
        if (error != nullptr) {
            *error = QCoreApplication::translate("MainWindow", "Cannot write %1.")
                         .arg(path);
        }
        return false;
    }
    return true;
}

}  // namespace

/// Write a declarative project template under `root`. Returns the descriptor
/// path (or `root` when the template has none) and fills `error` on failure.
QString writeProjectTemplate(
    const QString& root,
    const LightCpp::Plugin::ProjectTemplateDefinition& definition,
    const QString& projectName, QString* error)
{
    const QDir base(QFileInfo(root).absoluteFilePath());
    const QString targetName = sanitizedProjectName(projectName);
    const auto expand = [&targetName](QString value) {
        value.replace(QStringLiteral("${PROJECT_NAME}"), targetName);
        return value;
    };
    for (const LightCpp::Plugin::ProjectTemplateFile& file : definition.files) {
        const QString relative = expand(file.relativePath);
        if (!isSafeRelativePath(relative)) {
            if (error != nullptr) {
                *error = QCoreApplication::translate(
                             "MainWindow",
                             "Template file path \"%1\" escapes the project "
                             "directory.")
                             .arg(relative);
            }
            return {};
        }
        if (!writeTextFile(base.filePath(relative), expand(file.contents),
                           error)) {
            return {};
        }
    }
    if (definition.projectDescriptor.isEmpty()) {
        return base.absolutePath();
    }
    const QString descriptorRelative = expand(definition.projectDescriptor);
    if (!isSafeRelativePath(descriptorRelative)) {
        if (error != nullptr) {
            *error = QCoreApplication::translate(
                         "MainWindow",
                         "Template descriptor path \"%1\" escapes the project "
                         "directory.")
                         .arg(descriptorRelative);
        }
        return {};
    }
    const QString descriptor = base.filePath(descriptorRelative);
    if (!QFileInfo::exists(descriptor)) {
        if (error != nullptr) {
            *error = QCoreApplication::translate(
                         "MainWindow", "The template did not create %1.")
                         .arg(descriptor);
        }
        return {};
    }
    return descriptor;
}

/// Generate the Qt class skeleton described on the class-information page.
/// Only the widget bases the wizard offers are accepted; the generated files
/// are written beside the template's CMakeLists.txt.
bool writeGeneratedQtClass(const QString& root,
                           const LightCpp::App::ProjectWizardResult& info,
                           QString* error)
{
    const QString className = info.className.trimmed();
    static const QRegularExpression identifier(
        QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    if (!identifier.match(className).hasMatch()) {
        if (error != nullptr) {
            *error = QCoreApplication::translate(
                         "MainWindow", "The class name is not a valid C++ identifier.");
        }
        return false;
    }
    const QString base = info.baseClass;
    if (base != QLatin1String("QMainWindow")
        && base != QLatin1String("QWidget") && base != QLatin1String("QDialog")) {
        if (error != nullptr) {
            *error = QCoreApplication::translate(
                         "MainWindow", "The selected base class is not supported.");
        }
        return false;
    }
    const QString header = info.headerFile.trimmed();
    const QString source = info.sourceFile.trimmed();
    const QString form = info.generateForm ? info.formFile.trimmed() : QString();
    if (!isSafeRelativePath(header) || !isSafeRelativePath(source)
        || (info.generateForm && !isSafeRelativePath(form))) {
        if (error != nullptr) {
            *error = QCoreApplication::translate(
                         "MainWindow", "A generated class file path escapes the "
                                       "project directory.");
        }
        return false;
    }

    const QString baseInclude = base;
    const QString headerInclude =
        QDir(QFileInfo(source).path()).relativeFilePath(header);
    const QString uiHeader =
        QStringLiteral("ui_") + QFileInfo(form).completeBaseName()
        + QStringLiteral(".h");

    QString headerText = QStringLiteral("#pragma once\n\n#include <%1>\n\n")
                             .arg(baseInclude);
    if (!form.isEmpty()) {
        headerText += QStringLiteral(
                          "QT_BEGIN_NAMESPACE\nnamespace Ui { class %1; }\n"
                          "QT_END_NAMESPACE\n\n")
                          .arg(className);
    }
    headerText += QStringLiteral("class %1 : public %2\n{\n    Q_OBJECT\n\n"
                                 "public:\n    explicit %1(QWidget* parent = nullptr);\n"
                                 "    ~%1() override;\n\n")
                      .arg(className, base);
    if (!form.isEmpty()) {
        headerText += QStringLiteral("private:\n    Ui::%1* ui;\n").arg(className);
    }
    headerText += QStringLiteral("};\n");

    QString sourceText = QStringLiteral("#include \"%1\"\n").arg(headerInclude);
    if (!form.isEmpty()) {
        sourceText += QStringLiteral("#include \"%1\"\n").arg(uiHeader);
    }
    sourceText += QStringLiteral("\n%1::%1(QWidget* parent)\n    : %2(parent)\n")
                      .arg(className, base);
    if (!form.isEmpty()) {
        sourceText += QStringLiteral("    , ui(new Ui::%1)\n{\n    ui->setupUi(this);\n}\n")
                          .arg(className);
        sourceText += QStringLiteral("\n%1::~%1()\n{\n    delete ui;\n}\n")
                          .arg(className);
    } else {
        sourceText += QStringLiteral("{\n}\n\n%1::~%1() = default;\n")
                          .arg(className);
    }

    QString formText;
    if (!form.isEmpty()) {
        const QString widgetClass = base;
        if (base == QLatin1String("QMainWindow")) {
            formText = QStringLiteral(
                           "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                           "<ui version=\"4.0\">\n <class>%1</class>\n"
                           " <widget class=\"QMainWindow\" name=\"%1\">\n"
                           "  <property name=\"geometry\">\n"
                           "   <rect><x>0</x><y>0</y><width>800</width><height>600</height></rect>\n"
                           "  </property>\n"
                           "  <property name=\"windowTitle\"><string>%1</string></property>\n"
                           "  <widget class=\"QWidget\" name=\"centralwidget\"/>\n"
                           "  <widget class=\"QMenuBar\" name=\"menubar\"/>\n"
                           "  <widget class=\"QStatusBar\" name=\"statusbar\"/>\n"
                           " </widget>\n <resources/>\n <connections/>\n</ui>\n")
                           .arg(className);
        } else {
            formText = QStringLiteral(
                           "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                           "<ui version=\"4.0\">\n <class>%1</class>\n"
                           " <widget class=\"%2\" name=\"%1\">\n"
                           "  <property name=\"geometry\">\n"
                           "   <rect><x>0</x><y>0</y><width>800</width><height>600</height></rect>\n"
                           "  </property>\n"
                           "  <property name=\"windowTitle\"><string>%1</string></property>\n"
                           " </widget>\n <resources/>\n <connections/>\n</ui>\n")
                           .arg(className, widgetClass);
        }
    }

    const QString mainText = QStringLiteral(
                                 "#include <QApplication>\n#include \"%1\"\n\n"
                                 "int main(int argc, char* argv[])\n{\n"
                                 "    QApplication app(argc, argv);\n"
                                 "    %2 window;\n    window.show();\n"
                                 "    return app.exec();\n}\n")
                                 .arg(header, className);

    const QDir baseDir(QFileInfo(root).absoluteFilePath());
    if (!writeTextFile(baseDir.filePath(header), headerText, error)
        || !writeTextFile(baseDir.filePath(source), sourceText, error)
        || (!form.isEmpty()
            && !writeTextFile(baseDir.filePath(form), formText, error))
        || !writeTextFile(baseDir.filePath(QStringLiteral("main.cpp")), mainText,
                          error)) {
        return false;
    }
    return true;
}

/// Run `git init` in a freshly created project when the wizard asked for it.
bool initializeGitRepository(const QString& root, const QString& gitPath,
                             QString* error)
{
    QString git = gitPath;
    if (git.isEmpty()) {
        git = QStandardPaths::findExecutable(QStringLiteral("git"));
    }
    if (git.isEmpty()) {
        if (error != nullptr) {
            *error = QCoreApplication::translate("MainWindow", "Git was not found.");
        }
        return false;
    }
    QProcess process;
    process.setWorkingDirectory(QFileInfo(root).absoluteFilePath());
    process.start(git, {QStringLiteral("init")});
    if (!process.waitForStarted(5000) || !process.waitForFinished(20000)
        || process.exitStatus() != QProcess::NormalExit
        || process.exitCode() != 0) {
        if (error != nullptr) {
            *error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        }
        return false;
    }
    return true;
}

}  // namespace LightCpp::App
