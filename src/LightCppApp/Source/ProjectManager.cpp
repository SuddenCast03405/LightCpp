#include "LightCpp/App/ProjectManager.hpp"

#include "LightCpp/App/CompileDatabase.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <algorithm>

namespace {

/// Directories that hold build output or vendored dependencies rather than
/// the project's own sources. `build`/`out`/`dist` and anything with a
/// CMakeCache.txt are build trees; `third_party` is where this repository
/// vendors GoogleTest and Lua, which are not the project being edited.
bool isSkippedDirectoryName(const QString& name)
{
    if (name.isEmpty() || name.startsWith(QLatin1Char('.'))) {
        return true;
    }
    return name == QStringLiteral("build") || name == QStringLiteral("out")
           || name == QStringLiteral("dist")
           || name == QStringLiteral("node_modules")
           || name == QStringLiteral("third_party")
           || name == QStringLiteral("CMakeFiles")
           || name.startsWith(QStringLiteral("cmake-build-"));
}

bool isBuildTree(const QString& directory)
{
    return QFileInfo(QDir(directory).filePath(QStringLiteral("CMakeCache.txt")))
        .exists();
}

/// Files worth listing for a project: C/C++ translation units and headers,
/// CMake sources, and the descriptor itself.
bool isProjectFile(const QString& fileName)
{
    if (fileName == QStringLiteral("CMakeLists.txt")) {
        return true;
    }
    static const QSet<QString> suffixes = {
        QStringLiteral("c"),    QStringLiteral("cc"),   QStringLiteral("cpp"),
        QStringLiteral("cxx"),  QStringLiteral("c++"),  QStringLiteral("h"),
        QStringLiteral("hh"),   QStringLiteral("hpp"),  QStringLiteral("hxx"),
        QStringLiteral("h++"),  QStringLiteral("inl"),  QStringLiteral("ipp"),
        QStringLiteral("tpp"),  QStringLiteral("cmake"),
    };
    return suffixes.contains(QFileInfo(fileName).suffix().toLower());
}

void addFile(const QString& path, QSet<QString>* seen, QStringList* files)
{
    if (path.isEmpty()) {
        return;
    }
    const QString clean = QDir::cleanPath(path);
    if (!seen->contains(clean)) {
        seen->insert(clean);
        files->append(clean);
    }
}

/// Walk `directory`, adding the project files it holds. Recursion stops at
/// build trees (a CMakeCache.txt marks one, whatever it is called), hidden
/// directories and vendored third-party trees.
void collectFromDirectory(const QString& directory, int depth,
                          QSet<QString>* seen, QStringList* files)
{
    constexpr int kMaxDepth = 16;
    constexpr int kMaxFiles = 5000;
    if (depth > kMaxDepth || files->size() >= kMaxFiles) {
        return;
    }
    const QFileInfoList entries =
        QDir(directory).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot
                                          | QDir::NoSymLinks,
                                      QDir::Name);
    for (const QFileInfo& entry : entries) {
        if (files->size() >= kMaxFiles) {
            return;
        }
        if (entry.isDir()) {
            if (isSkippedDirectoryName(entry.fileName())
                || isBuildTree(entry.absoluteFilePath())) {
                continue;
            }
            collectFromDirectory(entry.absoluteFilePath(), depth + 1, seen, files);
        } else if (entry.isFile() && isProjectFile(entry.fileName())) {
            addFile(entry.absoluteFilePath(), seen, files);
        }
    }
}

/// The translation units CMake itself listed in compile_commands.json. The
/// file lives in the build tree; its paths may be relative to each entry's
/// `directory` and may point outside the source tree, which is why entries
/// outside `root` are dropped.
void collectFromCompileDatabase(const QString& root, QSet<QString>* seen,
                                QStringList* files)
{
    const QString databaseDir =
        LightCpp::App::CompileDatabase::findProjectDirectory(root);
    if (databaseDir.isEmpty()) {
        return;
    }
    QFile file(QDir(databaseDir).filePath(QStringLiteral("compile_commands.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isArray()) {
        return;
    }
    const QString rootClean = QDir(root).absolutePath();
    for (const QJsonValue& value : document.array()) {
        const QJsonObject entry = value.toObject();
        QString path = entry.value(QStringLiteral("file")).toString();
        if (path.isEmpty()) {
            continue;
        }
        if (QFileInfo(path).isRelative()) {
            const QString directory = entry.value(QStringLiteral("directory")).toString();
            if (directory.isEmpty()) {
                continue;
            }
            path = QDir(directory).absoluteFilePath(path);
        }
        path = QDir::cleanPath(path);
        const QString relative = QDir(rootClean).relativeFilePath(path);
        if (relative.startsWith(QStringLiteral(".."))) {
            continue;  // generated outside the project
        }
        const QStringList parts = relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        bool skipped = false;
        for (int i = 0; i + 1 < parts.size(); ++i) {
            if (isSkippedDirectoryName(parts.at(i))) {
                skipped = true;
                break;
            }
        }
        if (!skipped && QFileInfo::exists(path)) {
            addFile(path, seen, files);
        }
    }
}

QIcon iconForFile(const QString& path)
{
    static const QIcon generic = QIcon::fromTheme(QStringLiteral("text-x-generic"));
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QStringLiteral("h") || suffix == QStringLiteral("hh")
        || suffix == QStringLiteral("hpp") || suffix == QStringLiteral("hxx")
        || suffix == QStringLiteral("h++")) {
        return QIcon::fromTheme(QStringLiteral("text-x-chdr"), generic);
    }
    if (suffix == QStringLiteral("c") || suffix == QStringLiteral("cc")
        || suffix == QStringLiteral("cpp") || suffix == QStringLiteral("cxx")
        || suffix == QStringLiteral("c++")) {
        return QIcon::fromTheme(QStringLiteral("text-x-c++src"), generic);
    }
    return generic;
}

}  // namespace

ProjectManager::ProjectManager(QWidget* parent)
    : QWidget(parent)
    , stack_(new QStackedWidget(this))
{
    setObjectName(QStringLiteral("ProjectManager"));

    auto* header = new QLabel(tr("PROJECT"), this);
    QFont headerFont = header->font();
    headerFont.setBold(true);
    headerFont.setPointSizeF(headerFont.pointSizeF() * 0.9);
    header->setFont(headerFont);
    header->setContentsMargins(6, 4, 6, 4);

    // --- page 0: no project open -------------------------------------------
    auto* emptyPage = new QWidget(this);
    auto* emptyLayout = new QVBoxLayout(emptyPage);
    emptyLayout->setContentsMargins(12, 12, 12, 12);
    emptyLayout->setSpacing(10);
    auto* emptyLabel = new QLabel(tr("No project is open."), emptyPage);
    emptyLabel->setWordWrap(true);
    emptyLabel->setAlignment(Qt::AlignCenter);
    openButton_ = new QPushButton(tr("Open Project..."), emptyPage);
    openButton_->setObjectName(QStringLiteral("projectManagerOpenButton"));
    connect(openButton_, &QPushButton::clicked,
            this, &ProjectManager::openProjectRequested);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyLabel);
    emptyLayout->addWidget(openButton_, 0, Qt::AlignHCenter);
    emptyLayout->addStretch(1);

    // --- page 1: the open project's files ----------------------------------
    auto* projectPage = new QWidget(this);
    auto* projectLayout = new QVBoxLayout(projectPage);
    projectLayout->setContentsMargins(0, 0, 0, 0);
    projectLayout->setSpacing(0);
    titleLabel_ = new QLabel(projectPage);
    titleLabel_->setObjectName(QStringLiteral("projectManagerTitle"));
    QFont titleFont = titleLabel_->font();
    titleFont.setBold(true);
    titleLabel_->setFont(titleFont);
    titleLabel_->setContentsMargins(6, 4, 6, 4);
    tree_ = new QTreeWidget(projectPage);
    tree_->setObjectName(QStringLiteral("projectManagerTree"));
    tree_->setHeaderHidden(true);
    tree_->setUniformRowHeights(true);
    tree_->setAnimated(false);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setRootIsDecorated(true);
    connect(tree_, &QTreeWidget::itemActivated, this,
            [this](QTreeWidgetItem* item, int) {
                const QString path = item->data(0, Qt::UserRole).toString();
                if (!path.isEmpty()) {
                    emit fileActivated(path);
                }
            });
    projectLayout->addWidget(titleLabel_);
    projectLayout->addWidget(tree_, 1);

    stack_->addWidget(emptyPage);
    stack_->addWidget(projectPage);
    stack_->setCurrentIndex(0);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(header);
    layout->addWidget(stack_, 1);
}

void ProjectManager::setProject(const QString& name, const QString& rootDir,
                                const QStringList& files)
{
    rootDirectory_ = QDir::cleanPath(rootDir);
    projectName_ = name.trimmed();
    if (projectName_.isEmpty()) {
        projectName_ = QFileInfo(rootDirectory_).fileName();
    }
    files_ = files;
    std::sort(files_.begin(), files_.end(), [](const QString& a, const QString& b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    hasProject_ = !rootDirectory_.isEmpty();
    titleLabel_->setText(projectName_);
    titleLabel_->setToolTip(QDir::toNativeSeparators(rootDirectory_));
    rebuildTree();
    stack_->setCurrentIndex(hasProject_ ? 1 : 0);
}

void ProjectManager::clearProject()
{
    hasProject_ = false;
    projectName_.clear();
    rootDirectory_.clear();
    files_.clear();
    tree_->clear();
    titleLabel_->clear();
    stack_->setCurrentIndex(0);
}

QStringList ProjectManager::collectProjectFiles(const QString& rootDir)
{
    if (rootDir.isEmpty() || !QDir(rootDir).exists()) {
        return {};
    }
    QSet<QString> seen;
    QStringList files;
    collectFromCompileDatabase(rootDir, &seen, &files);
    collectFromDirectory(rootDir, 0, &seen, &files);
    std::sort(files.begin(), files.end(), [](const QString& a, const QString& b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    return files;
}

void ProjectManager::rebuildTree()
{
    tree_->clear();
    if (!hasProject_) {
        return;
    }
    QHash<QString, QTreeWidgetItem*> directoryItems;
    const auto newItem = [this](QTreeWidgetItem* parent) {
        // A null parent means a top-level row, and QTreeWidgetItem(nullptr)
        // would create a detached item instead of attaching it to the tree.
        return parent != nullptr ? new QTreeWidgetItem(parent)
                                 : new QTreeWidgetItem(tree_);
    };
    for (const QString& file : files_) {
        const QString relative = QDir(rootDirectory_).relativeFilePath(file);
        const QStringList parts = relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            continue;
        }
        QTreeWidgetItem* parent = nullptr;
        QString key;
        for (int i = 0; i + 1 < parts.size(); ++i) {
            key += QLatin1Char('/') + parts.at(i);
            auto it = directoryItems.find(key);
            if (it == directoryItems.end()) {
                auto* directory = newItem(parent);
                directory->setText(0, parts.at(i));
                directory->setIcon(0, QIcon::fromTheme(QStringLiteral("folder")));
                directoryItems.insert(key, directory);
                parent = directory;
            } else {
                parent = *it;
            }
        }
        auto* item = newItem(parent);
        item->setText(0, parts.constLast());
        item->setIcon(0, iconForFile(file));
        item->setData(0, Qt::UserRole, QDir::toNativeSeparators(file));
        item->setToolTip(0, QDir::toNativeSeparators(file));
    }
    tree_->expandToDepth(0);
}
