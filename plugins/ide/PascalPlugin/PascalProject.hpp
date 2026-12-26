// PascalProject — Free Pascal / Object Pascal / Delphi project parsing.
//
// The IDE project descriptors are Lazarus `.lpi`, program files (`.lpr`,
// `.dpr`, `.pas`, `.pp`) and Delphi packages (`.dpk`). The parser extracts only
// what the build and run actions need: the main source, the output name and
// whether there is an executable at all.

#pragma once

#include <QString>
#include <QStringList>

#include "LanguageToolSettings.hpp"

namespace LightCpp::Plugin::Pascal {

namespace Support = LightCpp::Plugins::Support;

struct PascalProject {
    QString descriptorPath;
    QString projectDir;
    QString entryFile;
    QString name;
    QString outputFile;
    /// "program", "library", "package", "unit" or empty when undeclared.
    QString unitKind;
    /// True for a Lazarus `.lpi`; the backend prefers lazbuild for those.
    bool lazarusProject = false;
    bool executable = false;
    int sourceCount = 0;

    [[nodiscard]] static bool canOpen(const QString& path);
    [[nodiscard]] bool open(const QString& path, QString* error);
    [[nodiscard]] static QStringList sourceSuffixes();

    [[nodiscard]] QStringList
    fpcArguments(const Support::LanguageToolSettings& settings,
                 const QString& configuration) const;
    [[nodiscard]] QStringList
    lazbuildArguments(const Support::LanguageToolSettings& settings) const;

private:
    [[nodiscard]] QString relativeEntry() const;
};

}  // namespace LightCpp::Plugin::Pascal
