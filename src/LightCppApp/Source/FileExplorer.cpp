// FileExplorer — file-tree panel (in-layout widget, not a dock).

#include "LightCpp/App/FileExplorer.hpp"

#include "LightCpp/App/FileOperations.hpp"

#include <QFileInfo>
#include <QFont>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPoint>
#include <QTreeView>
#include <QVBoxLayout>

FileExplorer::FileExplorer(QWidget* parent)
    : QWidget(parent)
    , model_(new QFileSystemModel(this))
    , tree_(new QTreeView(this))
    , header_(new QLabel(tr("EXPLORER"), this))
{
    model_->setRootPath(QString());
    model_->setFilter(QDir::AllDirs | QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);

    tree_->setModel(model_);
    tree_->setRootIndex(model_->index(QString()));
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setUniformRowHeights(true);
    tree_->setHeaderHidden(false);
    tree_->setAnimated(false);
    tree_->hideColumn(1);  // size
    tree_->hideColumn(2);  // type
    tree_->hideColumn(3);  // date

    // Narrow the name column.
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    // A dock used to provide the caption bar; a plain widget needs its own
    // section header so the panel still reads as a titled area.
    QFont headerFont = header_->font();
    headerFont.setBold(true);
    headerFont.setPointSizeF(headerFont.pointSizeF() * 0.9);
    header_->setFont(headerFont);
    header_->setContentsMargins(6, 4, 6, 4);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(header_);
    layout->addWidget(tree_, 1);

    setObjectName(QStringLiteral("FileExplorer"));

    connect(tree_, &QTreeView::doubleClicked,
            this, &FileExplorer::onDoubleClicked);

    // Right-click offers file management and batch formatting of the folder
    // the click names.
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tree_, &QWidget::customContextMenuRequested,
            this, &FileExplorer::onContextMenu);
}

void FileExplorer::setRootPath(const QString& path)
{
    rootPath_ = path;
    model_->setRootPath(path);
    tree_->setRootIndex(model_->index(path));
}

void FileExplorer::onDoubleClicked(const QModelIndex& index)
{
    const QString path = model_->filePath(index);
    if (QFileInfo(path).isFile()) {
        emit fileActivated(path);
    }
}

void FileExplorer::selectPath(const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    const QModelIndex index = model_->index(path);
    if (!index.isValid()) {
        return;
    }
    tree_->setCurrentIndex(index);
    tree_->scrollTo(index);
}

bool FileExplorer::createFileIn(const QString& directory, const QString& name,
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
    selectPath(path);
    emit filesystemChanged(path);
    return true;
}

bool FileExplorer::createFolderIn(const QString& directory,
                                  const QString& name, QString* resultPath,
                                  QString* error)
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
    selectPath(path);
    emit filesystemChanged(path);
    return true;
}

bool FileExplorer::renameEntry(const QString& path, const QString& newName,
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
    selectPath(newPath);
    emit entryRenamed(path, newPath);
    return true;
}

bool FileExplorer::deleteEntry(const QString& path, QString* error)
{
    QString localError;
    if (!LightCpp::App::FileOperations::moveToTrash(path, &localError)) {
        if (error != nullptr) {
            *error = localError;
        }
        return false;
    }
    emit filesystemChanged(path);
    return true;
}

void FileExplorer::performNewFile(const QString& directory)
{
    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("New File"), tr("File name:"), QLineEdit::Normal,
        QStringLiteral("untitled.txt"), &accepted);
    if (!accepted) {
        return;
    }
    QString error;
    if (!createFileIn(directory, name.trimmed(), nullptr, &error)) {
        QMessageBox::warning(this, tr("New File"),
                             tr("Could not create the file \"%1\": %2")
                                 .arg(name, error));
    }
}

void FileExplorer::performNewFolder(const QString& directory)
{
    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("New Folder"), tr("Folder name:"), QLineEdit::Normal,
        QStringLiteral("New Folder"), &accepted);
    if (!accepted) {
        return;
    }
    QString error;
    if (!createFolderIn(directory, name.trimmed(), nullptr, &error)) {
        QMessageBox::warning(this, tr("New Folder"),
                             tr("Could not create the folder \"%1\": %2")
                                 .arg(name, error));
    }
}

void FileExplorer::performRename(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists()) {
        return;
    }
    bool accepted = false;
    const QString name = QInputDialog::getText(
        this, tr("Rename"), tr("New name:"), QLineEdit::Normal,
        info.fileName(), &accepted);
    if (!accepted || name.trimmed() == info.fileName()) {
        return;
    }
    QString error;
    if (!renameEntry(path, name.trimmed(), nullptr, &error)) {
        QMessageBox::warning(this, tr("Rename"),
                             tr("Could not rename \"%1\": %2")
                                 .arg(info.fileName(), error));
    }
}

void FileExplorer::performDelete(const QString& path)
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
        this, tr("Delete"), question,
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!deleteEntry(path, &error)) {
        QMessageBox::warning(this, tr("Delete"),
                             tr("Could not delete \"%1\": %2")
                                 .arg(info.fileName(), error));
    }
}

void FileExplorer::onContextMenu(const QPoint& pos)
{
    const QModelIndex index = tree_->indexAt(pos);
    QString target;       // the folder a new entry is created in
    QString clickedPath;  // the file/folder the click named, if any
    if (index.isValid()) {
        clickedPath = model_->filePath(index);
        const QFileInfo info(clickedPath);
        target = info.isDir() ? clickedPath : info.absolutePath();
    } else {
        target = rootPath_;
    }
    if (target.isEmpty()) {
        return;
    }
    const QFileInfo clickedInfo(clickedPath);
    const bool hasClicked = !clickedPath.isEmpty() && clickedInfo.exists();

    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    if (hasClicked && clickedInfo.isDir()) {
        menu->addAction(tr("New File..."), this,
                        [this, target = clickedPath] { performNewFile(target); });
        menu->addAction(tr("New Folder..."), this,
                        [this, target = clickedPath] { performNewFolder(target); });
    } else if (!hasClicked) {
        // Empty space inside the panel: create in the Explorer root.
        menu->addAction(tr("New File..."), this,
                        [this, target] { performNewFile(target); });
        menu->addAction(tr("New Folder..."), this,
                        [this, target] { performNewFolder(target); });
    } else {
        // A file was clicked: new entries belong in its parent folder.
        menu->addAction(tr("New File..."), this,
                        [this, target] { performNewFile(target); });
        menu->addAction(tr("New Folder..."), this,
                        [this, target] { performNewFolder(target); });
    }

    if (hasClicked) {
        menu->addSeparator();
        menu->addAction(tr("Rename..."), this,
                        [this, path = clickedPath] { performRename(path); });
        menu->addAction(tr("Delete"), this,
                        [this, path = clickedPath] { performDelete(path); });
    }

    menu->addSeparator();
    menu->addAction(tr("Format This Folder"),
                    this, [this, target] { emit formatFolderRequested(target); });
    // customContextMenuRequested delivers viewport-relative coordinates for
    // scroll-area subclasses, so map from the viewport to the screen.
    menu->popup(tree_->viewport()->mapToGlobal(pos));
}
