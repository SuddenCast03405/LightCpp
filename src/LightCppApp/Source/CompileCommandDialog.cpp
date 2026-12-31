// CompileCommandDialog — "what is the compiler actually told about this
// file?", answered from compile_commands.json rather than from the IDE's own
// settings.

#include "LightCpp/App/CompileCommandDialog.hpp"

#include <QClipboard>
#include <QDialogButtonBox>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

CompileCommandDialog::CompileCommandDialog(const QString& sourceFile,
                                           const QString& directory,
                                           const QString& command,
                                           QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Compile Command"));
    resize(900, 420);

    auto* layout = new QVBoxLayout(this);

    auto* header = new QLabel(this);
    header->setObjectName(QStringLiteral("compileCommand.file"));
    header->setTextInteractionFlags(Qt::TextSelectableByMouse);
    header->setWordWrap(true);
    header->setText(directory.trimmed().isEmpty()
                        ? sourceFile
                        : tr("%1\nWorking directory: %2")
                              .arg(sourceFile,
                                   QDir::toNativeSeparators(directory)));
    layout->addWidget(header);

    commandEdit_ = new QPlainTextEdit(this);
    commandEdit_->setObjectName(QStringLiteral("compileCommand.text"));
    commandEdit_->setReadOnly(true);
    commandEdit_->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    commandEdit_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    commandEdit_->setPlainText(command);
    layout->addWidget(commandEdit_, 1);

    auto* buttons = new QDialogButtonBox(this);
    auto* copyButton = buttons->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
    copyButton->setObjectName(QStringLiteral("compileCommand.copy"));
    connect(copyButton, &QPushButton::clicked, this, [this] {
        if (QClipboard* clipboard = QGuiApplication::clipboard()) {
            clipboard->setText(commandText());
        }
    });
    buttons->addButton(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

QString CompileCommandDialog::commandText() const
{
    return commandEdit_ == nullptr ? QString() : commandEdit_->toPlainText();
}
