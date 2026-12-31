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
#include <QPainter>
#include <QResizeEvent>
#include <QShortcut>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStandardPaths>
#include <QStyle>
#include <QStyledItemDelegate>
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

/// Item data roles for the template list. DisplayRole carries the name (so
/// accessible clients read it straight from the row); description and tags
/// live in custom roles and are painted by TemplateRowDelegate.
constexpr int kTemplateDescriptionRole = Qt::UserRole + 1;
constexpr int kTemplateTagsRole = Qt::UserRole + 2;

/// Paints one template row: icon, bold title, wrapped description and an
/// optional tags badge. Painting instead of setItemWidget keeps the text in
/// the item itself — an item widget puts the text in child QLabels that the
/// list's accessible interface (and therefore AT-SPI) does not expose.
class TemplateRowDelegate final : public QStyledItemDelegate {
public:
    explicit TemplateRowDelegate(QObject* parent = nullptr)
        : QStyledItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const QPalette palette = option.palette;
        const bool selected = (option.state & QStyle::State_Selected) != 0;
        const bool hovered = (option.state & QStyle::State_MouseOver) != 0;
        const QColor base = palette.color(QPalette::Base);
        const bool lightBase = base.lightness() > 128;
        if (selected) {
            painter->fillRect(option.rect,
                              lightBase ? QColor(0xdb, 0xe8, 0xf7)
                                        : palette.color(QPalette::Highlight));
        } else if (hovered) {
            painter->fillRect(option.rect,
                              lightBase ? QColor(0xef, 0xf4, 0xfb)
                                        : palette.color(QPalette::Highlight)
                                              .lighter(150));
        }

        painter->translate(option.rect.topLeft());
        const RowLayout row = layoutFor(option, index);
        if (!row.icon.isNull()) {
            const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
            icon.paint(painter, row.icon);
        }

        // On a light base the selection is painted as a pale blue wash, so
        // the text stays the dark normal colour; the platform's highlighted
        // text colour is only for the dark/themed highlight fill.
        const bool highlightedFill = selected && !lightBase;
        const QColor text = highlightedFill
                                ? palette.color(QPalette::HighlightedText)
                                : palette.color(QPalette::Text);
        const QColor dim = lightBase ? QColor(0x5a, 0x62, 0x70)
                                     : QColor(text.red(), text.green(),
                                              text.blue(), 180);

        QFont titleFont = option.font;
        titleFont.setBold(true);
        painter->setFont(titleFont);
        painter->setPen(text);
        painter->drawText(
            row.title, Qt::AlignLeft | Qt::AlignVCenter,
            QFontMetrics(titleFont).elidedText(
                index.data(Qt::DisplayRole).toString(), Qt::ElideRight,
                row.title.width()));

        const QString description = index.data(kTemplateDescriptionRole).toString();
        if (!description.isEmpty()) {
            painter->setFont(option.font);
            painter->setPen(dim);
            painter->drawText(row.description, Qt::TextWordWrap, description);
        }

        const QString tags = index.data(kTemplateTagsRole).toString();
        if (!tags.isEmpty()) {
            const QColor bg = lightBase ? QColor(0xed, 0xf3, 0xfb)
                                        : palette.color(QPalette::Mid);
            const QColor border = lightBase ? QColor(0xd4, 0xe2, 0xf5)
                                            : palette.color(QPalette::Mid)
                                                  .lighter(140);
            const QColor fg = lightBase ? QColor(0x2d, 0x5c, 0x9e) : text;
            painter->setPen(QPen(border, 1));
            painter->setBrush(bg);
            painter->drawRoundedRect(QRectF(row.tags).adjusted(0.5, 0.5, -0.5, -0.5),
                                     6, 6);
            painter->setPen(fg);
            painter->drawText(row.tags, Qt::AlignCenter, tags);
        }
        painter->restore();
    }

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option,
                                 const QModelIndex& index) const override
    {
        return QSize(0, layoutFor(option, index).height);
    }

private:
    struct RowLayout {
        QRect icon;
        QRect title;
        QRect description;
        QRect tags;
        int height = 0;
    };

    /// Row geometry from the option's width: the row's width is the view's,
    /// so the wrapped description's height depends on it.
    [[nodiscard]] static RowLayout layoutFor(const QStyleOptionViewItem& option,
                                             const QModelIndex& index)
    {
        RowLayout out;
        const int width = option.rect.width() > 0 ? option.rect.width() : 420;
        int x = 8;
        const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
        if (!icon.isNull()) {
            const int side = option.decorationSize.isValid()
                                 ? qMax(16, option.decorationSize.width())
                                 : 24;
            out.icon = QRect(x, 8, side, side);
            x += side + 10;
        }
        const int textWidth = qMax(80, width - x - 8);
        QFont titleFont = option.font;
        titleFont.setBold(true);
        const QFontMetrics titleMetrics(titleFont);
        int y = 8;
        out.title = QRect(x, y, textWidth, titleMetrics.height());
        y += titleMetrics.height() + 2;

        const QString description = index.data(kTemplateDescriptionRole).toString();
        if (!description.isEmpty()) {
            const QFontMetrics metrics(option.font);
            const QRect needed = metrics.boundingRect(
                QRect(0, 0, textWidth, 4000), Qt::TextWordWrap, description);
            out.description = QRect(x, y, textWidth, needed.height());
            y += needed.height() + 4;
        }
        const QString tags = index.data(kTemplateTagsRole).toString();
        if (!tags.isEmpty()) {
            const QFontMetrics metrics(option.font);
            const int tagWidth =
                qMin(textWidth, metrics.horizontalAdvance(tags) + 14);
            out.tags = QRect(x, y, tagWidth, metrics.height() + 4);
            y += out.tags.height();
        }
        out.height = y + 8;
        return out;
    }
};

class TemplatePage final : public QWizardPage {
public:
    TemplatePage(const QVector<ProjectWizardTemplate>* templates,
                 ProjectWizardResult* result, QWidget* parent = nullptr)
        : QWizardPage(parent)
        , templates_(templates)
        , result_(result)
    {
        setTitle(tr("Choose a template"));
        setSubTitle(tr("Choose the project type to create. The list comes "
                       "from the loaded language plugins."));

        auto* layout = new QVBoxLayout(this);

        auto* searchRow = new QHBoxLayout;
        search_ = new QLineEdit(this);
        search_->setObjectName(QStringLiteral("projectTemplateSearch"));
        search_->setPlaceholderText(tr("Search templates (Alt+S)"));
        search_->setClearButtonEnabled(true);
        clear_ = new QPushButton(tr("Clear all (C)"), this);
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
        list_->setStyleSheet(
            QStringLiteral("QListWidget { border: 1px solid #c9ced6; }"));
        // One delegate paints the whole row so the item keeps its own text
        // (see TemplateRowDelegate).
        list_->setItemDelegate(new TemplateRowDelegate(list_));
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

        language_->addItem(tr("All languages"), QString());
        for (const QString& language : languages) {
            language_->addItem(language, language);
        }
        platform_->addItem(tr("All platforms"), QString());
        for (const QString& platform : platforms) {
            platform_->addItem(platform, platform);
        }
        const int hostIndex = platform_->findData(hostPlatform());
        if (hostIndex >= 0) {
            platform_->setCurrentIndex(hostIndex);
        }
        type_->addItem(tr("All project types"), QString());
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
            // The text lives on the item itself (DisplayRole + accessible
            // roles), not in an item widget: that is what lets AT-SPI and
            // every other accessible client read the row.
            auto* row = new QListWidgetItem(list_);
            row->setData(Qt::UserRole, i);
            row->setText(item.name);
            row->setData(Qt::AccessibleTextRole, item.name);
            row->setData(Qt::AccessibleDescriptionRole, item.description);
            row->setData(kTemplateDescriptionRole, item.description);
            row->setData(kTemplateTagsRole,
                         item.tags.isEmpty() ? QString() : tagText(item.tags));
            row->setIcon(templateIcon(this, item.icon));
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
        // Row heights depend on the viewport width because the description
        // wraps; asking the view to re-layout re-queries the delegate's
        // sizeHint() with the current width.
        list_->doItemsLayout();
        list_->viewport()->update();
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
        setTitle(tr("Configure the new project"));
        setSubTitle(tr("Specify the project name, location and solution name."));

        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        name_ = new QLineEdit(this);
        name_->setObjectName(QStringLiteral("projectWizardName"));
        form->addRow(tr("Project name (&J)"), name_);

        auto* locationRow = new QHBoxLayout;
        location_ = new QLineEdit(this);
        location_->setObjectName(QStringLiteral("projectWizardLocation"));
        auto* browse = new QPushButton(tr("..."), this);
        locationRow->addWidget(location_, 1);
        locationRow->addWidget(browse, 0);
        form->addRow(tr("Location (&L)"), locationRow);

        solution_ = new QLineEdit(this);
        solution_->setObjectName(QStringLiteral("projectWizardSolution"));
        form->addRow(tr("Solution name (&M)"), solution_);

        sameDirectory_ = new QCheckBox(
            tr("Place the solution and project in the same directory (&D)"), this);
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
                this, tr("Choose project location"), location_->text());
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
                this, tr("Invalid name"),
                tr("Project and solution names cannot be empty or contain "
                   "path separators."));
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
                       this, tr("Directory is not empty"),
                       tr("Directory %1 already exists and is not empty. "
                          "Continue and create the project there?")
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
                tr("The project will be created in %1.")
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
        setTitle(tr("Class information"));
        setSubTitle(tr("Choose the class to generate skeleton source files for."));

        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        className_ = new QLineEdit(this);
        className_->setObjectName(QStringLiteral("projectWizardClassName"));
        form->addRow(tr("Class name:"), className_);

        baseClass_ = new QComboBox(this);
        baseClass_->setObjectName(QStringLiteral("projectWizardBaseClass"));
        form->addRow(tr("Base class:"), baseClass_);

        header_ = new QLineEdit(this);
        header_->setObjectName(QStringLiteral("projectWizardHeader"));
        form->addRow(tr("Header file:"), header_);

        source_ = new QLineEdit(this);
        source_->setObjectName(QStringLiteral("projectWizardSource"));
        form->addRow(tr("Source file:"), source_);

        generateForm_ = new QCheckBox(tr("Generate form"), this);
        generateForm_->setChecked(true);
        form->addRow(QString(), generateForm_);

        formFile_ = new QLineEdit(this);
        formFile_->setObjectName(QStringLiteral("projectWizardForm"));
        form->addRow(tr("Form file:"), formFile_);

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
        setTitle(tr("Choose build kits"));
        setSubTitle(tr("These kits are available for the project. Select the "
                       "kits and build configurations to use."));

        auto* layout = new QVBoxLayout(this);
        auto* row = new QHBoxLayout;
        hideUnsuitable_ = new QCheckBox(tr("Hide unsuitable kits"), this);
        hideUnsuitable_->setObjectName(
            QStringLiteral("projectWizardHideUnsuitable"));
        // The toolbar only lists usable kits, so the wizard starts from the
        // same list instead of showing a wall of kits that cannot build.
        hideUnsuitable_->setChecked(true);
        selectAll_ = new QCheckBox(tr("Select first suitable kit"), this);
        selectAll_->setObjectName(QStringLiteral("projectWizardSelectAll"));
        filter_ = new QLineEdit(this);
        filter_->setObjectName(QStringLiteral("projectWizardKitFilter"));
        filter_->setPlaceholderText(tr("Filter kits by name…"));
        row->addWidget(hideUnsuitable_);
        row->addWidget(selectAll_);
        row->addWidget(filter_, 1);
        layout->addLayout(row);

        tree_ = new QTreeWidget(this);
        tree_->setObjectName(QStringLiteral("projectWizardKitTree"));
        tree_->setColumnCount(2);
        tree_->setHeaderLabels({tr("Kit / configuration"),
                                tr("Build directory / details")});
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
        // configuration row and clears every other selection. The checkbox
        // picks the first usable kit's first configuration, or clears the
        // selection when unchecked — it never ticks every kit at once, so its
        // label names exactly what it does.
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
                    0, tr("No build kits are available. Configure "
                          "toolchains and kits in Settings."));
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
        setTitle(tr("Project management"));
        setSubTitle(tr("Choose version control and review the files that "
                       "will be created."));

        auto* layout = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        subproject_ = new QComboBox(this);
        subproject_->setObjectName(QStringLiteral("projectWizardSubproject"));
        subproject_->addItem(tr("<None>"), QString());
        if (!currentProject_.isEmpty()) {
            subproject_->addItem(nativePath(currentProject_), currentProject_);
        }
        // Standalone is the default: registering into the open project must
        // be a deliberate choice, not what the dialog does when the field is
        // left alone.
        subproject_->setCurrentIndex(0);
        form->addRow(tr("Add as a subproject to:"), subproject_);

        versionControl_ = new QComboBox(this);
        versionControl_->setObjectName(QStringLiteral("projectWizardVcs"));
        versionControl_->addItem(tr("<None>"), QString());
        versionControl_->addItem(tr("Git"), QStringLiteral("git"));
        form->addRow(tr("Add to version control (&V):"), versionControl_);

        layout->addLayout(form);
        layout->addWidget(new QLabel(tr("Files to add"), this));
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

    setWindowTitle(tr("New Project"));
    setWizardStyle(QWizard::ModernStyle);
    setOption(QWizard::NoBackButtonOnStartPage);
    setOption(QWizard::HaveHelpButton, false);
    resize(1000, 760);
    setButtonText(QWizard::NextButton, tr("Next (&N)"));
    setButtonText(QWizard::BackButton, tr("Back (&B)"));
    setButtonText(QWizard::FinishButton, tr("Finish (&F)"));
    setButtonText(QWizard::CancelButton, tr("Cancel"));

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
