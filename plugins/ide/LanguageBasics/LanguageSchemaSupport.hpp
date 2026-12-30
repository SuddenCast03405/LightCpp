// LanguageSchemaSupport — bind JSON/YAML files to a schema.
//
// Both language servers accept the same declaration VSCode uses:
//
//   json.schemas: [{ "fileMatch": ["*.json"], "url": "./schema.json" }]
//   yaml.schemas: { "./schema.json": ["*.yaml"] }
//
// Reading that file is the plugin's job because it is the only place that
// knows which language the document is. The host passes the result as the
// server's initialisation settings, so validation happens in the server (with
// proper ranges and quick fixes) rather than in a second validator here.
//
// Conventional locations are also checked — `<stem>.schema.json` next to the
// document and `schemas/<stem>.schema.json` in the project — because those
// are what repositories use when they have no .vscode directory at all.

#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugins::Basics {

struct SchemaBinding {
    /// Absolute path or URL of the schema. Empty when nothing was bound.
    QString schema;
    /// Where the binding came from: "settings", "sibling", "schemas".
    QString source;

    [[nodiscard]] bool isValid() const { return !schema.isEmpty(); }
};

/// The schema for `filePath` declared in `<projectRoot>/.vscode/settings.json`
/// or found next to the file. `languageId` is "json" or "yaml".
[[nodiscard]] SchemaBinding findSchema(const QString& filePath,
                                       const QString& projectRoot,
                                       const QString& languageId);

/// The settings object to hand the language server: `json.schemas` for JSON,
/// `yaml.schemas` for YAML. Empty when no binding exists.
[[nodiscard]] QJsonObject schemaSettings(const QString& filePath,
                                         const QString& projectRoot,
                                         const QString& languageId);

}  // namespace LightCpp::Plugins::Basics
