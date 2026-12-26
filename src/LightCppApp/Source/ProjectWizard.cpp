#include "LightCpp/App/ProjectWizard.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QShortcut>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStandardPaths>
#include <QStyle>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QWizardPage>

#include <algorithm>
#include <utility>

namespace LightCpp::App {

namespace {

enum PageId {
    PageTemplate = 0,
    PageProject = 1,
    PageClass = 2,
    PageKit = 3,
    PageManagement = 4
};

QString hostPlatform()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#else
    return QStringLiteral("Linux");
#endif
}

bool qtAvailable()
{
    for (const QString& name :
         {QStringLiteral("qmake6"), QStringLiteral("qmake"),
          QStringLiteral("qtpaths6"), QStringLiteral("qtpaths")}) {
        if (!QStandardPaths::findExecutable(name).isEmpty()) {
            return true;
        }
    }
    return false;
}

QString nativePath(const QString& path)
{
    return QDir::toNativeSeparators(path);
}

bool isSafeName(const QString& name)
{
    return !name.isEmpty() && name != QLatin1String(".")
           && name != QLatin1String("..") && !name.contains(QLatin1Char('/'))
           && !name.contains(QLatin1Char('\\'));
}

bool isSafeRelativePath(const QString& path)
{
    return !path.isEmpty() && !QDir::isAbsolutePath(path)
           && path != QLatin1String("..")
           && !path.startsWith(QLatin1String("../"))
           && !path.contains(QLatin1String("/../"))
           && !path.endsWith(QLatin1String("/.."));
}

QString projectDirectoryFor(const ProjectWizardResult& result)
{
    const QString location = result.location.trimmed();
    if (location.isEmpty()) {
        return {};
    }
    if (result.sameDirectory) {
        return QDir(location).filePath(result.projectName.trimmed());
    }
    return QDir(QDir(location).filePath(result.solutionName.trimmed()))
        .filePath(result.projectName.trimmed());
}

QString tagText(const QStringList& tags)
{
    QStringList decorated;
    decorated.reserve(tags.size());
    for (const QString& tag : tags) {
        decorated.append(QStringLiteral("  ") + tag + QStringLiteral("  "));
    }
    return decorated.join(QStringLiteral(" "));
}

QIcon templateIcon(QWidget* widget, const QString& name)
{
    const QStyle* style = widget != nullptr ? widget->style()
                                            : QApplication::style();
    if (name == QLatin1String("empty")) {
        return style->standardIcon(QStyle::SP_FileIcon);
    }
    if (name == QLatin1String("console")) {
        return style->standardIcon(QStyle::SP_ComputerIcon);
    }
    if (name == QLatin1String("desktop")) {
        return style->standardIcon(QStyle::SP_DesktopIcon);
    }
    if (name == QLatin1String("library")) {
        return style->standardIcon(QStyle::SP_DirIcon);
    }
    if (name == QLatin1String("qt")) {
        return style->standardIcon(QStyle::SP_FileDialogDetailedView);
    }
    return style->standardIcon(QStyle::SP_FileIcon);
}

class TemplatePage final : public QWizardPage {
public:
    TemplatePage(const QVector<ProjectWizardTemplate>* templates,
                 ProjectWizardResult* result, QWidget* parent = nullptr)
        : QWizardPage(parent)
        , templates_(templates)
        , result_(result)
    {
        setTitle(tr("选择模板"));
        setSubTitle(tr("选择要创建的项目类型。列表由已加载的语言插件提供。"));

        auto* layout = new QVBoxLayout(this);

        auto* searchRow = new QHBoxLayout;
        search_ = new QLineEdit(this);
        search_->setObjectName(QStringLiteral("projectTemplateSearch"));
        search_->setPlaceholderText(tr("搜索模板 (Alt+S)"));
        search_->setClearButtonEnabled(true);
        clear_ = new QPushButton(tr("全部清除(C)"), this);
        clear_->setFlat(true);
        searchRow->addWidget(search_, 1);
        searchRow->addWidget(clear_, 0);
        layout->addLayout(searchRow);

        auto* filterRow = new QHBoxLayout;
        language_ = new QComboBox(this);
        language_->setObjectName(QStringLiteral("projectTemplateLanguage"));
        platform_ = new QComboBox(this);
        platform_->setObjectName(QStringLiteral("projectTemplatePlatform"));
        type_ = new QComboBox(this);
        type_->setObjectName(QStringLiteral("projectTemplateType"));
        filterRow->addWidget(language_, 1);
        filterRow->addWidget(platform_, 1);
        filterRow->addWidget(type_, 1);
        layout->addLayout(filterRow);

        list_ = new QListWidget(this);
        list_->setObjectName(QStringLiteral("projectTemplateList"));
        list_->setSelectionMode(QAbstractItemView::SingleSelection);
        list_->setSpacing(2);
        list_->setUniformItemSizes(false);
        list_->setStyleSheet(QStringLiteral(
            "QListWidget { border: 1px solid #c9ced6; }"
            "QListWidget::item:selected { background: #dbe8f7; color: #1f1f1f; }"));
        layout->addWidget(list_, 1);

        populateFilters();
        populateList();

        connect(search_, &QLineEdit::textChanged, this,
                [this](const QString&) { applyFilters(); });
        connect(language_, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) { applyFilters(); });
        connect(platform_, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) { applyFilters(); });
        connect(type_, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) { applyFilters(); });
        connect(clear_, &QPushButton::clicked, this, [this] {
            search_->clear();
            language_->setCurrentIndex(0);
            platform_->setCurrentIndex(0);
            type_->setCurrentIndex(0);
        });
        connect(list_, &QListWidget::currentItemChanged, this,
                [this](QListWidgetItem* current, QListWidgetItem*) {
                    result_->templateIndex =
                        current != nullptr ? current->data(Qt::UserRole).toInt()
                                           : -1;
                    emit completeChanged();
                });
        auto* focusSearch = new QShortcut(QKeySequence(QStringLiteral("Alt+S")),
                                          this);
        connect(focusSearch, &QShortcut::activated, this, [this] {
            search_->setFocus();
            search_->selectAll();
        });

        applyFilters();
    }

    [[nodiscard]] bool isComplete() const override
    {
        QListWidgetItem* current = list_->currentItem();
        return current != nullptr && !current->isHidden();
    }

    [[nodiscard]] int nextId() const override { return PageProject; }

private:
    void populateFilters()
    {
        QStringList languages;
        QStringList platforms;
        QStringList types;
        for (const ProjectWizardTemplate& item : *templates_) {
            if (!languages.contains(item.language, Qt::CaseInsensitive)
                && !item.language.isEmpty()) {
                languages.append(item.language);
            }
            for (const QString& platform : item.platforms) {
                if (!platforms.contains(platform, Qt::CaseInsensitive)) {
                    platforms.append(platform);
                }
            }
            for (const QString& tag : item.tags) {
                if (!types.contains(tag, Qt::CaseInsensitive)) {
                    types.append(tag);
                }
            }
        }
        languages.sort(Qt::CaseInsensitive);
        platforms.sort(Qt::CaseInsensitive);
        types.sort(Qt::CaseInsensitive);

        language_->addItem(tr("所有语言"), QString());
        for (const QString& language : languages) {
            language_->addItem(language, language);
        }
        platform_->addItem(tr("所有平台"), QString());
        for (const QString& platform : platforms) {
            platform_->addItem(platform, platform);
        }
        const int hostIndex = platform_->findData(hostPlatform());
        if (hostIndex >= 0) {
            platform_->setCurrentIndex(hostIndex);
        }
        type_->addItem(tr("所有项目类型"), QString());
        for (const QString& type : types) {
            type_->addItem(type, type);
        }
    }

    void populateList()
    {
        for (int i = 0; i < templates_->size(); ++i) {
            const ProjectWizardTemplate& item = templates_->at(i);
            if (item.requiresQt && !qtAvailable()) {
                continue;
            }
            auto* row = new QListWidgetItem(list_);
            row->setData(Qt::UserRole, i);
            row->setIcon(templateIcon(this, item.icon));

            auto* widget = new QWidget(list_);
            widget->setAttribute(Qt::WA_TransparentForMouseEvents);
            auto* rowLayout = new QVBoxLayout(widget);
            rowLayout->setContentsMargins(4, 4, 8, 4);
            rowLayout->setSpacing(2);

            auto* title = new QLabel(item.name, widget);
            title->setStyleSheet(
                QStringLiteral("color: #1f1f1f; background: transparent;"));
            QFont titleFont = title->font();
            titleFont.setBold(true);
            title->setFont(titleFont);
            rowLayout->addWidget(title);

            auto* description = new QLabel(item.description, widget);
            description->setWordWrap(true);
            description->setStyleSheet(QStringLiteral(
                "color: #5a6270; background: transparent;"));
            rowLayout->addWidget(description);

            if (!item.tags.isEmpty()) {
                auto* tags = new QLabel(tagText(item.tags), widget);
                tags->setStyleSheet(
                    QStringLiteral("color: #2d5c9e; background: #edf3fb; "
                                   "border: 1px solid #d4e2f5; "
                                   "border-radius: 6px; padding: 2px 6px;"));
                tags->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                rowLayout->addWidget(tags, 0, Qt::AlignLeft);
            }
            list_->setItemWidget(row, widget);
            row->setSizeHint(QSize(0, qMax(92, widget->sizeHint().height() + 8)));
        }
        QTimer::singleShot(0, this, [this] { updateRowHeights(); });
    }

    void showEvent(QShowEvent* event) override
    {
        QWizardPage::showEvent(event);
        updateRowHeights();
        QTimer::singleShot(0, this, [this] { updateRowHeights(); });
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QWizardPage::resizeEvent(event);
        updateRowHeights();
    }

    void updateRowHeights()
    {
        if (list_ == nullptr) {
            return;
        }
        const int viewportWidth = list_->viewport()->width();
        const int iconPadding = list_->iconSize().isValid()
                                    ? list_->iconSize().width() + 20
                                    : 44;
        const int availableWidth = qMax(180, viewportWidth - iconPadding);
        for (int i = 0; i < list_->count(); ++i) {
            QListWidgetItem* row = list_->item(i);
            QWidget* widget = list_->itemWidget(row);
            if (widget == nullptr) {
                continue;
            }
            if (QLayout* layout = widget->layout()) {
                layout->activate();
            }
            int height = widget->sizeHint().height();
            if (widget->hasHeightForWidth()) {
                height = qMax(height, widget->heightForWidth(availableWidth));
            }
            // Leave room for the bordered tags badge so its bottom edge never clips.
            row->setSizeHint(QSize(0, qMax(88, height + 8)));
        }
        list_->doItemsLayout();
    }

    void applyFilters()
    {
        const QString text = search_->text().trimmed();
        const QString language = language_->currentData().toString();
        const QString platform = platform_->currentData().toString();
        const QString type = type_->currentData().toString();

        for (int i = 0; i < list_->count(); ++i) {
            QListWidgetItem* row = list_->item(i);
            const int index = row->data(Qt::UserRole).toInt();
            if (index < 0 || index >= templates_->size()) {
                row->setHidden(true);
                continue;
            }
            const ProjectWizardTemplate& item = templates_->at(index);
            bool matches = true;
            if (!language.isEmpty()) {
                matches = item.language.compare(language, Qt::CaseInsensitive)
                          == 0;
            }
            if (matches && !platform.isEmpty() && !item.platforms.isEmpty()) {
                matches = item.platforms.contains(platform, Qt::CaseInsensitive);
            }
            if (matches && !type.isEmpty()) {
                matches = item.tags.contains(type, Qt::CaseInsensitive);
            }
            if (matches && !text.isEmpty()) {
                const QString haystack = item.name + QLatin1Char('\n')
                                         + item.description + QLatin1Char('\n')
                                         + item.tags.join(QLatin1Char(' '))
                                         + QLatin1Char('\n') + item.language;
                matches = haystack.contains(text, Qt::CaseInsensitive);
            }
            row->setHidden(!matches);
        }

        QListWidgetItem* current = list_->currentItem();
        if (current == nullptr || current->isHidden()) {
            QListWidgetItem* firstVisible = nullptr;
            for (int i = 0; i < list_->count(); ++i) {
                if (!list_->item(i)->isHidden()) {
                    firstVisible = list_->item(i);
                    break;
                }
            }
            list_->setCurrentItem(firstVisible);
        }
        emit completeChanged();
    }

    const QVector<ProjectWizardTemplate>* templates_ = nullptr;
    ProjectWizardResult* result_ = nullptr;
    QLineEdit* search_ = nullptr;
    QPushButton* clear_ = nullptr;
    QComboBox* language_ = nullptr;
    QComboBox* platform_ = nullptr;
    QComboBox* type_ = nullptr;
    QListWidget* list_ = nullptr;
};

class ProjectPage final : public QWizardPage {
public:
    ProjectPage(const QVector<ProjectWizardTemplate>* templates,
                ProjectWizardResult* result, const QString& defaultLocation,
                QWidget* parent = nullptr)
        : QWizardPage(parent)
        , templates_(templates)
        , result_(result)
        , defaultLocation_(defaultLocation)
    {
        setTitle(tr("配置新项目"));
        setSubTitle(tr("指定项目名称、位置和解决方案名称。"));

        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        name_ = new QLineEdit(this);
        name_->setObjectName(QStringLiteral("projectWizardName"));
        form->addRow(tr("项目名称(&J)"), name_);

        auto* locationRow = new QHBoxLayout;
        location_ = new QLineEdit(this);
        location_->setObjectName(QStringLiteral("projectWizardLocation"));
        auto* browse = new QPushButton(tr("..."), this);
        locationRow->addWidget(location_, 1);
        locationRow->addWidget(browse, 0);
        form->addRow(tr("位置(&L)"), locationRow);

        solution_ = new QLineEdit(this);
        solution_->setObjectName(QStringLiteral("projectWizardSolution"));
        form->addRow(tr("解决方案名称(&M)"), solution_);

        sameDirectory_ = new QCheckBox(
            tr("将解决方案和项目放在同一目录中(&D)"), this);
        sameDirectory_->setChecked(true);
        form->addRow(QString(), sameDirectory_);

        preview_ = new QLabel(this);
        preview_->setWordWrap(true);
        preview_->setStyleSheet(QStringLiteral("color: #444;"));
        form->addRow(QString(), preview_);

        layout->addLayout(form);
        layout->addStretch(1);

        connect(name_, &QLineEdit::textChanged, this, [this] {
            if (!solutionEdited_ || sameDirectory_->isChecked()) {
                QSignalBlocker blocker(solution_);
                solution_->setText(name_->text());
            }
            sync();
        });
        connect(location_, &QLineEdit::textChanged, this,
                [this](const QString&) { sync(); });
        connect(solution_, &QLineEdit::textEdited, this, [this] {
            solutionEdited_ = true;
            sync();
        });
        connect(sameDirectory_, &QCheckBox::toggled, this, [this](bool) {
            sync();
        });
        connect(browse, &QPushButton::clicked, this, [this] {
            const QString dir = QFileDialog::getExistingDirectory(
                this, tr("选择项目位置"), location_->text());
            if (!dir.isEmpty()) {
                location_->setText(nativePath(dir));
            }
        });
    }

    void initializePage() override
    {
        if (location_->text().isEmpty()) {
            location_->setText(nativePath(defaultLocation_));
        }
        if (name_->text().isEmpty() && result_->templateIndex >= 0
            && result_->templateIndex < templates_->size()) {
            name_->setText(templates_->at(result_->templateIndex).defaultName);
        }
        if (solution_->text().isEmpty()) {
            solution_->setText(name_->text());
        }
        sync();
    }

    [[nodiscard]] bool isComplete() const override
    {
        if (!isSafeName(name_->text().trimmed())
            || location_->text().trimmed().isEmpty()) {
            return false;
        }
        return sameDirectory_->isChecked()
               || isSafeName(solution_->text().trimmed());
    }

    [[nodiscard]] int nextId() const override
    {
        const ProjectWizardTemplate* item = currentTemplate();
        if (item != nullptr && item->classWizard) {
            return PageClass;
        }
        if (item != nullptr && item->needsKit) {
            return PageKit;
        }
        return PageManagement;
    }

    [[nodiscard]] bool validatePage() override
    {
        if (!isSafeName(name_->text().trimmed())
            || (!sameDirectory_->isChecked()
                && !isSafeName(solution_->text().trimmed()))) {
            QMessageBox::warning(
                this, tr("名称无效"),
                tr("项目名称和解决方案名称不能为空，也不能包含路径分隔符。"));
            return false;
        }
        const QString directory = projectDirectoryFor(*result_);
        if (directory.isEmpty()) {
            return false;
        }
        const QDir dir(directory);
        if (dir.exists()
            && !dir.entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty()) {
            return QMessageBox::question(
                       this, tr("目录不为空"),
                       tr("目录 %1 已存在且不为空。是否继续并在其中创建项目？")
                           .arg(nativePath(directory)),
                       QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                   == QMessageBox::Yes;
        }
        return true;
    }

private:
    [[nodiscard]] const ProjectWizardTemplate* currentTemplate() const
    {
        if (result_->templateIndex < 0
            || result_->templateIndex >= templates_->size()) {
            return nullptr;
        }
        return &templates_->at(result_->templateIndex);
    }

    void sync()
    {
        const ProjectWizardTemplate* item = currentTemplate();
        result_->classWizard = item != nullptr && item->classWizard;
        result_->projectName = name_->text().trimmed();
        result_->location = location_->text().trimmed();
        result_->sameDirectory = sameDirectory_->isChecked();
        solution_->setEnabled(!sameDirectory_->isChecked());
        if (sameDirectory_->isChecked()) {
            QSignalBlocker blocker(solution_);
            solution_->setText(result_->projectName);
            result_->solutionName = result_->projectName;
        } else {
            result_->solutionName = solution_->text().trimmed();
        }
        result_->projectDirectory = projectDirectoryFor(*result_);
        if (result_->projectDirectory.isEmpty()) {
            preview_->clear();
        } else {
            preview_->setText(
                tr("项目将在 %1 中创建。")
                    .arg(nativePath(result_->projectDirectory)));
        }
        emit completeChanged();
    }

    const QVector<ProjectWizardTemplate>* templates_ = nullptr;
    ProjectWizardResult* result_ = nullptr;
    QString defaultLocation_;
    QLineEdit* name_ = nullptr;
    QLineEdit* location_ = nullptr;
    QLineEdit* solution_ = nullptr;
    QCheckBox* sameDirectory_ = nullptr;
    QLabel* preview_ = nullptr;
    bool solutionEdited_ = false;
};

class ClassPage final : public QWizardPage {
public:
    ClassPage(const QVector<ProjectWizardTemplate>* templates,
              ProjectWizardResult* result, QWidget* parent = nullptr)
        : QWizardPage(parent)
        , templates_(templates)
        , result_(result)
    {
        setTitle(tr("类信息"));
        setSubTitle(tr("指定要为哪个类生成骨架源代码文件。"));

        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        className_ = new QLineEdit(this);
        className_->setObjectName(QStringLiteral("projectWizardClassName"));
        form->addRow(tr("类名："), className_);

        baseClass_ = new QComboBox(this);
        baseClass_->setObjectName(QStringLiteral("projectWizardBaseClass"));
        form->addRow(tr("基类："), baseClass_);

        header_ = new QLineEdit(this);
        header_->setObjectName(QStringLiteral("projectWizardHeader"));
        form->addRow(tr("头文件："), header_);

        source_ = new QLineEdit(this);
        source_->setObjectName(QStringLiteral("projectWizardSource"));
        form->addRow(tr("源文件："), source_);

        generateForm_ = new QCheckBox(tr("生成窗体"), this);
        generateForm_->setChecked(true);
        form->addRow(QString(), generateForm_);

        formFile_ = new QLineEdit(this);
        formFile_->setObjectName(QStringLiteral("projectWizardForm"));
        form->addRow(tr("窗体文件："), formFile_);

        layout->addLayout(form);
        layout->addStretch(1);

        connect(className_, &QLineEdit::textChanged, this, [this] {
            if (!filesEdited_) {
                const QString stem = className_->text().trimmed().toLower();
                if (!stem.isEmpty()) {
                    QSignalBlocker headerBlocker(header_);
                    QSignalBlocker sourceBlocker(source_);
                    QSignalBlocker formBlocker(formFile_);
                    header_->setText(stem + QStringLiteral(".h"));
                    source_->setText(stem + QStringLiteral(".cpp"));
                    formFile_->setText(stem + QStringLiteral(".ui"));
                }
            }
            sync();
        });
        for (QLineEdit* edit : {header_, source_, formFile_}) {
            connect(edit, &QLineEdit::textEdited, this, [this] {
                filesEdited_ = true;
                sync();
            });
        }
        connect(baseClass_, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) { sync(); });
        connect(generateForm_, &QCheckBox::toggled, this, [this](bool checked) {
            formFile_->setEnabled(checked);
            sync();
        });
    }

    void initializePage() override
    {
        const ProjectWizardTemplate* item = currentTemplate();
        const QStringList bases =
            item != nullptr && !item->baseClasses.isEmpty()
                ? item->baseClasses
                : QStringList{QStringLiteral("QMainWindow"),
                              QStringLiteral("QWidget"), QStringLiteral("QDialog")};
        if (baseClass_->count() == 0) {
            baseClass_->addItems(bases);
        }
        if (className_->text().isEmpty()) {
            className_->setText(QStringLiteral("MainWindow"));
        }
        if (baseClass_->currentText().isEmpty()) {
            baseClass_->setCurrentText(QStringLiteral("QMainWindow"));
        }
        if (header_->text().isEmpty()) {
            header_->setText(QStringLiteral("mainwindow.h"));
        }
        if (source_->text().isEmpty()) {
            source_->setText(QStringLiteral("mainwindow.cpp"));
        }
        if (formFile_->text().isEmpty()) {
            formFile_->setText(QStringLiteral("mainwindow.ui"));
        }
        sync();
    }

    [[nodiscard]] bool isComplete() const override
    {
        static const QRegularExpression identifier(
            QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
        if (!identifier.match(className_->text().trimmed()).hasMatch()) {
            return false;
        }
        if (!isSafeRelativePath(header_->text().trimmed())
            || !isSafeRelativePath(source_->text().trimmed())) {
            return false;
        }
        return !generateForm_->isChecked()
               || isSafeRelativePath(formFile_->text().trimmed());
    }

    [[nodiscard]] int nextId() const override
    {
        const ProjectWizardTemplate* item = currentTemplate();
        return item != nullptr && item->needsKit ? PageKit : PageManagement;
    }

private:
    [[nodiscard]] const ProjectWizardTemplate* currentTemplate() const
    {
        if (result_->templateIndex < 0
            || result_->templateIndex >= templates_->size()) {
            return nullptr;
        }
        return &templates_->at(result_->templateIndex);
    }

    void sync()
    {
        result_->classWizard = true;
        result_->className = className_->text().trimmed();
        result_->baseClass = baseClass_->currentText();
        result_->headerFile = header_->text().trimmed();
        result_->sourceFile = source_->text().trimmed();
        result_->formFile = formFile_->text().trimmed();
        result_->generateForm = generateForm_->isChecked();
        emit completeChanged();
    }

    const QVector<ProjectWizardTemplate>* templates_ = nullptr;
    ProjectWizardResult* result_ = nullptr;
    QLineEdit* className_ = nullptr;
    QComboBox* baseClass_ = nullptr;
    QLineEdit* header_ = nullptr;
    QLineEdit* source_ = nullptr;
    QCheckBox* generateForm_ = nullptr;
    QLineEdit* formFile_ = nullptr;
    bool filesEdited_ = false;
};

class KitPage final : public QWizardPage {
public:
    KitPage(const QVector<ProjectWizardKit>* kits, ProjectWizardResult* result,
            QWidget* parent = nullptr)
        : QWizardPage(parent)
        , kits_(kits)
        , result_(result)
    {
        setTitle(tr("选择构建套件"));
        setSubTitle(tr("下列套件可用于项目。选择要使用的套件和构建配置。"));

        auto* layout = new QVBoxLayout(this);
        auto* row = new QHBoxLayout;
        hideUnsuitable_ = new QCheckBox(tr("隐藏不适用的套件"), this);
        hideUnsuitable_->setObjectName(
            QStringLiteral("projectWizardHideUnsuitable"));
        // The toolbar only lists usable kits, so the wizard starts from the
        // same list instead of showing a wall of kits that cannot build.
        hideUnsuitable_->setChecked(true);
        selectAll_ = new QCheckBox(tr("全选套件"), this);
        selectAll_->setObjectName(QStringLiteral("projectWizardSelectAll"));
        filter_ = new QLineEdit(this);
        filter_->setObjectName(QStringLiteral("projectWizardKitFilter"));
        filter_->setPlaceholderText(tr("按名称筛选套件…"));
        row->addWidget(hideUnsuitable_);
        row->addWidget(selectAll_);
        row->addWidget(filter_, 1);
        layout->addLayout(row);

        tree_ = new QTreeWidget(this);
        tree_->setObjectName(QStringLiteral("projectWizardKitTree"));
        tree_->setColumnCount(2);
        tree_->setHeaderLabels({tr("套件 / 配置"), tr("构建目录 / 详情")});
        tree_->setRootIsDecorated(true);
        tree_->setAlternatingRowColors(true);
        tree_->header()->setStretchLastSection(true);
        tree_->header()->setMinimumSectionSize(180);
        tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        layout->addWidget(tree_, 1);

        connect(hideUnsuitable_, &QCheckBox::toggled, this,
                [this](bool) { applyFilter(); });
        connect(filter_, &QLineEdit::textChanged, this,
                [this](const QString&) { applyFilter(); });
        // One project means one kit and one configuration. The kit row is the
        // group (not directly checkable); a check lands on a single
        // configuration row and clears every other selection. "全选套件" is
        // kept only as a way to clear the selection or pick the first usable
        // kit — it never ticks every kit at once.
        connect(selectAll_, &QCheckBox::toggled, this, [this](bool checked) {
            QSignalBlocker blocker(tree_);
            selectFirstVisible();
            if (!checked) {
                clearAllChecks();
            }
            QSignalBlocker boxBlocker(selectAll_);
            selectAll_->setChecked(selectedOption().configuration != nullptr);
            syncResult();
        });
        connect(tree_, &QTreeWidget::itemChanged, this,
                [this](QTreeWidgetItem* item, int column) {
                    if (column != 0) {
                        return;
                    }
                    QSignalBlocker blocker(tree_);
                    if (item->parent() == nullptr) {
                        syncKitGroupCheck(item);
                    } else {
                        syncConfigurationCheck(item);
                    }
                    syncResult();
                });
    }

    void initializePage() override
    {
        {
            QSignalBlocker blocker(tree_);
            tree_->clear();
            for (const ProjectWizardKit& kit : *kits_) {
                auto* kitItem = new QTreeWidgetItem(tree_);
                kitItem->setText(0, kit.name.isEmpty() ? kit.id : kit.name);
                kitItem->setText(1, kit.detail);
                kitItem->setData(0, Qt::UserRole, kit.id);
                kitItem->setFlags(kitItem->flags() & ~Qt::ItemIsUserCheckable);
                kitItem->setCheckState(0, Qt::Unchecked);
                for (const QString& configuration : kit.configurations) {
                    auto* configItem = new QTreeWidgetItem(kitItem);
                    configItem->setText(0, configuration);
                    QString dirName = kit.buildDirNames.value(configuration);
                    if (dirName.isEmpty()) {
                        const bool isReleaseLike =
                            configuration.compare(QLatin1String("Release"),
                                                  Qt::CaseInsensitive) == 0
                            || configuration.compare(QLatin1String("RelWithDebInfo"),
                                                     Qt::CaseInsensitive) == 0
                            || configuration.compare(QLatin1String("MinSizeRel"),
                                                     Qt::CaseInsensitive) == 0;
                        dirName = isReleaseLike ? QStringLiteral("Release")
                                                : QStringLiteral("Debug");
                    }
                    const QString buildDir =
                        nativePath(QDir(QDir(result_->projectDirectory)
                                            .filePath(QStringLiteral("build")))
                                       .filePath(dirName));
                    configItem->setText(1, buildDir);
                    configItem->setToolTip(1, buildDir);
                    configItem->setData(0, Qt::UserRole, configuration);
                    configItem->setFlags(configItem->flags()
                                         | Qt::ItemIsUserCheckable);
                    configItem->setCheckState(0, Qt::Unchecked);
                }
                kitItem->setExpanded(true);
            }
            if (kits_->isEmpty()) {
                auto* empty = new QTreeWidgetItem(tree_);
                empty->setText(
                    0, tr("没有可用的构建套件。请在设置中配置工具链和套件。"));
                empty->setFlags(Qt::NoItemFlags);
            }
        }
        applyFilter();
        // Prefer the previous result, else the first usable kit, else the
        // first kit: a hidden kit must not become the default.
        const QString wanted = preferredKitId();
        {
            QSignalBlocker blocker(tree_);
            for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
                QTreeWidgetItem* kitItem = tree_->topLevelItem(i);
                if (kitItem->isHidden() || kitItem->childCount() == 0) {
                    continue;
                }
                if (!wanted.isEmpty()
                    && kitItem->data(0, Qt::UserRole).toString() != wanted) {
                    continue;
                }
                // First visible configuration of the bookmarked (or first)
                // visible kit.
                QTreeWidgetItem* firstConfig = nullptr;
                for (int j = 0; j < kitItem->childCount(); ++j) {
                    if (!kitItem->child(j)->isHidden()) {
                        firstConfig = kitItem->child(j);
                        break;
                    }
                }
                if (firstConfig == nullptr) {
                    continue;
                }
                firstConfig->setCheckState(0, Qt::Checked);
                kitItem->setCheckState(0, Qt::Checked);
                break;
            }
        }
        tree_->resizeColumnToContents(0);
        syncResult();
    }

    [[nodiscard]] bool isComplete() const override
    {
        if (kits_->isEmpty()) {
            return true;
        }
        return selectedOption().configuration != nullptr;
    }

    [[nodiscard]] int nextId() const override { return PageManagement; }

private:
    struct Selection {
        QString kitId;
        QTreeWidgetItem* configuration = nullptr;
    };

    /// The one selected configuration. A checked configuration row is the
    /// selection; its parent kit is only its group.
    [[nodiscard]] Selection selectedOption() const
    {
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            QTreeWidgetItem* kitItem = tree_->topLevelItem(i);
            for (int j = 0; j < kitItem->childCount(); ++j) {
                QTreeWidgetItem* configItem = kitItem->child(j);
                if (configItem->checkState(0) == Qt::Checked) {
                    return Selection{kitItem->data(0, Qt::UserRole).toString(),
                                     configItem};
                }
            }
        }
        return {};
    }

    [[nodiscard]] QString preferredKitId() const
    {
        // A kit the result already points at (a wizard reopened or a
        // programmatic pre-selection) wins; otherwise the first usable kit.
        // No usable kit at all means no default: selecting an unsuitable one
        // would make the toolbar silently ignore the wizard's choice.
        if (!result_->kitId.isEmpty()) {
            return result_->kitId;
        }
        for (const ProjectWizardKit& kit : *kits_) {
            if (kit.suitable) {
                return kit.id;
            }
        }
        return {};
    }

    void clearAllChecks()
    {
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            QTreeWidgetItem* kitItem = tree_->topLevelItem(i);
            kitItem->setCheckState(0, Qt::Unchecked);
            for (int j = 0; j < kitItem->childCount(); ++j) {
                kitItem->child(j)->setCheckState(0, Qt::Unchecked);
            }
        }
    }

    /// Clearing the selection or picking the first visible kit's first
    /// visible configuration. Checked means "the first usable kit", which is
    /// what the checkbox's label reads as a liquid action.
    void selectFirstVisible()
    {
        // Already one selection? Leave it alone — toggling "全选" on must
        // not move the user's choice.
        if (selectedOption().configuration != nullptr) {
            return;
        }
        clearAllChecks();
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            QTreeWidgetItem* kitItem = tree_->topLevelItem(i);
            if (kitItem->isHidden()) {
                continue;
            }
            for (int j = 0; j < kitItem->childCount(); ++j) {
                QTreeWidgetItem* configItem = kitItem->child(j);
                if (configItem->isHidden()) {
                    continue;
                }
                configItem->setCheckState(0, Qt::Checked);
                kitItem->setCheckState(0, Qt::Checked);
                return;
            }
        }
    }

    /// A kit header changed state: keep it in step with the configuration
    /// rows beneath it. A kit with a checked configuration is "checked"; a
    /// kit without one is not.
    void syncKitGroupCheck(QTreeWidgetItem* kitItem)
    {
        if (kitItem == nullptr) {
            return;
        }
        bool anyChecked = false;
        for (int j = 0; j < kitItem->childCount(); ++j) {
            if (kitItem->child(j)->checkState(0) == Qt::Checked) {
                anyChecked = true;
                break;
            }
        }
        kitItem->setCheckState(0, anyChecked ? Qt::Checked : Qt::Unchecked);
        if (!anyChecked) {
            for (int j = 0; j < kitItem->childCount(); ++j) {
                kitItem->child(j)->setCheckState(0, Qt::Unchecked);
            }
            return;
        }
        // Keep exactly one configuration checked, preferring the one that
        // is already checked.
        QTreeWidgetItem* chosen = nullptr;
        for (int j = 0; j < kitItem->childCount(); ++j) {
            if (kitItem->child(j)->checkState(0) == Qt::Checked) {
                chosen = kitItem->child(j);
                break;
            }
        }
        for (int j = 0; j < kitItem->childCount(); ++j) {
            kitItem->child(j)->setCheckState(
                0, kitItem->child(j) == chosen ? Qt::Checked : Qt::Unchecked);
        }
    }

    /// A configuration row changed state. Only one configuration may be
    /// checked at a time (within the kit and across kits), and the kit
    /// group follows it.
    void syncConfigurationCheck(QTreeWidgetItem* configItem)
    {
        if (configItem == nullptr || configItem->parent() == nullptr) {
            return;
        }
        QTreeWidgetItem* kitItem = configItem->parent();
        if (configItem->checkState(0) == Qt::Checked) {
            for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
                QTreeWidgetItem* other = tree_->topLevelItem(i);
                for (int j = 0; j < other->childCount(); ++j) {
                    if (other->child(j) != configItem) {
                        other->child(j)->setCheckState(0, Qt::Unchecked);
                    }
                }
                if (other != kitItem) {
                    other->setCheckState(0, Qt::Unchecked);
                }
            }
            kitItem->setCheckState(0, Qt::Checked);
        } else {
            bool anyChecked = false;
            for (int j = 0; j < kitItem->childCount(); ++j) {
                if (kitItem->child(j)->checkState(0) == Qt::Checked) {
                    anyChecked = true;
                    break;
                }
            }
            kitItem->setCheckState(0, anyChecked ? Qt::Checked : Qt::Unchecked);
        }
    }

    void applyFilter()
    {
        const QString text = filter_->text().trimmed();
        const bool hideUnsuitable = hideUnsuitable_->isChecked();
        bool selectionHidden = false;
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            QTreeWidgetItem* item = tree_->topLevelItem(i);
            const QString id = item->data(0, Qt::UserRole).toString();
            bool suitable = true;
            for (const ProjectWizardKit& kit : *kits_) {
                if (kit.id == id) {
                    suitable = kit.suitable;
                    break;
                }
            }
            const bool matches = text.isEmpty()
                                 || item->text(0).contains(text,
                                                           Qt::CaseInsensitive);
            item->setHidden(!matches || (hideUnsuitable && !suitable));
            for (int j = 0; j < item->childCount(); ++j) {
                if (item->child(j)->checkState(0) == Qt::Checked
                    && item->isHidden()) {
                    selectionHidden = true;
                }
            }
        }
        if (selectionHidden) {
            // A hidden configuration cannot stay selected: the next page must
            // not act on a choice the user can no longer see.
            QSignalBlocker blocker(tree_);
            clearAllChecks();
        }
        syncResult();
    }

    void syncResult()
    {
        const Selection choice = selectedOption();
        result_->kitId = choice.kitId;
        result_->configurations.clear();
        if (choice.configuration != nullptr) {
            result_->configurations.append(
                choice.configuration->data(0, Qt::UserRole).toString());
        }
        emit completeChanged();
    }

    const QVector<ProjectWizardKit>* kits_ = nullptr;
    ProjectWizardResult* result_ = nullptr;
    QCheckBox* hideUnsuitable_ = nullptr;
    QCheckBox* selectAll_ = nullptr;
    QLineEdit* filter_ = nullptr;
    QTreeWidget* tree_ = nullptr;
};

class ManagementPage final : public QWizardPage {
public:
    ManagementPage(const QVector<ProjectWizardTemplate>* templates,
                   ProjectWizardResult* result, const QString& currentProject,
                   QWidget* parent = nullptr)
        : QWizardPage(parent)
        , templates_(templates)
        , result_(result)
        , currentProject_(currentProject)
    {
        setTitle(tr("项目管理"));
        setSubTitle(tr("选择版本控制并检查将要创建的文件。"));

        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        subproject_ = new QComboBox(this);
        subproject_->setObjectName(QStringLiteral("projectWizardSubproject"));
        subproject_->addItem(tr("<无>"), QString());
        if (!currentProject_.isEmpty()) {
            subproject_->addItem(nativePath(currentProject_), currentProject_);
        }
        // Standalone is the default: registering into the open project must
        // be a deliberate choice, not what the dialog does when the field is
        // left alone.
        subproject_->setCurrentIndex(0);
        form->addRow(tr("作为子项目添加到项目中:"), subproject_);

        versionControl_ = new QComboBox(this);
        versionControl_->setObjectName(QStringLiteral("projectWizardVcs"));
        versionControl_->addItem(tr("<无>"), QString());
        versionControl_->addItem(tr("Git"), QStringLiteral("git"));
        form->addRow(tr("添加到版本控制系统(&V):"), versionControl_);

        layout->addLayout(form);
        layout->addWidget(new QLabel(tr("要添加的文件"), this));
        files_ = new QListWidget(this);
        files_->setObjectName(QStringLiteral("projectWizardFiles"));
        files_->setSelectionMode(QAbstractItemView::NoSelection);
        layout->addWidget(files_, 1);

        connect(versionControl_,
                QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    result_->initGit = versionControl_->currentData().toString()
                                       == QLatin1String("git");
                });
        // The subproject choice is the inverse of "create a standalone
        // project": picking the open project means the new directory is
        // registered into it after creation, so the result must say so or
        // the choice would be decoration again.
        connect(subproject_,
                QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    result_->subprojectRoot =
                        subproject_->currentData().toString();
                });
    }

    void initializePage() override
    {
        files_->clear();
        const ProjectWizardTemplate* item = currentTemplate();
        if (item == nullptr) {
            return;
        }
        for (const QString& file : item->files) {
            files_->addItem(file);
        }
        if (item->classWizard && result_->classWizard) {
            for (const QString& file :
                 {result_->headerFile, result_->sourceFile,
                  result_->generateForm ? result_->formFile : QString()}) {
                if (!file.isEmpty() && files_->findItems(file,
                                                         Qt::MatchExactly)
                                            .isEmpty()) {
                    files_->addItem(file);
                }
            }
            if (!result_->className.isEmpty()
                && files_->findItems(QStringLiteral("main.cpp"),
                                     Qt::MatchExactly)
                       .isEmpty()) {
                files_->addItem(QStringLiteral("main.cpp"));
            }
        }
        result_->initGit = versionControl_->currentData().toString()
                           == QLatin1String("git");
        result_->subprojectRoot = subproject_->currentData().toString();
    }

    [[nodiscard]] bool isComplete() const override { return true; }
    [[nodiscard]] int nextId() const override { return -1; }

private:
    [[nodiscard]] const ProjectWizardTemplate* currentTemplate() const
    {
        if (result_->templateIndex < 0
            || result_->templateIndex >= templates_->size()) {
            return nullptr;
        }
        return &templates_->at(result_->templateIndex);
    }

    const QVector<ProjectWizardTemplate>* templates_ = nullptr;
    ProjectWizardResult* result_ = nullptr;
    QString currentProject_;
    QComboBox* subproject_ = nullptr;
    QComboBox* versionControl_ = nullptr;
    QListWidget* files_ = nullptr;
};

}  // namespace

ProjectWizard::ProjectWizard(QVector<ProjectWizardTemplate> templates,
                             QVector<ProjectWizardKit> kits,
                             QString defaultLocation, QString currentProject,
                             QWidget* parent)
    : QWizard(parent)
    , templates_(std::move(templates))
    , kits_(std::move(kits))
    , currentProject_(std::move(currentProject))
{
    result_.templateIndex = templates_.isEmpty() ? -1 : 0;
    result_.sameDirectory = true;
    result_.generateForm = true;

    setWindowTitle(tr("新建项目"));
    setWizardStyle(QWizard::ModernStyle);
    setOption(QWizard::NoBackButtonOnStartPage);
    setOption(QWizard::HaveHelpButton, false);
    resize(1000, 760);
    setButtonText(QWizard::NextButton, tr("下一步(&N)"));
    setButtonText(QWizard::BackButton, tr("上一步(&B)"));
    setButtonText(QWizard::FinishButton, tr("完成(&F)"));
    setButtonText(QWizard::CancelButton, tr("取消"));

    setPage(PageTemplate, new TemplatePage(&templates_, &result_, this));
    setPage(PageProject,
            new ProjectPage(&templates_, &result_, defaultLocation, this));
    setPage(PageClass, new ClassPage(&templates_, &result_, this));
    setPage(PageKit, new KitPage(&kits_, &result_, this));
    setPage(PageManagement,
            new ManagementPage(&templates_, &result_, currentProject_, this));
    setStartId(PageTemplate);
}

ProjectWizardResult ProjectWizard::projectResult() const
{
    ProjectWizardResult out = result_;
    out.projectDirectory = projectDirectoryFor(out);
    return out;
}

}  // namespace LightCpp::App
