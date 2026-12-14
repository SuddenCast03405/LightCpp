// Translation — QTranslator setup for the IDE and Qt's own strings.

#include "LightCpp/App/Translation.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace LightCpp::App::I18n {
namespace {

QTranslator* appTranslator = nullptr;
QTranslator* qtTranslator = nullptr;
QString currentId = QStringLiteral("system");

/// Directories that may hold the IDE's own .qm files, most specific first.
QStringList translationDirectories()
{
    QStringList dirs;
    dirs << QDir(QCoreApplication::applicationDirPath())
                .filePath(QStringLiteral("translations"));
    dirs << QDir(QCoreApplication::applicationDirPath())
                .filePath(QStringLiteral("../share/lightcpp/translations"));
    dirs << QStringLiteral(":/i18n");
    return dirs;
}

QString resolvedLocale(const QString& id)
{
    if (id.isEmpty() || id == QLatin1String("system")) {
        return QLocale::system().name();
    }
    return id;
}

bool loadFromDirectories(QTranslator* translator, const QString& prefix,
                         const QString& locale)
{
    for (const QString& dir : translationDirectories()) {
        if (translator->load(prefix + locale, dir)) {
            return true;
        }
    }
    return false;
}

}  // namespace

QList<Language> languages()
{
    return {
        {QStringLiteral("system"), QCoreApplication::translate("I18n", "Follow system language")},
        {QStringLiteral("en"), QStringLiteral("English")},
        {QStringLiteral("zh_CN"), QStringLiteral("简体中文")},
    };
}

QString current()
{
    return currentId;
}

QString install(const QString& id)
{
    QCoreApplication* app = QCoreApplication::instance();
    if (app == nullptr) {
        currentId = id;
        return currentId;
    }
    // Drop any previous translators first: two installed translators would
    // both answer, and the first one wins silently.
    if (appTranslator != nullptr) {
        app->removeTranslator(appTranslator);
        delete appTranslator;
        appTranslator = nullptr;
    }
    if (qtTranslator != nullptr) {
        app->removeTranslator(qtTranslator);
        delete qtTranslator;
        qtTranslator = nullptr;
    }
    currentId = id.isEmpty() ? QStringLiteral("system") : id;
    if (currentId == QLatin1String("system")
        || currentId == QLatin1String("en")) {
        return currentId;
    }

    const QString locale = resolvedLocale(currentId);
    appTranslator = new QTranslator(app);
    if (loadFromDirectories(appTranslator, QStringLiteral("lightcpp_"),
                            locale)) {
        app->installTranslator(appTranslator);
    } else {
        delete appTranslator;
        appTranslator = nullptr;
    }

    // Qt's own strings (standard dialogs, context menus) live in the Qt
    // installation; the IDE only asks for them.
    qtTranslator = new QTranslator(app);
    const QString qtDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (qtTranslator->load(QStringLiteral("qtbase_") + locale, qtDir)
        || qtTranslator->load(QStringLiteral("qt_") + locale, qtDir)) {
        app->installTranslator(qtTranslator);
    } else {
        delete qtTranslator;
        qtTranslator = nullptr;
    }
    return currentId;
}

QString configuredId()
{
    return currentId;
}

}  // namespace LightCpp::App::I18n
