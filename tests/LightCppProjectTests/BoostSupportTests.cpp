// BOOST_DATA_TEST_CASE expansion and argument splitting.

#include <gtest/gtest.h>

#include "BoostSupport.hpp"

namespace Boost = LightCpp::Plugin::BoostTest;

TEST(BoostSupport, ExpandsXrangeDataCases)
{
    const QString source =
        "BOOST_DATA_TEST_CASE(squares, boost::unit_test::data::xrange(3), i)\n"
        "{\n"
        "    BOOST_TEST(i * i >= 0);\n"
        "}\n";
    const auto cases = Boost::dataTestCases(source);
    ASSERT_EQ(cases.size(), 1);
    EXPECT_EQ(cases.first().name, QStringLiteral("squares"));
    EXPECT_EQ(cases.first().count, 3);
    EXPECT_EQ(cases.first().params, QStringList{QStringLiteral("i")});
    EXPECT_EQ(Boost::dataCaseFilters(cases.first()),
              (QStringList{QStringLiteral("--run_test=squares/0"),
                           QStringLiteral("--run_test=squares/1"),
                           QStringLiteral("--run_test=squares/2")}));
}

TEST(BoostSupport, ExpandsBraceListAndIgnoresUnknownSize)
{
    const QString source =
        "BOOST_DATA_TEST_CASE(list, std::vector<int>{1, 2, 3}, value) { }\n"
        "BOOST_DATA_TEST_CASE(dynamic, make_dataset(), value) { }\n";
    const auto cases = Boost::dataTestCases(source);
    ASSERT_EQ(cases.size(), 2);
    EXPECT_EQ(cases.at(0).count, 3);
    EXPECT_EQ(cases.at(1).count, 0);
    EXPECT_TRUE(Boost::dataCaseFilters(cases.at(1)).isEmpty());
}

TEST(BoostSupport, SplitsQuotedArguments)
{
    EXPECT_EQ(Boost::splitArguments(QStringLiteral("--log_level=all \"a b\" c")),
              (QStringList{QStringLiteral("--log_level=all"),
                           QStringLiteral("a b"), QStringLiteral("c")}));
}
