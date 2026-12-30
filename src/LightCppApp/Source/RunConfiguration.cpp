#include "LightCpp/App/RunConfiguration.hpp"

#include "LightCpp/Settings/SettingsStore.hpp"

#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QVBoxLayout>

namespace LightCpp::App {
namespace {

QStringList nonEmptyLines(const QString& text)
{
    QStringList lines;
    const QStringList raw = text.split(QLatin1Char('\n'));
    for (const QString& line : raw) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            lines.append(trimmed);
        }
    }
    return lines;
}

QString projectKey(const QString& projectPath)
{
    if (projectPath.trimmed().isEmpty()) {
        return {};
    }
    return QDir::cleanPath(QFileInfo(projectPath).absoluteFilePath());
}

}  // namespace

QString RunConfigurationStore::defaultStorePath()
{
    return QDir(LightCpp::Settings::SettingsStore::baseConfigDirectory())
        .filePath(QStringLiteral("run-config.json"));
}

QHash<QString, ProjectRunConfiguration>
RunConfigurationStore::loadFromFile(const QString& path)
{
    QHash<QString, ProjectRunConfiguration> configs;
    if (path.isEmpty()) {
        return configs;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return configs;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return configs;
    }
    const QJsonObject projects =
        doc.object().value(QStringLiteral("projects")).toObject();
    for (auto it = projects.begin(); it != projects.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        ProjectRunConfiguration config;
        for (const QJsonValue& value :
             entry.value(QStringLiteral("arguments")).toArray()) {
            const QString arg = value.toString();
            if (!arg.isEmpty()) {
                config.arguments.append(arg);
            }
        }
        config.workingDirectory =
            entry.value(QStringLiteral("workingDirectory")).toString();
        for (const QJsonValue& value :
             entry.value(QStringLiteral("environment")).toArray()) {
            const QString line = value.toString();
            if (line.contains(QLatin1Char('='))) {
                config.environment.append(line);
            }
        }
        if (!config.isEmpty()) {
            configs.insert(it.key(), config);
        }
    }
    return configs;
}

bool RunConfigurationStore::saveToFile(
    const QString& path, const QHash<QString, ProjectRunConfiguration>& configs,
    QString* error)
{
    if (path.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("No run configuration file path.");
        }
        return false;
    }
    QJsonObject projects;
    for (auto it = configs.constBegin(); it != configs.constEnd(); ++it) {
        if (it.value().isEmpty()) {
            continue;
        }
        QJsonObject entry;
        QJsonArray args;
        for (const QString& arg : it.value().arguments) {
            args.append(arg);
        }
        entry.insert(QStringLiteral("arguments"), args);
        entry.insert(QStringLiteral("workingDirectory"),
                     it.value().workingDirectory);
        QJsonArray env;
        for (const QString& line : it.value().environment) {
            env.append(line);
        }
        entry.insert(QStringLiteral("environment"), env);
        projects.insert(it.key(), entry);
    }
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("projects"), projects);

    const QDir dir = QFileInfo(path).absoluteDir();
    if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot create %1.").arg(dir.absolutePath());
        }
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot write %1: %2")
                         .arg(QDir::toNativeSeparators(path),
                              file.errorString());
        }
        return false;
    }
    const QByteArray json =
        QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(json) != json.size() || !file.commit()) {
        if (error != nullptr) {
            *error = QStringLiteral("Cannot write %1: %2")
                         .arg(QDir::toNativeSeparators(path),
                              file.errorString());
        }
        return false;
    }
    return true;
}

ProjectRunConfiguration
RunConfigurationStore::loadForProject(const QString& projectPath,
                                      const QString& storePath)
{
    const QString key = projectKey(projectPath);
    if (key.isEmpty()) {
        return {};
    }
    const QString path = storePath.isEmpty() ? defaultStorePath() : storePath;
    return loadFromFile(path).value(key);
}

bool RunConfigurationStore::saveForProject(const QString& projectPath,
                                           const ProjectRunConfiguration& config,
                                           QString* error,
                                           const QString& storePath)
{
    const QString key = projectKey(projectPath);
    if (key.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("No project is open.");
        }
        return false;
    }
    const QString path = storePath.isEmpty() ? defaultStorePath() : storePath;
    QHash<QString, ProjectRunConfiguration> configs = loadFromFile(path);
    if (config.isEmpty()) {
        configs.remove(key);
    } else {
        configs.insert(key, config);
    }
    return saveToFile(path, configs, error);
}

RunConfigurationDialog::RunConfigurationDialog(
    const ProjectRunConfiguration& initial, const QString& projectRoot,
    QWidget* parent)
    : QDialog(parent), projectRoot_(projectRoot)
{
    setWindowTitle(tr("Run Configuration"));
    setObjectName(QStringLiteral("runConfigurationDialog"));
    resize(480, 420);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();

    argumentsEdit_ = new QPlainTextEdit(this);
    argumentsEdit_->setObjectName(QStringLiteral("runConfigArguments"));
    argumentsEdit_->setPlaceholderText(
        tr("One argument per line; leave empty to use the project default."));
    argumentsEdit_->setPlainText(initial.arguments.join(QLatin1Char('\n')));
    argumentsEdit_->setFixedHeight(90);
    form->addRow(tr("Program &arguments:"), argumentsEdit_);

    auto* dirRow = new QWidget(this);
    auto* dirLayout = new QHBoxLayout(dirRow);
    dirLayout->setContentsMargins(0, 0, 0, 0);
    workingDirectoryEdit_ = new QLineEdit(dirRow);
    workingDirectoryEdit_->setObjectName(QStringLiteral("runConfigWorkingDirectory"));
    workingDirectoryEdit_->setPlaceholderText(
        tr("Empty = the project directory"));
    workingDirectoryEdit_->setText(initial.workingDirectory);
    auto* browse = new QPushButton(tr("&Browse..."), dirRow);
    browse->setObjectName(QStringLiteral("runConfigBrowseWorkingDirectory"));
    connect(browse, &QPushButton::clicked, this, [this] {
        QString start = projectRoot_;
        const QString typed = workingDirectoryEdit_->text().trimmed();
        if (!typed.isEmpty()) {
            start = QFileInfo(typed).isAbsolute()
                        ? typed
                        : QDir(projectRoot_).absoluteFilePath(typed);
        }
        const QString chosen = QFileDialog::getExistingDirectory(
            this, tr("Working Directory"), start);
        if (!chosen.isEmpty()) {
            workingDirectoryEdit_->setText(QDir::toNativeSeparators(chosen));
        }
    });
    dirLayout->addWidget(workingDirectoryEdit_, 1);
    dirLayout->addWidget(browse);
    form->addRow(tr("&Working directory:"), dirRow);

    environmentEdit_ = new QPlainTextEdit(this);
    environmentEdit_->setObjectName(QStringLiteral("runConfigEnvironment"));
    environmentEdit_->setPlaceholderText(
        tr("One NAME=value per line; empty lines and lines without '=' are ignored."));
    environmentEdit_->setPlainText(initial.environment.join(QLatin1Char('\n')));
    environmentEdit_->setFixedHeight(110);
    form->addRow(tr("&Environment variables:"), environmentEdit_);
    layout->addLayout(form);

    auto* hint = new QLabel(
        tr("These settings apply when the project is run from the IDE. "
           "Relative working directories resolve against the project folder."),
        this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

ProjectRunConfiguration RunConfigurationDialog::configuration() const
{
    ProjectRunConfiguration config;
    config.arguments = nonEmptyLines(argumentsEdit_->toPlainText());
    config.workingDirectory = workingDirectoryEdit_->text().trimmed();
    for (const QString& line : nonEmptyLines(environmentEdit_->toPlainText())) {
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (eq > 0 && !line.left(eq).trimmed().isEmpty()) {
            config.environment.append(line);
        }
    }
    return config;
}

}  // namespace LightCpp::App
