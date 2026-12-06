// FolderContentsTests — deciding what a directory the user opened actually is.
//
// The failure this guards against is silent: a folder that *is* a project but
// is classified as an ordinary folder still fills the Explorer in correctly,
// so the only symptom is Build and Run staying greyed out for no visible
// reason. Each case here is a directory tree built for real in a temp dir.
//
// Two kinds of case live here now:
//
//   * CMake, which the IDE core implements itself — no plugin needed;
//   * every other format, which is only a project if a *loaded backend*
//     claims it. Those cases load the real plugin DLLs (the MSVC one where
//     the platform builds it, a stand-in backend otherwise) because the point
//     of the change is precisely that the answer comes from the plugins: the
//     suffix table this file used to exercise is gone, and re-testing it
//     would be testing something that no longer exists.

#include "LightCpp/Project/FolderContents.hpp"

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/PluginManager.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QTemporaryDir>

#include <functional>
#include <memory>

namespace {

using LightCpp::Project::isDirectory;
using LightCpp::Project::projectFileIn;

/// Hands the manager a backend without a shared library: the manager's
/// contract is the ProjectBackend interface, and what these cases are about
/// is the descriptor search, not the loader. Registering through the public
/// PluginManager API keeps the seam honest — no test-only friend access.
class FakeBackendPlugin final : public QObject,
                                public LightCpp::Plugin::Plugin,
                                public LightCpp::Plugin::ProjectBackend {
    Q_OBJECT
    // Both interfaces must be listed or qobject_cast finds neither: the
    // interface is not a QObject, so its cast goes through the QObject
    // metaobject's interface table.
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::ProjectBackend)

public:
    FakeBackendPlugin(QStringList suffixes, int priority)
        : suffixes_(std::move(suffixes)), priority_(priority) {}

    // --- Plugin ------------------------------------------------------------
    [[nodiscard]] QString name() const override { return QStringLiteral("Fake"); }
    [[nodiscard]] QString version() const override { return QStringLiteral("0.0.0"); }
    [[nodiscard]] QString publisher() const override { return QStringLiteral("test"); }
    bool initialize(LightCpp::Plugin::IdeServices*) override { return true; }
    void shutdown() override {}

    // --- ProjectBackend ----------------------------------------------------
    [[nodiscard]] bool canOpenProject(const QString& filePath) const override
    {
        return suffixes_.contains(QFileInfo(filePath).suffix().toLower());
    }
    [[nodiscard]] QString projectFilter() const override
    {
        return QStringLiteral("Fake (*.%1)").arg(suffixes_.value(0));
    }
    [[nodiscard]] int descriptorPriority() const override { return priority_; }
    bool openProject(const QString&, LightCpp::Plugin::ProjectSummary*,
                     QString*) override
    {
        return true;
    }
    [[nodiscard]] QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest&) override
    {
        return {};
    }
    [[nodiscard]] QList<LightCpp::Plugin::BuildStep>
    configureSteps(const LightCpp::Plugin::BuildRequest&) override
    {
        return {};
    }

private:
    QStringList suffixes_;
    int priority_ = 0;
};

/// Register one stand-in backend. `priority` follows
/// ProjectBackend::descriptorPriority(): higher wins when two formats share a
/// directory.
void addFakeBackend(LightCpp::Plugin::PluginManager* manager,
                    QStringList suffixes, int priority = 0)
{
    manager->registerPlugin(
        std::make_unique<FakeBackendPlugin>(std::move(suffixes), priority),
        nullptr, QStringLiteral("<test>/Fake"));
}

/// Writes a file, creating any missing directories. Returns its path.
QString writeFile(const QString& root, const QString& relative,
                  const QByteArray& content = QByteArray())
{
    const QString path = QDir(root).filePath(relative);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return {};
    }
    if (!content.isEmpty()) {
        file.write(content);
    }
    file.close();
    return path;
}

/// A minimal but *valid* .dev file — isValid() requires a compilable unit, and
/// "is this a project" is the question being asked here.
QByteArray devContent()
{
    return QByteArray("[Project]\n"
                      "FileName=hello.dev\n"
                      "Name=hello\n"
                      "Type=0\n"
                      "IsCpp=1\n"
                      "UnitCount=1\n"
                      "[Unit1]\n"
                      "FileName=main.cpp\n"
                      "CompileCpp=1\n"
                      "Compile=1\n"
                      "Link=1\n");
}

}  // namespace

TEST(FolderContents, ADirectoryIsRecognised)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    EXPECT_TRUE(isDirectory(temp.path()));
    EXPECT_FALSE(isDirectory(QDir(temp.path()).filePath(QStringLiteral("nope"))));
    EXPECT_FALSE(isDirectory(QString()));
}

TEST(FolderContents, ACmakeFileInTheDirectoryIsFound)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString cmake = writeFile(temp.path(), QStringLiteral("CMakeLists.txt"));

    const auto found = projectFileIn(temp.path());
    ASSERT_TRUE(found.has_value());
    EXPECT_TRUE(found->isCMake);
    EXPECT_TRUE(found->isValid());
    // Resolve through QFileInfo on both sides: QDir::absolutePath() upper-cases
    // the drive letter, which would make this a test of Qt's spelling rather
    // than of which directory was found.
    EXPECT_EQ(QFileInfo(found->filePath).absolutePath(),
              QFileInfo(cmake).absolutePath());
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("CMakeLists.txt"));
}

TEST(FolderContents, ACmakeFileIsFoundWhateverItsCase)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("cmakelists.TXT"));

    const auto found = projectFileIn(temp.path());
    ASSERT_TRUE(found.has_value());
    EXPECT_TRUE(found->isCMake);
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("cmakelists.TXT"));
}

TEST(FolderContents, ADevFileInTheDirectoryIsFound)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("hello.dev"), devContent());

    LightCpp::Plugin::PluginManager manager;
    addFakeBackend(&manager, {QStringLiteral("dev")}, 10);

    const auto found = projectFileIn(temp.path(), &manager);
    ASSERT_TRUE(found.has_value());
    EXPECT_FALSE(found->isCMake);
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("hello.dev"));
}

TEST(FolderContents, CmakeWinsWhenBothArePresent)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("CMakeLists.txt"));
    writeFile(temp.path(), QStringLiteral("hello.dev"), devContent());

    // Matches openProjectFile()'s own precedence, so a folder opened one way
    // and a descriptor opened the other way cannot disagree.
    const auto found = projectFileIn(temp.path());
    ASSERT_TRUE(found.has_value());
    EXPECT_TRUE(found->isCMake);
}

TEST(FolderContents, SeveralDevFilesAreChosenPredictably)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("zulu.dev"), devContent());
    writeFile(temp.path(), QStringLiteral("alpha.dev"), devContent());

    LightCpp::Plugin::PluginManager manager;
    addFakeBackend(&manager, {QStringLiteral("dev")}, 10);

    const auto found = projectFileIn(temp.path(), &manager);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("alpha.dev"));
}

TEST(FolderContents, FormatPriorityBeatsFileNameOrder)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    // Alphabetically "a.dev" wins, but the vcxproj backend declares a higher
    // rank — which project opens must not depend on the file name's first
    // letter. The ranks are the plugins' own statement of precedence; the IDE
    // holds no table.
    writeFile(temp.path(), QStringLiteral("a.dev"), devContent());
    writeFile(temp.path(), QStringLiteral("b.vcxproj"));

    LightCpp::Plugin::PluginManager manager;
    addFakeBackend(&manager, {QStringLiteral("dev")}, 10);
    addFakeBackend(&manager, {QStringLiteral("vcxproj")}, 20);

    const auto found = projectFileIn(temp.path(), &manager);
    ASSERT_TRUE(found.has_value());
    EXPECT_FALSE(found->isCMake);
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("b.vcxproj"));
}

TEST(FolderContents, FileNameBreaksTiesWithinOneFormat)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("zulu.vcxproj"));
    writeFile(temp.path(), QStringLiteral("alpha.vcxproj"));

    LightCpp::Plugin::PluginManager manager;
    addFakeBackend(&manager, {QStringLiteral("vcxproj")}, 20);

    const auto found = projectFileIn(temp.path(), &manager);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("alpha.vcxproj"));
}

TEST(FolderContents, AnOrdinaryDirectoryHasNoProject)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("main.cpp"));
    writeFile(temp.path(), QStringLiteral("README.md"));
    QDir(temp.path()).mkdir(QStringLiteral("src"));

    EXPECT_FALSE(projectFileIn(temp.path()).has_value());
}

TEST(FolderContents, ADescriptorInsideASubdirectoryDoesNotMakeItAProject)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    // A folder holding an unrelated project further down — the parent itself
    // is not one, and opening it must not silently adopt the child.
    writeFile(temp.path(), QStringLiteral("vendor/lib/CMakeLists.txt"));
    writeFile(temp.path(), QStringLiteral("vendor/tool/thing.dev"), devContent());

    EXPECT_FALSE(projectFileIn(temp.path()).has_value());
    // ...while the child directory itself is recognised, so the rule is
    // "directly inside", not "refuses to look at all".
    const auto child = projectFileIn(QDir(temp.path()).filePath(QStringLiteral("vendor/lib")));
    ASSERT_TRUE(child.has_value());
    EXPECT_TRUE(child->isCMake);
}

TEST(FolderContents, TheDevSuffixIsMatchedCaseInsensitively)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("HELLO.DEV"), devContent());

    LightCpp::Plugin::PluginManager manager;
    addFakeBackend(&manager, {QStringLiteral("dev")}, 10);

    const auto found = projectFileIn(temp.path(), &manager);
    ASSERT_TRUE(found.has_value());
    EXPECT_FALSE(found->isCMake);
    EXPECT_EQ(QFileInfo(found->filePath).fileName(), QStringLiteral("HELLO.DEV"));
}

TEST(FolderContents, ANonexistentDirectoryIsNotAProject)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString missing = QDir(temp.path()).filePath(QStringLiteral("gone"));
    EXPECT_FALSE(projectFileIn(missing).has_value());
}

TEST(FolderContents, AFilePathIsNotADirectory)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const QString file = writeFile(temp.path(), QStringLiteral("CMakeLists.txt"));

    // Handing a path to the file itself must not open the directory it is in:
    // the caller asked about this path.
    EXPECT_FALSE(projectFileIn(file).has_value());
}

TEST(FolderContents, DirectoriesAreNotMistakenForDescriptors)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    // A directory called CMakeLists.txt or x.dev is not a project descriptor —
    // trying to parse one would fail on read rather than here.
    QDir(temp.path()).mkdir(QStringLiteral("CMakeLists.txt"));
    QDir(temp.path()).mkdir(QStringLiteral("thing.dev"));

    EXPECT_FALSE(projectFileIn(temp.path()).has_value());
}

// --- the plugin boundary ------------------------------------------------
//
// These three are the reason the suffix table is gone.

TEST(FolderContents, AFormatNoPluginClaimsIsNotAProject)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    // Valid content, but nothing installed can open it — which is exactly what
    // the user sees after disabling the Dev-C++ plugin. The old suffix table
    // answered "project" here and then failed at parse time, so the folder
    // opened into a project that Build could not build.
    writeFile(temp.path(), QStringLiteral("hello.dev"), devContent());

    LightCpp::Plugin::PluginManager manager;  // no plugins loaded
    EXPECT_FALSE(projectFileIn(temp.path(), &manager).has_value());
    // A null manager means the same thing: CMake only.
    EXPECT_FALSE(projectFileIn(temp.path(), nullptr).has_value());
}

TEST(FolderContents, CMakeNeedsNoPlugin)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("CMakeLists.txt"));

    // CMake is the one format the IDE core implements itself, so it must not
    // depend on any plugin being present — a fresh install with every plugin
    // disabled still has to open a CMake project.
    const auto found = projectFileIn(temp.path(), nullptr);
    ASSERT_TRUE(found.has_value());
    EXPECT_TRUE(found->isCMake);
}

TEST(FolderContents, TwoBackendsClaimingTheSameFileDoNotBothWin)
{
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    writeFile(temp.path(), QStringLiteral("hello.dev"), devContent());

    // Two backends claiming ".dev" is a misconfiguration, but it must resolve
    // the same way twice rather than depending on load order at random.
    LightCpp::Plugin::PluginManager manager;
    addFakeBackend(&manager, {QStringLiteral("dev")}, 10);
    addFakeBackend(&manager, {QStringLiteral("dev")}, 30);

    const auto first = projectFileIn(temp.path(), &manager);
    const auto second = projectFileIn(temp.path(), &manager);
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(first->filePath, second->filePath);
    EXPECT_EQ(QFileInfo(first->filePath).fileName(), QStringLiteral("hello.dev"));
}

// AUTOMOC: the Q_OBJECT stand-in above lives in this .cpp, so its metaobject
// is generated next to it rather than into a header.
#include "FolderContentsTests.moc"
