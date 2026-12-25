// ProjectFileFiltersTests — Open Project must offer each backend once, and
// the combined "Projects" entry must carry every backend's pattern.

#include "LightCpp/App/ProjectFileFilters.hpp"

#include <gtest/gtest.h>

namespace PF = LightCpp::App;

TEST(ProjectFileFiltersTest, NoBackendsLeavesOnlyAllFiles)
{
    EXPECT_EQ(PF::projectFileDialogFilter({}), QStringLiteral("All files (*)"));
}

TEST(ProjectFileFiltersTest, CombinedEntryCarriesEveryPattern)
{
    const QString filter = PF::projectFileDialogFilter(
        {QStringLiteral("CMake (CMakeLists.txt)"),
         QStringLiteral("Go module (go.mod)"),
         QStringLiteral("Dev-C++ (*.dev)")});

    EXPECT_TRUE(filter.startsWith(
        QStringLiteral("Projects (CMakeLists.txt go.mod *.dev);;")));
    EXPECT_EQ(filter.count(QStringLiteral("CMake (CMakeLists.txt)")), 1);
    EXPECT_EQ(filter.count(QStringLiteral("Go module (go.mod)")), 1);
    EXPECT_TRUE(filter.endsWith(QStringLiteral(";;All files (*)")));
}

// The regression this suite exists for: CMake used to be seeded into the
// pattern list by hand *and* contributed by its backend, so the dialog
// showed two identical CMake filters.
TEST(ProjectFileFiltersTest, CMakeIsListedOnce)
{
    const QString filter = PF::projectFileDialogFilter(
        {QStringLiteral("CMake (CMakeLists.txt)")});

    EXPECT_EQ(filter.count(QStringLiteral("CMake (CMakeLists.txt)")), 1);
    EXPECT_EQ(filter.count(QStringLiteral("CMakeLists.txt")), 2);
    EXPECT_EQ(filter,
              QStringLiteral(
                  "Projects (CMakeLists.txt);;CMake (CMakeLists.txt);;All files (*)"));
}

TEST(ProjectFileFiltersTest, DuplicateBackendFiltersAreCollapsed)
{
    const QString filter = PF::projectFileDialogFilter(
        {QStringLiteral("CMake (CMakeLists.txt)"),
         QStringLiteral("CMake (CMakeLists.txt)")});

    EXPECT_EQ(filter.count(QStringLiteral("CMake (CMakeLists.txt)")), 1);
}

TEST(ProjectFileFiltersTest, UnrecognisedMessageNamesTheFileAndFormats)
{
    const QString message = PF::unrecognisedProjectMessage(
        QStringLiteral("pom.xml"),
        {QStringLiteral("CMake (CMakeLists.txt)"),
         QStringLiteral("Go module (go.mod)")});

    EXPECT_TRUE(message.contains(QStringLiteral("pom.xml")));
    EXPECT_TRUE(message.contains(QStringLiteral("CMake (CMakeLists.txt)")));
    EXPECT_TRUE(message.contains(QStringLiteral("Go module (go.mod)")));
    EXPECT_TRUE(message.contains(QStringLiteral("Supported project files")));
}

TEST(ProjectFileFiltersTest, UnrecognisedMessageWithoutBackendsAsksForAPlugin)
{
    const QString message =
        PF::unrecognisedProjectMessage(QStringLiteral("pom.xml"), {});

    EXPECT_TRUE(message.contains(QStringLiteral("pom.xml")));
    EXPECT_TRUE(message.contains(QStringLiteral("Plugins panel")));
    EXPECT_FALSE(message.contains(QStringLiteral("Supported project files")));
}
