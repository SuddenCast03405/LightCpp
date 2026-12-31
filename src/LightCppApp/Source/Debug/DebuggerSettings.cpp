// DebuggerSettings — implementation. See the header for the contract.

#include "LightCpp/App/Debug/DebuggerSettings.hpp"

namespace LightCpp::App::Debug {

namespace {

/// Trimmed, non-empty entries of a one-item-per-line list, with duplicates
/// removed while keeping the user's order (a repeated symbol directory only
/// makes the debugger search it twice).
[[nodiscard]] QStringList cleanPaths(const QStringList& paths)
{
    QStringList out;
    for (QString path : paths) {
        path = path.trimmed();
        if (!path.isEmpty() && !out.contains(path)) {
            out.append(path);
        }
    }
    return out;
}

}  // namespace

QPair<QString, QString> splitEnvironmentAssignment(const QString& text)
{
    const QString line = text.trimmed();
    const qsizetype equals = line.indexOf(QLatin1Char('='));
    if (equals <= 0) {
        return {};
    }
    const QString name = line.left(equals).trimmed();
    if (name.isEmpty()) {
        return {};
    }
    return {name, line.mid(equals + 1).trimmed()};
}

QList<QPair<QString, QString>> parseEnvironment(const QStringList& assignments)
{
    QList<QPair<QString, QString>> out;
    for (const QString& assignment : assignments) {
        const QPair<QString, QString> entry =
            splitEnvironmentAssignment(assignment);
        if (!entry.first.isEmpty()) {
            out.append(entry);
        }
    }
    return out;
}

LightCpp::Workbench::Debug::SymbolSettings symbolSettingsFor(
    LightCpp::Workbench::Debug::Backend backend,
    const LightCpp::Settings::DebuggerBackendSettings& settings)
{
    LightCpp::Workbench::Debug::SymbolSettings out;
    out.symbolSearchPaths = cleanPaths(settings.symbolSearchPaths);
    // cdb's visualisers are natvis files, not a pretty-printer switch, so the
    // checkbox is stored but has nothing to drive there.
    out.prettyPrinting = backend != LightCpp::Workbench::Debug::Backend::Cdb
                         && settings.prettyPrinting;
    // The page does not expose the remaining switches (enum display, dynamic
    // type, source mappings, natvis) yet. Their defaults are the behaviour the
    // IDE already had, so leave them alone rather than turning them off.
    return out;
}

void applyDebuggerSettings(const LightCpp::Settings::DebuggerService& service,
                           DebuggerController& controller)
{
    const LightCpp::Settings::DebuggerBackendSettings* block =
        service.forBackend(controller.backendKey());
    if (block == nullptr) {
        controller.setExtraLaunchArguments({});
        controller.setEnvironment({});
        controller.setSymbolSettings({});
        return;
    }
    controller.setExtraLaunchArguments(block->extraArguments);
    controller.setEnvironment(parseEnvironment(block->environment));
    controller.setSymbolSettings(
        symbolSettingsFor(symbolBackend(controller.backend()), *block));
}

}  // namespace LightCpp::App::Debug
