// BoostSupport — data-test cases and extra command-line arguments.
//
// Boost.Test's runtime discovery lists `BOOST_DATA_TEST_CASE` once; the
// individual runs are named `case/0`, `case/1`, ... only after the dataset
// is evaluated. An IDE that wants to show or run one row therefore needs the
// declaration from the source, which is what this module reads.
//
// Only fixed-size datasets are expanded. `xrange(3)` and a brace list have a
// known length; an arbitrary expression does not, and inventing indices for
// it would produce filters that Boost.Test rejects.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin::BoostTest {

struct DataTestCase {
    QString name;
    QString dataset;    ///< the expression between the first two commas
    QStringList params; ///< the parameter names after the dataset
    int count = 0;      ///< 0 when the dataset size cannot be known statically
};

[[nodiscard]] QList<DataTestCase> dataTestCases(const QString& sourceText);

/// `--run_test=name/index` entries for a data case with a known size.
[[nodiscard]] QStringList dataCaseFilters(const DataTestCase& testCase);

/// Split a user-supplied argument string, honouring quotes and backslashes.
[[nodiscard]] QStringList splitArguments(const QString& text);

}  // namespace LightCpp::Plugin::BoostTest
