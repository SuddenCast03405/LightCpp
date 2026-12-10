// LegacyLanguageServiceTests — the one-time move out of preferences.json.
//
// The mapping table is the part that rots silently: a renamed key in the old
// document would leave the user's setting behind, and a wrong bool spelling
// would make the plugin field fall back to its default without a word. These
// cases pin both halves.

#include "LightCpp/App/LegacyLanguageService.hpp"
#include "LightCpp/Plugin/PluginSettings.hpp"

#include <gtest/gtest.h>

#include <QJsonDocument>
#include <QJsonObject>

namespace {

namespace Semantics = LightCpp::Plugin::Semantics;

QJsonObject legacyPreferences()
{
    const QByteArray json = R"({
        "fonts": {"editor": {"family": "Mono", "size": 11}},
        "languageService": {
            "clangd": {
                "enabledByDefault": false,
                "completion": true,
                "diagnostics": false,
                "indexing": true,
                "fallbackStyle": "Google"
            },
            "completion": {"backend": "ccls", "retryCount": 5},
            "clangFormat": {
                "enabled": true,
                "formatOnSave": true,
                "style": "LLVM"
            }
        }
    })";
    return QJsonDocument::fromJson(json).object();
}

}  // namespace

TEST(LegacyLanguageService, EverySwitchIsCarriedToItsSlot)
{
    const QHash<QString, QString> values =
        LightCpp::App::legacyLanguageServiceValues(legacyPreferences());

    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::LanguageServerEnabled)),
              QStringLiteral("off"));
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::LanguageServerCompletion)),
              QStringLiteral("on"));
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::LanguageServerDiagnostics)),
              QStringLiteral("off"));
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::LanguageServerIndexing)),
              QStringLiteral("on"));
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::LanguageServerBackend)),
              QStringLiteral("ccls"));
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::FormatterEnabled)),
              QStringLiteral("on"));
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::FormatterOnSave)),
              QStringLiteral("on"));
    // clangd's fallbackStyle is the more specific of the two style keys.
    EXPECT_EQ(values.value(QString::fromLatin1(Semantics::FormatterStyle)),
              QStringLiteral("Google"));
}

TEST(LegacyLanguageService, BooleansUseTheSchemaSpellingNotJsonBooleans)
{
    // The plugin fields are "on"/"off" enums; writing `true` there would make
    // the page show the first option regardless of the stored value.
    const QHash<QString, QString> values =
        LightCpp::App::legacyLanguageServiceValues(legacyPreferences());
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        EXPECT_NE(it.value(), QStringLiteral("true")) << it.key().toStdString();
        EXPECT_NE(it.value(), QStringLiteral("false")) << it.key().toStdString();
    }
}

TEST(LegacyLanguageService, ADocumentWithoutTheBlockYieldsNothing)
{
    const QJsonObject prefs =
        QJsonDocument::fromJson(R"({"fonts": {}})").object();
    EXPECT_TRUE(LightCpp::App::legacyLanguageServiceValues(prefs).isEmpty());
}

TEST(LegacyLanguageService, OnlyTheMigratedKeysAreRemoved)
{
    bool changed = false;
    const QJsonObject cleaned =
        LightCpp::App::withoutLegacyLanguageService(legacyPreferences(), &changed);
    EXPECT_TRUE(changed);

    const QJsonObject service =
        cleaned.value(QStringLiteral("languageService")).toObject();
    EXPECT_FALSE(service.contains(QStringLiteral("clangd")));
    EXPECT_FALSE(service.contains(QStringLiteral("clangFormat")));

    // retryCount is host policy and stays behind — with its block.
    const QJsonObject completion =
        service.value(QStringLiteral("completion")).toObject();
    EXPECT_FALSE(completion.contains(QStringLiteral("backend")));
    EXPECT_EQ(completion.value(QStringLiteral("retryCount")).toInt(), 5);

    // Everything the IDE does not own is untouched.
    EXPECT_EQ(cleaned.value(QStringLiteral("fonts"))
                  .toObject()
                  .value(QStringLiteral("editor"))
                  .toObject()
                  .value(QStringLiteral("family"))
                  .toString(),
              QStringLiteral("Mono"));
}

TEST(LegacyLanguageService, AnEmptiedBlockDisappears)
{
    QJsonObject prefs;
    prefs.insert(QStringLiteral("languageService"),
                 QJsonObject{{QStringLiteral("clangFormat"),
                              QJsonObject{{QStringLiteral("enabled"), true}}}});
    bool changed = false;
    const QJsonObject cleaned =
        LightCpp::App::withoutLegacyLanguageService(prefs, &changed);
    EXPECT_TRUE(changed);
    EXPECT_FALSE(cleaned.contains(QStringLiteral("languageService")));
}

TEST(LegacyLanguageService, RunningTwiceIsANoOp)
{
    bool first = false;
    const QJsonObject once =
        LightCpp::App::withoutLegacyLanguageService(legacyPreferences(), &first);
    bool second = false;
    const QJsonObject twice =
        LightCpp::App::withoutLegacyLanguageService(once, &second);
    EXPECT_TRUE(first);
    EXPECT_FALSE(second) << "a second start must not rewrite the document";
    EXPECT_EQ(once, twice);
}
