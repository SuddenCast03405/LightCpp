// CtestPresets — read the test half of CMakePresets.json.
//
// CMake's own presets file is where a project already states how its tests
// are meant to run: execution.jobs, execution.timeout, the environment, and
// include/exclude filters by name or label. CTest itself has no preset file;
// `ctest --preset <name>` reads this one. The IDE runs ctest directly, so it
// has to read the same file and turn the selected preset into arguments.
//
// A separate `CTestPresets.json` with a top-level `testPresets` array is also
// accepted: some projects keep test presets out of the build presets file.

#pragma once

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

namespace LightCpp::Plugin::Ctest {

struct CtestPreset {
    QString name;
    QString configurePreset;
    int jobs = 0;
    int timeoutSeconds = 0;
    bool outputOnFailure = false;
    QString outputJUnitFile;
    QString includeName;
    QString excludeName;
    QStringList includeLabels;
    QStringList excludeLabels;
    QMap<QString, QString> environment;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
};

/// Every test preset declared in `<projectDir>/CMakePresets.json` and, when
/// present, `<projectDir>/CTestPresets.json`.
[[nodiscard]] QVector<CtestPreset> readCtestPresets(const QString& projectDir);

/// The preset named `name`, or an empty preset.
[[nodiscard]] CtestPreset findCtestPreset(const QString& projectDir,
                                          const QString& name);

}  // namespace LightCpp::Plugin::Ctest
