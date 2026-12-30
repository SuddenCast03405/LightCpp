#include "WxSupport.hpp"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace LightCpp::Plugins::WxWidgets {

QString findWxConfig()
{
    for (const QString& name :
         {QStringLiteral("wx-config"), QStringLiteral("wx-config-3.2"),
          QStringLiteral("wx-config-3.1"), QStringLiteral("wx-config-3.0"),
          QStringLiteral("wx-config-gtk3")}) {
        const QString path = QStandardPaths::findExecutable(name);
        if (!path.isEmpty()) {
            return path;
        }
    }
    return {};
}

QString wxConfigVersion(const QString& program)
{
    if (program.isEmpty()) {
        return {};
    }
    QProcess process;
    process.start(program, {QStringLiteral("--version")});
    if (!process.waitForFinished(5000) || process.exitCode() != 0) {
        return {};
    }
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}

QStringList WxPreset::configArguments() const
{
    QStringList arguments;
    arguments << QStringLiteral("--%1=%2")
                     .arg(QStringLiteral("static"),
                          staticBuild ? QStringLiteral("yes")
                                      : QStringLiteral("no"));
    arguments << QStringLiteral("--%1=%2")
                     .arg(QStringLiteral("debug"),
                          debug ? QStringLiteral("yes") : QStringLiteral("no"));
    arguments << QStringLiteral("--%1=%2")
                     .arg(QStringLiteral("unicode"),
                          unicode ? QStringLiteral("yes") : QStringLiteral("no"));
    return arguments;
}

QStringList WxPreset::cmakeDefinitions() const
{
    return {QStringLiteral("wxWidgets_USE_STATIC=%1")
                .arg(staticBuild ? QStringLiteral("ON") : QStringLiteral("OFF")),
            QStringLiteral("wxWidgets_USE_DEBUG=%1")
                .arg(debug ? QStringLiteral("ON") : QStringLiteral("OFF")),
            QStringLiteral("wxWidgets_USE_UNICODE=%1")
                .arg(unicode ? QStringLiteral("ON") : QStringLiteral("OFF"))};
}

QList<WxPreset> standardPresets()
{
    QList<WxPreset> presets;
    for (const bool staticBuild : {false, true}) {
        for (const bool debug : {true, false}) {
            WxPreset preset;
            preset.staticBuild = staticBuild;
            preset.debug = debug;
            preset.unicode = true;
            preset.name = QStringLiteral("%1 %2 Unicode")
                              .arg(debug ? QStringLiteral("Debug")
                                         : QStringLiteral("Release"),
                                   staticBuild ? QStringLiteral("static")
                                               : QStringLiteral("shared"));
            presets.append(preset);
        }
    }
    return presets;
}

QString iconResourceScript(const QString& iconPath)
{
    return QStringLiteral("IDI_APP_ICON ICON %1\n")
        .arg(QDir::toNativeSeparators(iconPath));
}

QMap<QString, QString> starterProject(const QString& projectName)
{
    const QString name = projectName.trimmed().isEmpty()
                             ? QStringLiteral("wxapp")
                             : projectName.trimmed();
    const QString className = QStringLiteral("%1App").arg(name);
    const QString frameClass = QStringLiteral("%1Frame").arg(name);

    QMap<QString, QString> files;
    files.insert(QStringLiteral("CMakeLists.txt"),
                 QStringLiteral(
                     "cmake_minimum_required(VERSION 3.20)\n"
                     "project(%1 LANGUAGES CXX)\n\n"
                     "set(CMAKE_CXX_STANDARD 17)\n"
                     "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n\n"
                     "find_package(wxWidgets REQUIRED COMPONENTS core base)\n"
                     "include(${wxWidgets_USE_FILE})\n\n"
                     "add_executable(%1 WIN32\n"
                     "    src/main.cpp\n"
                     ")\n"
                     "target_link_libraries(%1 PRIVATE ${wxWidgets_LIBRARIES})\n")
                     .arg(name));

    files.insert(QStringLiteral("src/main.cpp"),
                 QStringLiteral(
                     "#include <wx/wx.h>\n\n"
                     "class %2 : public wxFrame {\n"
                     "public:\n"
                     "    %2()\n"
                     "        : wxFrame(nullptr, wxID_ANY, \"%1\", wxDefaultPosition,\n"
                     "                  wxSize(800, 600))\n"
                     "    {\n"
                     "        auto* panel = new wxPanel(this);\n"
                     "        auto* label = new wxStaticText(panel, wxID_ANY,\n"
                     "                                      \"Hello, wxWidgets!\",\n"
                     "                                      wxPoint(20, 20));\n"
                     "        wxUnusedVar(label);\n"
                     "        CreateStatusBar();\n"
                     "        SetStatusText(\"%1 ready\");\n"
                     "    }\n\n"
                     "private:\n"
                     "    void OnQuit(wxCommandEvent&) { Close(true); }\n"
                     "    wxDECLARE_EVENT_TABLE();\n"
                     "};\n\n"
                     "wxBEGIN_EVENT_TABLE(%2, wxFrame)\n"
                     "    EVT_MENU(wxID_EXIT, %2::OnQuit)\n"
                     "wxEND_EVENT_TABLE()\n\n"
                     "class %3 : public wxApp {\n"
                     "public:\n"
                     "    bool OnInit() override\n"
                     "    {\n"
                     "        auto* frame = new %2();\n"
                     "        frame->Show();\n"
                     "        return true;\n"
                     "    }\n"
                     "};\n\n"
                     "wxIMPLEMENT_APP(%3);\n")
                     .arg(name, frameClass, className));

    files.insert(QStringLiteral("resources/app.rc"),
                 QStringLiteral("#include <wx/msw/wx.rc>\n"));
    files.insert(QStringLiteral("README.md"),
                 QStringLiteral("# %1\n\n"
                                "wxWidgets starter project. Configure with CMake; "
                                "wxWidgets is located through wx-config on "
                                "Linux/macOS and wxWidgets_ROOT_DIR on Windows.\n")
                     .arg(name));
    return files;
}

}  // namespace LightCpp::Plugins::WxWidgets
