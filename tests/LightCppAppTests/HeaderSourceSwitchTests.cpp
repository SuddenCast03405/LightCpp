// HeaderSourceSwitchTests — the counterpart search behind Edit > Switch
// Header/Source.
//
// The action has to work for the two layouts people actually have: header and
// source side by side, and the CMake convention of include/ for headers and
// src/ for sources (with the same sub-directory below them).

#include "LightCpp/App/HeaderSourceSwitch.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using LightCpp::App::findHeaderSourceCounterpart;
using LightCpp::App::headerSourceCandidates;
using LightCpp::App::isHeaderOrSourceFile;

namespace {

void touch(const QString& path, const QString& text = QStringLiteral("// x\n"))
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(text.toUtf8());
}

}  // namespace

TEST(HeaderSourceSwitchTest, RecognisesOnlyCxxHeadersAndSources)
{
    EXPECT_TRUE(isHeaderOrSourceFile(QStringLiteral("/p/a.hpp")));
    EXPECT_TRUE(isHeaderOrSourceFile(QStringLiteral("/p/a.H")));
    EXPECT_TRUE(isHeaderOrSourceFile(QStringLiteral("/p/a.cpp")));
    EXPECT_TRUE(isHeaderOrSourceFile(QStringLiteral("/p/a.cc")));
    EXPECT_FALSE(isHeaderOrSourceFile(QStringLiteral("/p/a.py")));
    EXPECT_FALSE(isHeaderOrSourceFile(QStringLiteral("/p/a.txt")));
    EXPECT_TRUE(headerSourceCandidates(QStringLiteral("/p/a.py")).isEmpty());
}

TEST(HeaderSourceSwitchTest, SameDirectoryIsTheFirstCandidate)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString dir = temp.path();
    const QString cpp = dir + QStringLiteral("/main.cpp");
    const QString hpp = dir + QStringLiteral("/main.hpp");
    touch(cpp);
    touch(hpp);

    const QStringList candidates = headerSourceCandidates(cpp);
    ASSERT_FALSE(candidates.isEmpty());
    // Same directory first: .h, .hh, .hpp, .hxx in that order. They need not
    // exist — the action picks the first that does.
    EXPECT_EQ(candidates.first(), dir + QStringLiteral("/main.h"));
    EXPECT_TRUE(candidates.contains(hpp));
    EXPECT_EQ(findHeaderSourceCounterpart(cpp), hpp);
    EXPECT_EQ(findHeaderSourceCounterpart(hpp), cpp);
}

TEST(HeaderSourceSwitchTest, IncludeAndSrcCounterpartsAreFound)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString root = temp.path();
    const QString header = root + QStringLiteral("/include/net/http.hpp");
    const QString source = root + QStringLiteral("/src/net/http.cpp");
    touch(header);
    touch(source);

    // Header -> source: include/ swaps for src/, sub-path kept.
    EXPECT_EQ(findHeaderSourceCounterpart(header), source);
    // Source -> header: the reverse direction.
    EXPECT_EQ(findHeaderSourceCounterpart(source), header);

    // The same-directory candidates come first, the paired roots after them.
    const QStringList fromSource = headerSourceCandidates(source);
    ASSERT_FALSE(fromSource.isEmpty());
    EXPECT_TRUE(fromSource.first().startsWith(root + QStringLiteral("/src/net/")));
    EXPECT_TRUE(fromSource.contains(header));
}

TEST(HeaderSourceSwitchTest, SourceInProjectRootFindsHeaderUnderInclude)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString root = temp.path();
    const QString source = root + QStringLiteral("/src/main.cpp");
    const QString header = root + QStringLiteral("/include/main.hpp");
    touch(source);
    touch(header);

    // No sub-directory below include/: the file sits directly in src/.
    EXPECT_EQ(findHeaderSourceCounterpart(source), header);
}

TEST(HeaderSourceSwitchTest, CMatterPrefersAHeaderThenASource)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString dir = temp.path();
    const QString c = dir + QStringLiteral("/util.c");
    const QString h = dir + QStringLiteral("/util.h");
    touch(c);
    touch(h);

    EXPECT_EQ(findHeaderSourceCounterpart(c), h);
    EXPECT_EQ(findHeaderSourceCounterpart(h), c);
}

TEST(HeaderSourceSwitchTest, MissingCounterpartIsEmpty)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString source = temp.path() + QStringLiteral("/src/lonely.cpp");
    touch(source);
    EXPECT_TRUE(findHeaderSourceCounterpart(source).isEmpty());
}
