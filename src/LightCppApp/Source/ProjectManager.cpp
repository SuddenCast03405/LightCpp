#include "LightCpp/App/ProjectManager.hpp"

#include "LightCpp/App/CompileDatabase.hpp"
#include "LightCpp/App/FileOperations.hpp"
#include "LightCpp/Project/CMakeListsEditor.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QPushButton>
#include <QSet>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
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
           || name == QStringLiteral("target")
           || name == QStringLiteral("zig-out")
           || name == QStringLiteral("zig-cache")
           || name == QStringLiteral("__pycache__")
           || name == QStringLiteral("venv")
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

/// Files worth listing for a project: built-in C/C++/CMake files plus any
/// pattern or descriptor supplied by loaded language/project plugins.
bool isProjectFile(const QString& fileName,
                   const ProjectManager::ProjectFilePolicy& policy)
{
    if (fileName.compare(QStringLiteral("CMakeLists.txt"),
                         Qt::CaseInsensitive) == 0) {
        return true;
    }
    static const QSet<QString> suffixes = {
        QStringLiteral("c"),    QStringLiteral("cc"),   QStringLiteral("cpp"),
        QStringLiteral("cxx"),  QStringLiteral("c++"),  QStringLiteral("h"),
        QStringLiteral("hh"),   QStringLiteral("hpp"),  QStringLiteral("hxx"),
        QStringLiteral("h++"),  QStringLiteral("inl"),  QStringLiteral("ipp"),
        QStringLiteral("tpp"),  QStringLiteral("cmake"),
    };
    const QFileInfo info(fileName);
    const QString suffix = info.suffix().toLower();
    if (suffixes.contains(suffix)) {
        return true;
    }
    const QString lowerName = fileName.toLower();
    for (const QString& descriptor : policy.descriptorNames) {
        const QString pattern = descriptor.trimmed();
        if (pattern.isEmpty()) {
            continue;
        }
        if (lowerName == pattern.toLower()
            || QDir::match(pattern.toLower(), lowerName)) {
            return true;
        }
    }
    for (const QString& rawPattern : policy.filePatterns) {
        const QString pattern = rawPattern.trimmed();
        if (pattern.isEmpty()) {
            continue;
        }
        if (lowerName == pattern.toLower()
            || QDir::match(pattern.toLower(), lowerName)) {
            return true;
        }
    }
    if (!policy.typeLabels.isEmpty()
        && (policy.typeLabels.contains(lowerName)
            || (!suffix.isEmpty() && policy.typeLabels.contains(suffix)))) {
        return true;
    }
    return false;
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
                          const ProjectManager::ProjectFilePolicy& policy,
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
            collectFromDirectory(entry.absoluteFilePath(), depth + 1, policy,
                                 seen, files);
        } else if (entry.isFile() && isProjectFile(entry.fileName(), policy)) {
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

/// Two-column tree: the name and its type. The type is the human-readable
/// kind of the file, so the panel says what belongs to the project — not just
/// that a file exists.
constexpr int kColumnName = 0;
constexpr int kColumnType = 1;
/// File rows carry their path in Qt::UserRole (the historical role tests and
/// the host rely on); directory rows carry it in Qt::UserRole + 1 so a row
/// with a Qt::UserRole path always names a file.
constexpr int kDirectoryPathRole = Qt::UserRole + 1;

QString pathOf(const QTreeWidgetItem* item)
{
    if (item == nullptr) {
        return {};
    }
    const QString file = item->data(kColumnName, Qt::UserRole).toString();
    if (!file.isEmpty()) {
        return file;
    }
    return item->data(kColumnName, kDirectoryPathRole).toString();
}

}  // namespace

QString ProjectManager::fileTypeLabel(const QString& path)
{
    return fileTypeLabel(path, {});
}

QString ProjectManager::fileTypeLabel(
    const QString& path, const QHash<QString, QString>& extraLabels)
{
    const QFileInfo info(path);
    if (info.isDir()) {
        return QObject::tr("Folder");
    }
    const QString fileName = info.fileName();
    const QString lowerName = fileName.toLower();
    const QString suffix = info.suffix().toLower();
    if (const auto byName = extraLabels.constFind(lowerName);
        byName != extraLabels.constEnd() && !byName.value().isEmpty()) {
        return byName.value();
    }
    if (fileName.compare(QStringLiteral("CMakeLists.txt"),
                         Qt::CaseInsensitive) == 0) {
        return QObject::tr("CMake");
    }
    if (suffix == QStringLiteral("c")) {
        return QObject::tr("C Source");
    }
    if (suffix == QStringLiteral("cc") || suffix == QStringLiteral("cpp")
        || suffix == QStringLiteral("cxx") || suffix == QStringLiteral("c++")) {
        return QObject::tr("C++ Source");
    }
    if (suffix == QStringLiteral("h") || suffix == QStringLiteral("hh")
        || suffix == QStringLiteral("hpp") || suffix == QStringLiteral("hxx")
        || suffix == QStringLiteral("h++")) {
        return QObject::tr("C++ Header");
    }
    if (suffix == QStringLiteral("inl") || suffix == QStringLiteral("ipp")
        || suffix == QStringLiteral("tpp")) {
        return QObject::tr("C++ Inline");
    }
    if (suffix == QStringLiteral("cmake")) {
        return QObject::tr("CMake Script");
    }
    if (!suffix.isEmpty()) {
        if (const auto bySuffix = extraLabels.constFind(suffix);
            bySuffix != extraLabels.constEnd() && !bySuffix.value().isEmpty()) {
            return bySuffix.value();
        }
    }
    if (suffix == QStringLiteral("py") || suffix == QStringLiteral("pyi")) {
        return QObject::tr("Python Source");
    }
    if (suffix == QStringLiteral("go")) {
        return QObject::tr("Go Source");
    }
    if (suffix == QStringLiteral("rs")) {
        return QObject::tr("Rust Source");
    }
    if (suffix == QStringLiteral("zig")) {
        return QObject::tr("Zig Source");
    }
    if (suffix == QStringLiteral("java")) {
        return QObject::tr("Java Source");
    }
    if (suffix == QStringLiteral("js") || suffix == QStringLiteral("mjs")
        || suffix == QStringLiteral("cjs")) {
        return QObject::tr("JavaScript Source");
    }
    if (suffix == QStringLiteral("ts") || suffix == QStringLiteral("mts")
        || suffix == QStringLiteral("cts")) {
        return QObject::tr("TypeScript Source");
    }
    if (suffix == QStringLiteral("toml") || suffix == QStringLiteral("json")
        || suffix == QStringLiteral("yaml") || suffix == QStringLiteral("yml")) {
        return QObject::tr("Config");
    }
    return {};
}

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
    tree_->setMinimumWidth(200);  // keep file names readable in the sidebar
    tree_->setColumnCount(2);
    tree_->setHeaderLabels({tr("Name"), tr("Type")});
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(kColumnName, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(kColumnType,
                                          QHeaderView::ResizeToContents);
    tree_->setUniformRowHeights(true);
    tree_->setAnimated(false);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setRootIsDecorated(true);
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tree_, &QTreeWidget::itemActivated, this,
            [this](QTreeWidgetItem* item, int) {
                const QString path = pathOf(item);
                if (!path.isEmpty() && !QFileInfo(path).isDir()) {
                    emit fileActivated(path);
                }
            });
    connect(tree_, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) {
                QTreeWidgetItem* item = tree_->itemAt(pos);
                QString target = targetDirectory(item);
                if (target.isEmpty()) {
                    target = rootDirectory_;
                }
                if (target.isEmpty()) {
                    return;
                }
                const QString clickedPath = pathOf(item);
                const bool hasClicked = !clickedPath.isEmpty()
                                        && QFileInfo::exists(clickedPath);

                auto* menu = new QMenu(tree_);
                menu->setAttribute(Qt::WA_DeleteOnClose);
                menu->addAction(tr("New File..."), this,
                                [this, target] { performNewFile(target); });
                menu->addAction(tr("New Folder..."), this,
                                [this, target] { performNewFolder(target); });
                if (hasClicked) {
                    menu->addSeparator();
                    menu->addAction(tr("Rename..."), this,
                                    [this, clickedPath] {
                                        performRename(clickedPath);
                                    });
                    menu->addAction(tr("Delete"), this,
                                    [this, clickedPath] {
                                        performDelete(clickedPath);
                                    });
                }
                menu->popup(tree_->viewport()->mapToGlobal(pos));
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

void ProjectManager::setFileTypeLabels(const QHash<QString, QString>& labels)
{
    typeLabels_ = labels;
}

QStringList ProjectManager::collectProjectFiles(const QString& rootDir)
{
    return collectProjectFiles(rootDir, {});
}

QStringList ProjectManager::collectProjectFiles(
    const QString& rootDir, const ProjectFilePolicy& policy)
{
    if (rootDir.isEmpty() || !QDir(rootDir).exists()) {
        return {};
    }
    QSet<QString> seen;
    QStringList files;
    collectFromCompileDatabase(rootDir, &seen, &files);
    collectFromDirectory(rootDir, 0, policy, &seen, &files);
    std::sort(files.begin(), files.end(), [](const QString& a, const QString& b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    return files;
}

QTreeWidgetItem* ProjectManager::addFileItem(QTreeWidgetItem* parent,
                                             const QString& path)
{
    auto* item = parent != nullptr ? new QTreeWidgetItem(parent)
                                   : new QTreeWidgetItem(tree_);
    item->setText(kColumnName, QFileInfo(path).fileName());
    item->setIcon(kColumnName, iconForFile(path));
    item->setText(kColumnType, fileTypeLabel(path, typeLabels_));
    item->setData(kColumnName, Qt::UserRole, QDir::toNativeSeparators(path));
    item->setToolTip(kColumnName, QDir::toNativeSeparators(path));
    return item;
}

QTreeWidgetItem* ProjectManager::addDirectoryItem(QTreeWidgetItem* parent,
                                                  const QString& path)
{
    auto* item = parent != nullptr ? new QTreeWidgetItem(parent)
                                   : new QTreeWidgetItem(tree_);
    item->setText(kColumnName, QFileInfo(path).fileName());
    item->setIcon(kColumnName, QIcon::fromTheme(QStringLiteral("folder")));
    item->setText(kColumnType, fileTypeLabel(path, typeLabels_));
    item->setData(kColumnName, kDirectoryPathRole,
                  QDir::toNativeSeparators(path));
    item->setToolTip(kColumnName, QDir::toNativeSeparators(path));
    return item;
}

void ProjectManager::rebuildTree()
{
    tree_->clear();
    if (!hasProject_) {
        return;
    }
    QHash<QString, QTreeWidgetItem*> directoryItems;
    for (const QString& file : files_) {
        const QString relative = QDir(rootDirectory_).relativeFilePath(file);
        const QStringList parts = relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            continue;
        }
        QTreeWidgetItem* parent = nullptr;
        // Relative path from the project root to the directory that holds
        // this file ("src" / "src/ui"). No leading separator: QDir treats a
        // leading "/" as an absolute path, which turned the directory into
        // "/src" — a path that does not exist, so its type label came out
        // empty.
        QString relativeDir;
        for (int i = 0; i + 1 < parts.size(); ++i) {
            if (i > 0) {
                relativeDir += QLatin1Char('/');
            }
            relativeDir += parts.at(i);
            auto it = directoryItems.find(relativeDir);
            if (it == directoryItems.end()) {
                auto* directory = addDirectoryItem(
                    parent,
                    QDir(rootDirectory_).absoluteFilePath(relativeDir));
                directoryItems.insert(relativeDir, directory);
                parent = directory;
            } else {
                parent = *it;
            }
        }
        addFileItem(parent, file);
    }
    tree_->expandToDepth(0);

    // A project file created through the panel's "New File" may be of a kind
    // the collector does not list yet (the collector only names C/C++ and
    // CMake files). Nothing to do here: the host re-collects after the
    // create, so the view always mirrors collectProjectFiles().
    if (!pendingSelection_.isEmpty()) {
        for (QTreeWidgetItemIterator it(tree_); *it != nullptr; ++it) {
            if (QDir::cleanPath(pathOf(*it))
                == QDir::cleanPath(pendingSelection_)) {
                tree_->setCurrentItem(*it);
                tree_->scrollToItem(*it);
                break;
            }
        }
        pendingSelection_.clear();
    }
}

QString ProjectManager::targetDirectory(const QTreeWidgetItem* item) const
{
    if (item == nullptr) {
        return {};
    }
    const QString path = pathOf(item);
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo info(path);
    return info.isDir() ? info.absoluteFilePath() : info.absolutePath();
}

bool ProjectManager::createFileIn(const QString& directory, const QString& name,
                                  QString* resultPath, QString* error)
{
    QString path;
    QString localError;
    if (!LightCpp::App::FileOperations::createFile(directory, name, &path,
                                                  &localError)) {
        if (error != nullptr) {
            *error = localError;
        }
        return false;
    }
    if (resultPath != nullptr) {
        *resultPath = path;
    }
    // A CMake project only compiles what CMakeLists.txt lists, so a new source
    // created here joins the first target's source list. Non-source files and
    // folders without a CMakeLists.txt are left alone.
    if (hasProject_ && QFileInfo(QDir(rootDirectory_)
                                     .filePath(QStringLiteral("CMakeLists.txt")))
                            .isFile()) {
        LightCpp::Project::addCMakeSource(rootDirectory_, path);
    }
    pendingSelection_ = path;
    emit entryCreated(path);
    emit projectFilesChanged();
    return true;
}

bool ProjectManager::createFolderIn(const QString& directory,
                                    const QString& name,
                                    QString* resultPath, QString* error)
{
    QString path;
    QString localError;
    if (!LightCpp::App::FileOperations::createDirectory(directory, name, &path,
                                                       &localError)) {
        if (error != nullptr) {
            *error = localError;
        }
        return false;
    }
    if (resultPath != nullptr) {
        *resultPath = path;
    }
    emit entryCreated(path);
    emit projectFilesChanged();
    return true;
}

bool ProjectManager::renameEntry(const QString& path, const QString& newName,
                                 QString* resultPath, QString* error)
{
    QString newPath;
    QString localError;
    if (!LightCpp::App::FileOperations::rename(path, newName, &newPath,
                                              &localError)) {
        if (error != nullptr) {
            *error = localError;
        }
        return false;
    }
    if (resultPath != nullptr) {
        *resultPath = newPath;
    }
    // Keep CMakeLists.txt in step: a renamed source under a CMake project must
    // not leave the target pointing at a file that no longer exists.
    if (hasProject_ && QFileInfo(QDir(rootDirectory_)
                                     .filePath(QStringLiteral("CMakeLists.txt")))
                            .isFile()) {
        LightCpp::Project::renameCMakeSource(rootDirectory_, path, newPath);
    }
    pendingSelection_ = newPath;
    emit entryRenamed(path, newPath);
    emit projectFilesChanged();
    return true;
}

bool ProjectManager::deleteEntry(const QString& path, QString* error)
{
    QString localError;
    if (!LightCpp::App::FileOperations::moveToTrash(path, &localError)) {
        if (error != nullptr) {
            *error = localError;
        }
        return false;
    }
    if (hasProject_ && QFileInfo(QDir(rootDirectory_)
                                     .filePath(QStringLiteral("CMakeLists.txt")))
                            .isFile()) {
        LightCpp::Project::removeCMakeSource(rootDirectory_, path);
    }
    emit entryDeleted(path);
    emit projectFilesChanged();
    return true;
}

void ProjectManager::performNewFile(const QString& directory)
{
    bool accepted = false;
    const QString name = QInputDialog::getText(
        tree_, tr("New File"), tr("File name:"), QLineEdit::Normal,
        QStringLiteral("untitled.cpp"), &accepted);
    if (!accepted) {
        return;
    }
    QString error;
    if (!createFileIn(directory, name.trimmed(), nullptr, &error)) {
        QMessageBox::warning(tree_, tr("New File"),
                             tr("Could not create the file \"%1\": %2")
                                 .arg(name, error));
    }
}

void ProjectManager::performNewFolder(const QString& directory)
{
    bool accepted = false;
    const QString name = QInputDialog::getText(
        tree_, tr("New Folder"), tr("Folder name:"), QLineEdit::Normal,
        QStringLiteral("New Folder"), &accepted);
    if (!accepted) {
        return;
    }
    QString error;
    if (!createFolderIn(directory, name.trimmed(), nullptr, &error)) {
        QMessageBox::warning(tree_, tr("New Folder"),
                             tr("Could not create the folder \"%1\": %2")
                                 .arg(name, error));
    }
}

void ProjectManager::performRename(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists()) {
        return;
    }
    bool accepted = false;
    const QString name = QInputDialog::getText(
        tree_, tr("Rename"), tr("New name:"), QLineEdit::Normal,
        info.fileName(), &accepted);
    if (!accepted || name.trimmed() == info.fileName()) {
        return;
    }
    QString error;
    if (!renameEntry(path, name.trimmed(), nullptr, &error)) {
        QMessageBox::warning(tree_, tr("Rename"),
                             tr("Could not rename \"%1\": %2")
                                 .arg(info.fileName(), error));
    }
}

void ProjectManager::performDelete(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists()) {
        return;
    }
    const QString question =
        info.isDir()
            ? tr("Move the folder \"%1\" and everything in it to the trash?")
                  .arg(info.fileName())
            : tr("Move the file \"%1\" to the trash?").arg(info.fileName());
    const auto reply = QMessageBox::question(
        tree_, tr("Delete"), question,
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!deleteEntry(path, &error)) {
        QMessageBox::warning(tree_, tr("Delete"),
                             tr("Could not delete \"%1\": %2")
                                 .arg(info.fileName(), error));
    }
}
