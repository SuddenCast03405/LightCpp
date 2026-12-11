// DefaultSettings — the starter configuration written on first run.
//
// The IDE core writes only what it owns: fonts, encodings, editor limits and
// the default preferences document. Everything that names a *tool* — which
// compiler, which debugger, which language server, which build tool, which
// flags a kit starts with — comes from the ToolchainProvider plugins. The
// core has no list of program names, so a plugin that is disabled simply
// contributes nothing: no toolchain document, no kit, and defaults.json keeps
// only the git path.

#include "LightCpp/App/DefaultSettings.hpp"

#include "LightCpp/Plugin/ToolchainLocator.hpp"
#include "LightCpp/Plugin/ToolchainProvider.hpp"
#include "LightCpp/Settings/SettingsJson.hpp"
#include "LightCpp/Settings/SettingsStore.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace LightCpp::App::DefaultSettings {

namespace {

using LightCpp::Plugin::ToolCandidate;
using LightCpp::Plugin::ToolchainPreset;
using LightCpp::Settings::GlobalDefaults;
using LightCpp::Settings::Kit;
using LightCpp::Settings::KitBuildConfiguration;
using LightCpp::Settings::Preferences;
using LightCpp::Settings::Toolchain;

/// Merged tool vocabulary of every provider: the core works from this list
/// and never from a compiled-in name.
QList<ToolCandidate> mergeCandidates(
    const QList<const LightCpp::Plugin::ToolchainProvider*>& providers)
{
    QList<ToolCandidate> out;
    QSet<QString> seen;
    for (const LightCpp::Plugin::ToolchainProvider* provider : providers) {
        if (provider == nullptr) {
            continue;
        }
        for (const ToolCandidate& candidate : provider->toolCandidates()) {
            if (seen.contains(candidate.role)) {
                continue;
            }
            seen.insert(candidate.role);
            out.append(candidate);
        }
    }
    return out;
}

/// The bin directory of a toolchain shipped next to the IDE:
/// <exe>/MinGW64, <exe>/Clang64, <exe>/MinGW32, <exe>/Clang32. A directory
/// only qualifies when a provider recognizes an *identifying* tool there.
QString portableToolchainBin(const QList<ToolCandidate>& candidates)
{
    const QString exeDir = QCoreApplication::applicationDirPath();
    const QStringList names = {QStringLiteral("MinGW64"),
                               QStringLiteral("Clang64"),
                               QStringLiteral("MinGW32"),
                               QStringLiteral("Clang32")};
    for (const QString& name : names) {
        const QString dir = QDir(exeDir).filePath(name);
        if (!QFileInfo(dir).isDir()) {
            continue;
        }
        const QString bin = QDir(dir).filePath(QStringLiteral("bin"));
        const QString searchDir = QFileInfo(bin).isDir() ? bin : dir;
        for (const ToolCandidate& candidate : candidates) {
            if (!candidate.identifiesToolchain) {
                continue;
            }
            if (!LightCpp::Plugin::ToolchainLocator::findInBin(
                     searchDir, candidate.fileNames)
                     .isEmpty()) {
                return searchDir;
            }
        }
    }
    return {};
}

/// Every tool of `bin` a provider recognizes, recorded under its role.
Toolchain toolchainFromBin(const QString& bin, const QString& id,
                           const QString& name,
                           const QList<ToolCandidate>& candidates)
{
    Toolchain out;
    out.id = id;
    out.name = name;
    for (const ToolCandidate& candidate : candidates) {
        const QString path = LightCpp::Plugin::ToolchainLocator::findInBin(
            bin, candidate.fileNames);
        if (path.isEmpty()) {
            continue;
        }
        if (candidate.group == QLatin1String("compiler")
            || candidate.group == QLatin1String("debugger")) {
            out.compilers.insert(candidate.role, path);
        } else if (candidate.role == QLatin1String("clangd")) {
            out.clangd = path;
        } else if (candidate.role == QLatin1String("clangFormat")) {
            out.clangFormat = path;
        } else {
            out.buildTools.insert(candidate.role, path);
        }
    }
    return out;
}

/// Debug/Release pair from a preset: the preset names the flags, the core
/// only knows the two configuration names the build system ships.
QList<KitBuildConfiguration> presetConfigurations(const ToolchainPreset& preset)
{
    QList<KitBuildConfiguration> out;
    for (const ToolchainPreset::Configuration& config : preset.configurations) {
        KitBuildConfiguration entry;
        entry.name = config.name;
        entry.inheritFromKit = true;
        entry.compileFlags = config.compilerArgs;
        entry.linkFlags = config.linkerArgs;
        entry.cppStandard = config.languageStandard;
        entry.buildToolArgs.insert(
            QStringLiteral("cmake"),
            {QStringLiteral("-DCMAKE_BUILD_TYPE=%1").arg(config.name)});
        out.append(entry);
    }
    return out;
}

Kit presetKit(const ToolchainPreset& preset, const QString& toolchainId,
              bool isDefault)
{
    Kit kit;
    kit.id = preset.id;
    kit.name = preset.name;
    kit.enabled = true;
    kit.isDefault = isDefault;
    kit.inheritToolchain = true;
    kit.toolchainId = toolchainId;
    kit.compilerFamily = preset.compilerFamily;
    kit.cppStandard = preset.languageStandard;
    kit.compileFlags = {QStringLiteral("-Wall"), QStringLiteral("-Wextra")};
    kit.linkFlags = kit.compileFlags;
    kit.clangFormatStyle = QStringLiteral("file");
    kit.clangdFallbackStyle = QStringLiteral("file");
    kit.buildConfigurations = presetConfigurations(preset);
    return kit;
}

Preferences starterPreferences()
{
    Preferences prefs;
#ifdef Q_OS_WIN
    prefs.toolbarFont.family = QStringLiteral("Segoe UI");
    prefs.editorFont.family = QStringLiteral("Cascadia Mono");
    prefs.outputFont.family = QStringLiteral("Cascadia Mono");
#else
    prefs.toolbarFont.family =
        QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    prefs.editorFont.family =
        QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    prefs.outputFont.family = prefs.editorFont.family;
#endif
    prefs.toolbarFont.size = 9;
    prefs.editorFont.size = 11;
    prefs.outputFont.size = 10;

    prefs.defaultEncoding = QStringLiteral("UTF-8");
    prefs.detectionPriority = {QStringLiteral("UTF-8 BOM"),
                               QStringLiteral("UTF-8"),
                               QStringLiteral("GB18030"),
                               QStringLiteral("GBK"),
                               QStringLiteral("UTF-16LE"),
                               QStringLiteral("UTF-16BE"),
                               QStringLiteral("Windows-1252")};
    prefs.lineEndingDefault = QStringLiteral("auto");
    prefs.checkCompilersAtStartup = true;

    prefs.largeFile.syntaxHighlightDisabledAboveMB = 5;
    prefs.largeFile.indexDisabledAboveMB = 20;
    prefs.largeFile.parseDisabledAboveMB = 10;

    // "Program Output" (captured in the IDE) is the default run mode;
    // "consolePauser" switches to the external ConsolePauser.exe console.
    prefs.programOutput = QStringLiteral("program");
    return prefs;
}

}  // namespace

WriteResult ensureDefaultConfigFiles(
    const QString& dir,
    const QList<const LightCpp::Plugin::ToolchainProvider*>& providers)
{
    WriteResult result;
    if (dir.isEmpty()) {
        return result;
    }

    const QList<ToolCandidate> candidates = mergeCandidates(providers);

    // Prefer a toolchain shipped next to the IDE; otherwise use the host
    // compiler directory the providers' identifying tools lead to.
    QString bin = portableToolchainBin(candidates);
    bool bundled = !bin.isEmpty();
    if (bin.isEmpty()) {
        QStringList compilerNames;
        for (const ToolCandidate& candidate : candidates) {
            if (candidate.identifiesToolchain) {
                compilerNames.append(candidate.fileNames);
            }
        }
        if (!compilerNames.isEmpty()) {
            bin = LightCpp::Plugin::ToolchainLocator::hostBin(compilerNames);
        }
    }

    QList<Toolchain> toolchains;
    QList<Kit> kits;
    if (!bin.isEmpty()) {
        const QString exeDir = QCoreApplication::applicationDirPath();
        const QString relativeToApp = QDir(exeDir).relativeFilePath(bin);
        const QString normalized = QDir::fromNativeSeparators(relativeToApp);
        bundled = bundled && !QDir::isAbsolutePath(relativeToApp)
                  && normalized != QLatin1String("..")
                  && !normalized.startsWith(QStringLiteral("../"));
        const QString dirName =
            bundled ? QFileInfo(bin).dir().dirName() : QStringLiteral("System");
        const QString id = bundled ? dirName.toLower()
                                   : QStringLiteral("system");
        Toolchain toolchain = toolchainFromBin(bin, id, dirName, candidates);
        if (toolchain.isValid()) {
            toolchains.append(toolchain);
            // One kit per family is enough for a starter; the order is the
            // providers' order, so a GCC-first plugin wins the default.
            for (const LightCpp::Plugin::ToolchainProvider* provider : providers) {
                if (provider == nullptr || kits.size() >= 2) {
                    continue;
                }
                for (const ToolchainPreset& preset : provider->presets()) {
                    if (kits.size() >= 2) {
                        break;
                    }
                    Kit kit = presetKit(preset, toolchain.id, kits.isEmpty());
                    if (kits.isEmpty() && !preset.defaultKitName.isEmpty()) {
                        kit.name = preset.defaultKitName;
                    }
                    kits.append(kit);
                }
            }
        }
    }

    // --- defaults.json -------------------------------------------------------
    GlobalDefaults defaults;
    if (!kits.isEmpty()) {
        defaults.defaultKitId = kits.first().id;
    }
    defaults.defaultBuildConfiguration = QStringLiteral("Debug");
    defaults.gitPath = LightCpp::Plugin::ToolchainLocator::locateTool(
        QString(), {QStringLiteral("git"), QStringLiteral("git.exe")});

    // Write what there is to write; skip files the user already has.
    const auto writeOnce = [&dir, &result](const QString& fileName,
                                           const QJsonDocument& document) {
        const QString path = QDir(dir).filePath(fileName);
        if (QFileInfo::exists(path)) {
            result.kept.append(path);
            return;
        }
        if (LightCpp::Settings::SettingsStore::writeDocument(path, document)) {
            result.written.append(path);
        }
    };

    if (!toolchains.isEmpty()) {
        QJsonArray toolchainArray;
        for (const Toolchain& toolchain : toolchains) {
            toolchainArray.append(LightCpp::Settings::toJson(toolchain));
        }
        writeOnce(QStringLiteral("toolchains.json"), QJsonDocument(toolchainArray));
    }
    if (!kits.isEmpty()) {
        QJsonArray kitArray;
        for (const Kit& kit : kits) {
            kitArray.append(LightCpp::Settings::toJson(kit));
        }
        writeOnce(QStringLiteral("kits.json"), QJsonDocument(kitArray));
    }
    if (!defaults.defaultKitId.isEmpty() || !defaults.gitPath.isEmpty()) {
        writeOnce(QStringLiteral("defaults.json"),
                  QJsonDocument(LightCpp::Settings::toJson(defaults)));
    }
    writeOnce(QStringLiteral("preferences.json"),
              QJsonDocument(LightCpp::Settings::toJson(starterPreferences())));

    return result;
}

}  // namespace LightCpp::App::DefaultSettings
