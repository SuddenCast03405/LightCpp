// CTestPresets — the run settings a project already wrote down.
//
// `CMakePresets.json` (and the `CTestPresets.json` CMake writes into the
// build tree) describe how the project is meant to be tested: how many cases
// at once, how long one case may take, which labels are the fast set, and
// what environment the tests need. Ignoring that file means the IDE runs the
// project differently from the way its own authors run it, which is exactly
// the kind of drift a test panel should not introduce.
//
// Only the fields that change the command line are read. The rest of the
// schema (inheritance, `$penv{}` references, output handlers) is deliberately
// left to CMake: half-expanding it here would be worse than not expanding it,
// because a preset that silently resolves to different values is impossible
// to debug.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Testing {

/// One test preset, reduced to what a run needs.
struct CtestPreset {
    /// `name` as written in the file — what the combo box shows.
    QString name;
    /// The configure preset it belongs to; empty when it names none.
    QString configurePreset;
    /// `filter.include.label`, all of them. Empty = no label selection.
    QStringList labels;
    /// `filter.include.name`, a regex; empty = every case.
    QString nameFilter;
    /// `execution.jobs`; 0 when absent or not a plain number.
    int parallelJobs = 0;
    /// `execution.timeout` in seconds; 0 when absent.
    int timeoutSec = 0;
    /// `output.outputOnFailure`; true when the file says nothing, which is
    /// also the behaviour a run the IDE shows wants.
    bool outputOnFailure = true;
    /// `execution.environment` as KEY=VALUE entries.
    QStringList environment;

    [[nodiscard]] bool isValid() const { return !name.isEmpty(); }
};

/// Every test preset in `directory`, in file order.
///
/// Looks for `CTestPresets.json` first (the generated copy lives in the build
/// directory) and then `CMakePresets.json` (the source one lives in the
/// project directory). A missing file is not an error — most projects have
/// none — so `*error` stays empty; only a file that exists and cannot be
/// parsed sets it.
[[nodiscard]] QList<CtestPreset>
loadCtestPresets(const QString& directory, QString* error = nullptr);

}  // namespace LightCpp::Testing
