// AttachDialog — implementation.

#include "LightCpp/App/AttachDialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace LightCpp::App {

AttachDialog::AttachDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Attach to Process or Core"));
    setObjectName(QStringLiteral("attachDialog"));

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    kind_ = new QComboBox(this);
    kind_->setObjectName(QStringLiteral("attachKind"));
    // The order matches the enum: Process, Core, Remote.
    kind_->addItem(tr("Running process"));
    kind_->addItem(tr("Core file / dump"));
    kind_->addItem(tr("Remote target"));
    form->addRow(tr("Attach to:"), kind_);

    targetLabel_ = new QLabel(tr("Process ID:"), this);
    target_ = new QLineEdit(this);
    target_->setObjectName(QStringLiteral("attachTarget"));
    auto* targetRow = new QHBoxLayout();
    targetRow->setContentsMargins(0, 0, 0, 0);
    targetRow->addWidget(target_, 1);
    browseTarget_ = new QPushButton(QStringLiteral("..."), this);
    browseTarget_->setObjectName(QStringLiteral("attachTargetBrowse"));
    browseTarget_->setFixedWidth(32);
    targetRow->addWidget(browseTarget_);
    form->addRow(targetLabel_, targetRow);

    executable_ = new QLineEdit(this);
    executable_->setObjectName(QStringLiteral("attachExecutable"));
    auto* exeRow = new QHBoxLayout();
    exeRow->setContentsMargins(0, 0, 0, 0);
    exeRow->addWidget(executable_, 1);
    browseExe_ = new QPushButton(QStringLiteral("..."), this);
    browseExe_->setObjectName(QStringLiteral("attachExecutableBrowse"));
    browseExe_->setFixedWidth(32);
    exeRow->addWidget(browseExe_);
    form->addRow(tr("Executable:"), exeRow);

    layout->addLayout(form);

    hint_ = new QLabel(this);
    hint_->setObjectName(QStringLiteral("attachHint"));
    hint_->setWordWrap(true);
    hint_->setTextFormat(Qt::PlainText);
    layout->addWidget(hint_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok
                                             | QDialogButtonBox::Cancel,
                                         this);
    ok_ = buttons->button(QDialogButtonBox::Ok);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(kind_, &QComboBox::currentIndexChanged, this,
            [this](int) { updateLabels(); });
    connect(target_, &QLineEdit::textChanged, this, [this](const QString&) {
        // The dialog is small enough that "cannot proceed" has to be visible
        // before the user presses OK, not after.
        updateLabels();
    });
    connect(browseTarget_, &QPushButton::clicked, this, [this] {
        // Only the core kind has anything to browse for; for the others the
        // button is hidden (see updateLabels).
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Select a core file"), QString(),
            tr("Core files (*.core core.* *.dmp *.mdmp);;All files (*)"));
        if (!path.isEmpty()) {
            target_->setText(path);
            // A core file's executable is almost always its sibling; filling
            // it in saves the second dialog the user would otherwise open.
            if (executable_->text().isEmpty()) {
                QFileInfo info(path);
                const QString candidate =
                    info.absoluteDir().filePath(info.fileName().section('.', 0, 0));
                if (QFileInfo::exists(candidate)) {
                    executable_->setText(candidate);
                }
            }
        }
    });
    connect(browseExe_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("Select the executable to read symbols from"));
        if (!path.isEmpty()) {
            executable_->setText(path);
        }
    });

    updateLabels();
}

AttachDialog::Kind AttachDialog::kind() const
{
    switch (kind_->currentIndex()) {
    case 1:
        return Kind::Core;
    case 2:
        return Kind::Remote;
    default:
        return Kind::Process;
    }
}

QString AttachDialog::target() const
{
    return target_->text().trimmed();
}

QString AttachDialog::executable() const
{
    return executable_->text().trimmed();
}

void AttachDialog::setExecutable(const QString& path)
{
    executable_->setText(path);
}

void AttachDialog::updateLabels()
{
    const Kind current = kind();
    switch (current) {
    case Kind::Process:
        targetLabel_->setText(tr("Process ID:"));
        target_->setPlaceholderText(tr("e.g. 1234"));
        browseTarget_->hide();
        executable_->setPlaceholderText(
            tr("optional — symbols for a nicer backtrace"));
        hint_->setText(tr("The program keeps running and is stopped where it "
                          "is. Its executable is read for symbol names."));
        break;
    case Kind::Core:
        targetLabel_->setText(tr("Core file:"));
        target_->setPlaceholderText(tr("path to the core / .dmp file"));
        browseTarget_->show();
        executable_->setPlaceholderText(
            tr("required — the binary that produced the core"));
        hint_->setText(tr("A post-mortem image: the program is not running, "
                          "it died. Frames resolve against the executable."));
        break;
    case Kind::Remote:
        targetLabel_->setText(tr("Connection:"));
        target_->setPlaceholderText(
            tr("host:port (gdbserver) or a device path"));
        browseTarget_->hide();
        executable_->setPlaceholderText(
            tr("required — the binary running on the target"));
        hint_->setText(tr("Connects to a debug stub such as gdbserver "
                          "already listening on the target."));
        break;
    }

    if (ok_ != nullptr) {
        // Process accepts a pid alone; the other two cannot do anything
        // without a target, and a core also needs the binary.
        bool ready = !target().isEmpty();
        if (current == Kind::Core || current == Kind::Remote) {
            ready = ready && !executable().isEmpty();
        }
        ok_->setEnabled(ready);
    }
}

}  // namespace LightCpp::App
