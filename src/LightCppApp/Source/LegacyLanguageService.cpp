#include "LightCpp/App/LegacyLanguageService.hpp"

#include "LightCpp/Plugin/PluginSettings.hpp"

#include <QJsonValue>

namespace LightCpp::App {

namespace {

namespace Semantics = LightCpp::Plugin::Semantics;

QString onOff(bool value)
{
    return value ? QStringLiteral("on") : QStringLiteral("off");
}

/// One `(parent, key)` pair: reads the boolean and, when it is really a bool,
/// stores the schema's on/off spelling.
void takeBool(const QJsonObject& parent, const char* key, const char* slot,
              QHash<QString, QString>* out)
{
    const QJsonValue value = parent.value(QLatin1String(key));
    if (value.isBool()) {
        out->insert(QString::fromLatin1(slot), onOff(value.toBool()));
    }
}

/// Same for a string setting; an empty string is still a value ("no explicit
/// style"), and the receiving field's default handles it the same way.
void takeString(const QJsonObject& parent, const char* key, const char* slot,
                QHash<QString, QString>* out)
{
    const QJsonValue value = parent.value(QLatin1String(key));
    if (value.isString()) {
        out->insert(QString::fromLatin1(slot), value.toString());
    }
}

}  // namespace

QHash<QString, QString> legacyLanguageServiceValues(
    const QJsonObject& preferences)
{
    QHash<QString, QString> out;
    const QJsonObject service =
        preferences.value(QStringLiteral("languageService")).toObject();
    if (service.isEmpty()) {
        return out;
    }

    const QJsonObject clangd = service.value(QStringLiteral("clangd")).toObject();
    takeBool(clangd, "enabledByDefault", Semantics::LanguageServerEnabled, &out);
    takeBool(clangd, "completion", Semantics::LanguageServerCompletion, &out);
    takeBool(clangd, "diagnostics", Semantics::LanguageServerDiagnostics, &out);
    takeBool(clangd, "indexing", Semantics::LanguageServerIndexing, &out);

    const QJsonObject completion =
        service.value(QStringLiteral("completion")).toObject();
    takeString(completion, "backend", Semantics::LanguageServerBackend, &out);
    // retryCount stays in preferences: how stubbornly the IDE retries is a
    // policy of the host, not a property of the C/C++ toolchain.

    const QJsonObject format =
        service.value(QStringLiteral("clangFormat")).toObject();
    takeBool(format, "enabled", Semantics::FormatterEnabled, &out);
    takeBool(format, "formatOnSave", Semantics::FormatterOnSave, &out);

    // Two old keys name the same thing: the style used when a file has no
    // .clang-format of its own. clangd's fallbackStyle is the more specific
    // one (it applies to the server), so it wins when both are set.
    takeString(format, "style", Semantics::FormatterStyle, &out);
    takeString(clangd, "fallbackStyle", Semantics::FormatterStyle, &out);
    return out;
}

QJsonObject withoutLegacyLanguageService(const QJsonObject& preferences,
                                         bool* changed)
{
    if (changed != nullptr) {
        *changed = false;
    }
    QJsonObject root = preferences;
    QJsonObject service =
        root.value(QStringLiteral("languageService")).toObject();
    if (service.isEmpty()) {
        return root;
    }

    const auto dropBlock = [&service](const char* name) {
        const QString key = QString::fromLatin1(name);
        if (!service.contains(key)) {
            return;
        }
        service.remove(key);
    };
    dropBlock("clangd");
    dropBlock("clangFormat");
    // "completion" also carries retryCount, which the host keeps: only the
    // backend key moves, so the block survives with that one field.
    QJsonObject completion =
        service.value(QStringLiteral("completion")).toObject();
    completion.remove(QStringLiteral("backend"));
    if (completion.isEmpty()) {
        service.remove(QStringLiteral("completion"));
    } else {
        service.insert(QStringLiteral("completion"), completion);
    }

    if (service.isEmpty()) {
        root.remove(QStringLiteral("languageService"));
    } else {
        root.insert(QStringLiteral("languageService"), service);
    }
    if (changed != nullptr) {
        // Comparing the documents is also what makes "already migrated" a
        // no-op: a second run removes nothing and reports nothing.
        *changed = root != preferences;
    }
    return root;
}

}  // namespace LightCpp::App
