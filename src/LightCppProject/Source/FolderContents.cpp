#include "LightCpp/Project/FolderContents.hpp"

#include "LightCpp/Plugin/PluginManager.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

namespace LightCpp::Project {
namespace {

const QString kCmakeLists = QStringLiteral("CMakeLists.txt");

}  // namespace

bool isDirectory(const QString& path)
{
    return !path.isEmpty() && QFileInfo(path).isDir();
}

std::optional<ProjectFile>
projectFileIn(const QString& dir,
              const LightCpp::Plugin::PluginManager* plugins)
{
    if (!isDirectory(dir)) {
        return std::nullopt;
    }
    const QDir directory(dir);

    // Case-insensitive, like openProjectFile(): the file is CMakeLists.txt on
    // every platform CMake runs on, but Windows will hand back whatever the
    // user actually typed.
    const QStringList entries = directory.entryList(QDir::Files | QDir::Readable,
                                                   QDir::Name);
    for (const QString& name : entries) {
        if (name.compare(kCmakeLists, Qt::CaseInsensitive) == 0) {
            return ProjectFile{directory.absoluteFilePath(name), true};
        }
    }

    // Every other format is the plugins' business. The suffix table that used
    // to live here ("vcxproj, vcproj, dsw, dsp, dev") is gone on purpose: it
    // called a .dev folder a project even when no plugin could open it, and it
    // ranked two formats (`dsw`, `dsp`) that nothing implements above one that
    // does. Now "is this a project" is answered by whoever can actually open
    // it, and the precedence between formats is the rank each backend
    // declares (ProjectBackend::descriptorPriority).
    if (plugins == nullptr) {
        return std::nullopt;
    }
    const QString descriptor = plugins->projectDescriptorIn(dir);
    if (descriptor.isEmpty()) {
        return std::nullopt;
    }
    return ProjectFile{descriptor, false};
}

}  // namespace LightCpp::Project
