// BuildSystemsBackend — the declarative build systems that need no project
// model beyond a descriptor and a command line.
//
// The manifests under manifests/ declare Maven, Gradle, Ant, npm/pnpm/Yarn/
// Bun, Vite, Webpack, TypeScript, SWC, HTML, Make, Meson, Ninja, Bazel and
// Xcode.
// Each format that needs to parse its own project file keeps a dedicated
// backend (CMake, Go, Rust, Python, Zig, Qt, MSVC, Dev-C++). The rest share
// this table, which is what makes the manifest's buildSystems entry openable
// instead of a promise with no implementation behind it.
//
// The backend deliberately does not guess an output binary: these tools
// decide their own artifact layout, and Run Project staying disabled is more
// honest than starting the wrong file.

#include "LightCpp/Plugin/Plugin.hpp"
#include "LightCpp/Plugin/ProjectBackend.hpp"
#include "LightCpp/Plugin/ProjectTemplateProvider.hpp"
#include "BuildSystemTemplates.hpp"
#include "PluginSupport.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace LightCpp::Plugins::BuildSystems {

namespace {

enum class Kind {
    Maven,
    Gradle,
    Ant,
    Npm,
    Vite,
    Webpack,
    TypeScript,
    Swc,
    Html,
    Make,
    Meson,
    Ninja,
    Bazel,
    Xcode,
};

struct Format {
    const char* label;
    QStringList descriptors;
    Kind kind;
};

const QList<Format>& formats()
{
    static const QList<Format> table = {
        {"Maven", {QStringLiteral("pom.xml")}, Kind::Maven},
        {"Gradle",
         {QStringLiteral("build.gradle"), QStringLiteral("build.gradle.kts"),
          QStringLiteral("settings.gradle"),
          QStringLiteral("settings.gradle.kts")},
         Kind::Gradle},
        {"Ant", {QStringLiteral("build.xml")}, Kind::Ant},
        {"npm",
         {QStringLiteral("package.json"), QStringLiteral("package-lock.json"),
          QStringLiteral("pnpm-lock.yaml"),
          QStringLiteral("pnpm-workspace.yaml"), QStringLiteral("yarn.lock"),
          QStringLiteral("bun.lockb"), QStringLiteral("bun.lock")},
         Kind::Npm},
        {"Vite",
         {QStringLiteral("vite.config.js"), QStringLiteral("vite.config.ts"),
          QStringLiteral("vite.config.mjs")},
         Kind::Vite},
        {"Webpack",
         {QStringLiteral("webpack.config.js"),
          QStringLiteral("webpack.config.ts")},
         Kind::Webpack},
        {"TypeScript", {QStringLiteral("tsconfig.json")}, Kind::TypeScript},
        {"SWC", {QStringLiteral(".swcrc")}, Kind::Swc},
        {"HTML", {QStringLiteral("index.html")}, Kind::Html},
        {"Make",
         {QStringLiteral("Makefile"), QStringLiteral("makefile"),
          QStringLiteral("GNUmakefile")},
         Kind::Make},
        {"Meson", {QStringLiteral("meson.build")}, Kind::Meson},
        {"Ninja", {QStringLiteral("build.ninja")}, Kind::Ninja},
        {"Bazel",
         {QStringLiteral("BUILD"), QStringLiteral("BUILD.bazel"),
          QStringLiteral("WORKSPACE"), QStringLiteral("WORKSPACE.bazel"),
          QStringLiteral("MODULE.bazel")},
         Kind::Bazel},
        {"Xcode", {QStringLiteral("project.pbxproj")}, Kind::Xcode},
    };
    return table;
}

const Format* formatFor(const QString& fileName)
{
    for (const Format& format : formats()) {
        for (const QString& descriptor : format.descriptors) {
            if (fileName.compare(descriptor, Qt::CaseInsensitive) == 0) {
                return &format;
            }
        }
    }
    return nullptr;
}

/// Make and Ninja both take the job count as a leading switch. It goes first
/// so a kit's own `-j` in the extra arguments cannot silently win.
QStringList withJobCount(const LightCpp::Plugin::BuildRequest& request,
                         const QStringList& arguments)
{
    if (request.parallelJobs <= 0) {
        return arguments;
    }
    QStringList withJobs{QStringLiteral("-j%1").arg(request.parallelJobs)};
    withJobs += arguments;
    return withJobs;
}

QStringList sourceSuffixes(Kind kind)
{
    switch (kind) {
    case Kind::Maven:
    case Kind::Gradle:
    case Kind::Ant:
        return {QStringLiteral("java"), QStringLiteral("kt"),
                QStringLiteral("groovy")};
    case Kind::Npm:
    case Kind::Vite:
    case Kind::Webpack:
    case Kind::TypeScript:
    case Kind::Swc:
        return {QStringLiteral("js"),   QStringLiteral("jsx"),
                QStringLiteral("ts"),   QStringLiteral("tsx"),
                QStringLiteral("mjs"),  QStringLiteral("cjs"),
                QStringLiteral("vue"),  QStringLiteral("svelte")};
    case Kind::Html:
        return {QStringLiteral("html"), QStringLiteral("htm"),
                QStringLiteral("css"),  QStringLiteral("js"),
                QStringLiteral("ts"),   QStringLiteral("svg")};
    case Kind::Make:
    case Kind::Meson:
    case Kind::Ninja:
    case Kind::Bazel:
    case Kind::Xcode:
        return {QStringLiteral("c"),     QStringLiteral("cc"),
                QStringLiteral("cpp"),   QStringLiteral("cxx"),
                QStringLiteral("h"),     QStringLiteral("hpp"),
                QStringLiteral("m"),     QStringLiteral("mm"),
                QStringLiteral("swift"), QStringLiteral("java"),
                QStringLiteral("py"),    QStringLiteral("js"),
                QStringLiteral("ts"),    QStringLiteral("rs"),
                QStringLiteral("go")};
    }
    return {};
}

/// npm, pnpm, Yarn and Bun share package.json; the lockfile is the only
/// reliable statement of which one the project actually uses.
QString packageManagerFor(const QString& directory)
{
    const QDir dir(directory);
    if (QFileInfo::exists(dir.filePath(QStringLiteral("pnpm-lock.yaml")))) {
        return QStringLiteral("pnpm");
    }
    if (QFileInfo::exists(dir.filePath(QStringLiteral("yarn.lock")))) {
        return QStringLiteral("yarn");
    }
    if (QFileInfo::exists(dir.filePath(QStringLiteral("bun.lockb")))
        || QFileInfo::exists(dir.filePath(QStringLiteral("bun.lock")))) {
        return QStringLiteral("bun");
    }
    return QStringLiteral("npm");
}

bool hasPackageBuildScript(const QString& descriptor)
{
    QFile file(descriptor);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        return false;
    }
    const QJsonObject scripts =
        document.object().value(QStringLiteral("scripts")).toObject();
    return scripts.contains(QStringLiteral("build"));
}

/// A local wrapper (mvnw/gradlew) is the project's own pinned tool and wins
/// over whatever happens to be on PATH.
QString localWrapper(const QString& directory, const QString& base)
{
#ifdef Q_OS_WIN
    const QString bat = QDir(directory).filePath(base + QStringLiteral(".bat"));
    if (QFileInfo::exists(bat)) {
        return bat;
    }
#endif
    const QString script = QDir(directory).filePath(base);
    return QFileInfo(script).isExecutable() ? script : QString();
}

QString findTool(const QStringList& names)
{
    QStringList candidates;
    for (const QString& name : names) {
        candidates.append(name);
#ifdef Q_OS_WIN
        if (!name.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive)) {
            candidates.append(name + QStringLiteral(".exe"));
            candidates.append(name + QStringLiteral(".cmd"));
            candidates.append(name + QStringLiteral(".bat"));
        }
#endif
    }
    return Support::findTool(candidates);
}

LightCpp::Plugin::BuildStep makeStep(const QString& program,
                                     const QStringList& arguments,
                                     const QString& workingDirectory,
                                     const QString& label)
{
    LightCpp::Plugin::BuildStep step;
    step.program = program;
    step.arguments = arguments;
    step.workingDirectory = workingDirectory;
    step.label = label;
    return step;
}

/// Windows cannot CreateProcess a .cmd/.bat file directly; QProcess needs the
/// command processor. Every other tool is started as-is.
LightCpp::Plugin::BuildStep makeShellStep(const QString& program,
                                          const QStringList& arguments,
                                          const QString& workingDirectory,
                                          const QString& label)
{
#ifdef Q_OS_WIN
    if (program.endsWith(QLatin1String(".cmd"), Qt::CaseInsensitive)
        || program.endsWith(QLatin1String(".bat"), Qt::CaseInsensitive)) {
        QStringList wrapped{QStringLiteral("/c"), program};
        wrapped.append(arguments);
        return makeStep(QStringLiteral("cmd.exe"), wrapped, workingDirectory,
                        label);
    }
#endif
    return makeStep(program, arguments, workingDirectory, label);
}

}  // namespace

class BuildSystemsBackend final
    : public QObject,
      public LightCpp::Plugin::Plugin,
      public LightCpp::Plugin::ProjectBackend,
      public LightCpp::Plugin::ProjectTemplateProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin
                     LightCpp::Plugin::ProjectBackend
                     LightCpp::Plugin::ProjectTemplateProvider)

public:
    QString name() const override { return QStringLiteral("BuildSystems"); }
    QString version() const override { return QStringLiteral("0.2.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        if (services_ != nullptr) {
            services_->log(
                tr("Build-system project support ready (Maven, Gradle, Ant, "
                   "npm/pnpm/Yarn/Bun, Vite, Webpack, TypeScript, SWC, HTML, "
                   "Make, Meson, Ninja, Bazel, Xcode)."));
        }
        return true;
    }

    void shutdown() override { services_ = nullptr; }

    bool canOpenProject(const QString& filePath) const override
    {
        return formatFor(QFileInfo(filePath).fileName()) != nullptr;
    }

    QString projectFilter() const override
    {
        QStringList descriptors;
        for (const Format& format : formats()) {
            descriptors.append(format.descriptors);
        }
        return tr("Build systems (%1)")
            .arg(descriptors.join(QLatin1Char(' ')));
    }

    // --- ProjectTemplateProvider ------------------------------------------
    QStringList languages() const override
    {
        return {QStringLiteral("lang-java"), QStringLiteral("lang-javascript"),
                QStringLiteral("lang-typescript"), QStringLiteral("lang-html"),
                QStringLiteral("lang-c")};
    }

    QVector<LightCpp::Plugin::ProjectTemplateDefinition> templates()
        const override
    {
        return buildSystemTemplates();
    }

    bool openProject(const QString& filePath,
                     LightCpp::Plugin::ProjectSummary* summary,
                     QString* error) override
    {
        reset();

        const QFileInfo info(filePath);
        if (!info.isFile()) {
            if (error != nullptr) {
                *error = tr("Project descriptor not found: %1").arg(filePath);
            }
            return false;
        }

        const Format* format = formatFor(info.fileName());
        if (format == nullptr) {
            if (error != nullptr) {
                *error = tr("No build-system backend claims %1.")
                             .arg(info.fileName());
            }
            return false;
        }

        const QString directory = info.absolutePath();
        kind_ = format->kind;
        formatName_ = QString::fromLatin1(format->label);
        projectDir_ = directory;
        projectFile_ = info.absoluteFilePath();
        packageManager_ = kind_ == Kind::Npm ? packageManagerFor(directory)
                                            : QString();
        if (kind_ == Kind::Npm) {
            // The lockfile itself can be the descriptor the user picked, so
            // trust its name before falling back to the directory scan.
            const QString descriptor = info.fileName();
            if (descriptor.compare(QLatin1String("pnpm-lock.yaml"),
                                   Qt::CaseInsensitive)
                    == 0
                || descriptor.compare(QLatin1String("pnpm-workspace.yaml"),
                                      Qt::CaseInsensitive)
                       == 0) {
                packageManager_ = QStringLiteral("pnpm");
            } else if (descriptor.compare(QLatin1String("yarn.lock"),
                                          Qt::CaseInsensitive)
                       == 0) {
                packageManager_ = QStringLiteral("yarn");
            } else if (descriptor.compare(QLatin1String("bun.lockb"),
                                          Qt::CaseInsensitive)
                           == 0
                       || descriptor.compare(QLatin1String("bun.lock"),
                                             Qt::CaseInsensitive)
                              == 0) {
                packageManager_ = QStringLiteral("bun");
            } else if (descriptor.compare(QLatin1String("package-lock.json"),
                                          Qt::CaseInsensitive)
                       == 0) {
                packageManager_ = QStringLiteral("npm");
            }
            formatName_ = packageManager_;
        }

        const QString dirName = QFileInfo(directory).fileName();
        const int units =
            Support::countFilesWithSuffix(directory, sourceSuffixes(kind_));
        open_ = true;

        if (summary != nullptr) {
            *summary = {};
            summary->filePath = projectFile_;
            summary->projectDir = directory;
            summary->name = dirName.isEmpty() ? formatName_ : dirName;
            summary->formatName = formatName_;
            summary->targetLabel = tr("%1 project").arg(formatName_);
            summary->unitCount = units;
            summary->buildUnitCount = units;
            summary->producesExecutable = false;
        }

        log(tr("Opened %1 project \"%2\" (%3).")
                .arg(formatName_,
                     dirName.isEmpty() ? formatName_ : dirName,
                     info.fileName()));
        return true;
    }

    QList<LightCpp::Plugin::BuildStep>
    configureSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        Q_UNUSED(request);
        if (!open_ || kind_ != Kind::Meson) {
            return {};
        }
        const QString meson = findTool({QStringLiteral("meson")});
        if (meson.isEmpty()) {
            log(tr("Cannot configure: Meson (meson) was not found on PATH."));
            return {};
        }
        return {makeStep(meson,
                         {QStringLiteral("setup"), QStringLiteral("build")},
                         projectDir_, tr("meson setup build"))};
    }

    QList<LightCpp::Plugin::BuildStep>
    buildSteps(const LightCpp::Plugin::BuildRequest& request) override
    {
        if (!open_) {
            return {};
        }

        switch (kind_) {
        case Kind::Maven:
            return mavenSteps(request);
        case Kind::Gradle:
            return gradleSteps(request);
        case Kind::Ant:
            return singleStep({QStringLiteral("ant")}, {}, request,
                              tr("ant"));
        case Kind::Npm:
            return npmSteps(request);
        case Kind::Vite:
            return singleStep(
                {QStringLiteral("npx")},
                {QStringLiteral("vite"), QStringLiteral("build")}, request,
                tr("vite build"));
        case Kind::Webpack:
            return singleStep({QStringLiteral("npx")},
                              {QStringLiteral("webpack")}, request,
                              tr("webpack"));
        case Kind::TypeScript:
            // npx runs the project's pinned TypeScript from node_modules,
            // which the template installs; a global tsc may be absent.
            return singleStep({QStringLiteral("npx")},
                              {QStringLiteral("tsc"), QStringLiteral("-p"),
                               QStringLiteral(".")},
                              request, tr("npx tsc -p ."));
        case Kind::Swc:
            return singleStep(
                {QStringLiteral("npx")},
                {QStringLiteral("swc"), QStringLiteral("."),
                 QStringLiteral("-d"), QStringLiteral("dist")},
                request, tr("swc . -d dist"));
        case Kind::Html:
            return singleStep({QStringLiteral("html-validate")},
                              {QStringLiteral("index.html")}, request,
                              tr("html-validate index.html"));
        case Kind::Make: {
            const QString make = request.make.isEmpty()
                                     ? findTool({QStringLiteral("make")})
                                     : request.make;
            if (make.isEmpty()) {
                log(tr("Cannot build: make was not found on PATH."));
                return {};
            }
            return {makeStep(make, withJobCount(request, request.extraMakeArgs),
                             projectDir_, tr("make"))};
        }
        case Kind::Meson:
            return mesonSteps(request);
        case Kind::Ninja: {
            const QString ninja = request.ninja.isEmpty()
                                      ? findTool({QStringLiteral("ninja")})
                                      : request.ninja;
            if (ninja.isEmpty()) {
                log(tr("Cannot build: Ninja (ninja) was not found on PATH."));
                return {};
            }
            return {makeStep(ninja,
                             withJobCount(request, request.extraNinjaArgs),
                             projectDir_, tr("ninja"))};
        }
        case Kind::Bazel:
            return singleStep(
                {QStringLiteral("bazel")},
                {QStringLiteral("build"), QStringLiteral("//...")}, request,
                tr("bazel build //..."));
        case Kind::Xcode: {
            const bool release =
                request.configuration.contains(QLatin1String("release"),
                                               Qt::CaseInsensitive);
            return singleStep(
                {QStringLiteral("xcodebuild")},
                {QStringLiteral("-configuration"),
                 release ? QStringLiteral("Release") : QStringLiteral("Debug")},
                request, tr("xcodebuild"));
        }
        }
        return {};
    }

private:
    void reset()
    {
        open_ = false;
        projectDir_.clear();
        projectFile_.clear();
        formatName_.clear();
        packageManager_.clear();
    }

    void log(const QString& message) const
    {
        if (services_ != nullptr) {
            services_->log(message);
        }
    }

    QList<LightCpp::Plugin::BuildStep>
    singleStep(const QStringList& toolNames, const QStringList& arguments,
               const LightCpp::Plugin::BuildRequest& request,
               const QString& label) const
    {
        Q_UNUSED(request);
        const QString tool = findTool(toolNames);
        if (tool.isEmpty()) {
            log(tr("Cannot build: %1 was not found on PATH.")
                    .arg(toolNames.first()));
            return {};
        }
        return {makeShellStep(tool, arguments, projectDir_, label)};
    }

    QList<LightCpp::Plugin::BuildStep>
    mavenSteps(const LightCpp::Plugin::BuildRequest& request) const
    {
        const QString wrapper =
            localWrapper(projectDir_, QStringLiteral("mvnw"));
        const QString mvn =
            wrapper.isEmpty() ? findTool({QStringLiteral("mvn")}) : wrapper;
        if (mvn.isEmpty()) {
            log(tr("Cannot build: Maven (mvn) was not found on PATH."));
            return {};
        }
        return {makeShellStep(
            mvn, {QStringLiteral("-B"), QStringLiteral("package")},
            projectDir_,
            tr("mvn package (%1)").arg(request.configuration))};
    }

    QList<LightCpp::Plugin::BuildStep>
    gradleSteps(const LightCpp::Plugin::BuildRequest& request) const
    {
        const QString wrapper =
            localWrapper(projectDir_, QStringLiteral("gradlew"));
        const QString gradle =
            wrapper.isEmpty() ? findTool({QStringLiteral("gradle")}) : wrapper;
        if (gradle.isEmpty()) {
            log(tr("Cannot build: Gradle (gradle) was not found on PATH."));
            return {};
        }
        return {makeShellStep(
            gradle, {QStringLiteral("build")}, projectDir_,
            tr("gradle build (%1)").arg(request.configuration))};
    }

    QList<LightCpp::Plugin::BuildStep>
    npmSteps(const LightCpp::Plugin::BuildRequest& request) const
    {
        // A lockfile can be the descriptor; the scripts still live in the
        // package.json next to it.
        QString packageJson = projectFile_;
        if (QFileInfo(packageJson).fileName().compare(
                QLatin1String("package.json"), Qt::CaseInsensitive)
            != 0) {
            packageJson = QDir(projectDir_).filePath(
                QStringLiteral("package.json"));
        }
        if (!hasPackageBuildScript(packageJson)) {
            log(tr("package.json has no \"build\" script; nothing to build."));
            return {};
        }
        return singleStep({packageManager_},
                          {QStringLiteral("run"), QStringLiteral("build")},
                          request, tr("%1 run build").arg(packageManager_));
    }

    QList<LightCpp::Plugin::BuildStep>
    mesonSteps(const LightCpp::Plugin::BuildRequest& request) const
    {
        Q_UNUSED(request);
        const QString meson = findTool({QStringLiteral("meson")});
        if (meson.isEmpty()) {
            log(tr("Cannot build: Meson (meson) was not found on PATH."));
            return {};
        }
        // Configure is its own action, matching CMake: buildSteps() assumes
        // the build directory exists, otherwise Configure + Build would run
        // meson setup twice and the second call fails on the existing dir.
        return {makeStep(meson,
                         {QStringLiteral("compile"), QStringLiteral("-C"),
                          QStringLiteral("build")},
                         projectDir_, tr("meson compile -C build"))};
    }

    LightCpp::Plugin::IdeServices* services_ = nullptr;
    bool open_ = false;
    Kind kind_ = Kind::Make;
    QString projectDir_;
    QString projectFile_;
    QString formatName_;
    QString packageManager_;
};

}  // namespace LightCpp::Plugins::BuildSystems

#include "BuildSystemsBackend.moc"
