// DebugSymbols — implementation. See the header for why each command exists.

#include "LightCpp/Workbench/DebugSymbols.hpp"

#include <QHash>
#include <QSet>

#include <algorithm>

namespace LightCpp::Workbench::Debug {

QString backendName(Backend backend)
{
    switch (backend) {
    case Backend::Gdb:  return QStringLiteral("gdb");
    case Backend::Lldb: return QStringLiteral("lldb");
    case Backend::Cdb:  return QStringLiteral("cdb");
    case Backend::Unknown: break;
    }
    return QStringLiteral("unknown");
}

Backend backendFromName(const QString& name)
{
    const QString lower = name.trimmed().toLower();
    if (lower == QLatin1String("gdb") || lower == QLatin1String("gdb-mi")) {
        return Backend::Gdb;
    }
    if (lower == QLatin1String("lldb")) {
        return Backend::Lldb;
    }
    if (lower == QLatin1String("cdb") || lower == QLatin1String("windbg")
        || lower == QLatin1String("msvc")) {
        return Backend::Cdb;
    }
    return Backend::Unknown;
}

QString quoteArgument(const QString& argument)
{
    if (argument.isEmpty()) {
        return QStringLiteral("\"\"");
    }
    const bool needsQuotes = argument.contains(QLatin1Char(' '))
                             || argument.contains(QLatin1Char('\t'))
                             || argument.contains(QLatin1Char('"'));
    if (!needsQuotes) {
        return argument;
    }
    QString escaped = argument;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString substitutePathCommand(const PathMapping& mapping)
{
    return QStringLiteral("set substitute-path %1 %2")
        .arg(quoteArgument(mapping.from), quoteArgument(mapping.to));
}

QStringList prettyPrintCommands(Backend backend, bool enabled)
{
    switch (backend) {
    case Backend::Gdb:
        // MI, not console: `-enable-pretty-printing` is a GDB/MI command and
        // is answered with ^done, whereas `enable-pretty-printing` (console)
        // is not understood by the MI interpreter at all.
        return {QStringLiteral("-enable-pretty-printing")};
    case Backend::Lldb:
        // lldb's synthetic children (the vector/summary providers) are on by
        // default; the setting that turns them off is per-target.
        return {QStringLiteral("settings set target.enable-synthetic-value %1")
                    .arg(enabled ? QStringLiteral("true") : QStringLiteral("false"))};
    case Backend::Cdb:
    case Backend::Unknown:
        break;
    }
    return {};
}

QStringList enumDisplayCommands(Backend backend, bool enabled)
{
    switch (backend) {
    case Backend::Gdb:
        // gdb has no `set print enum`: 16.3 answers it with
        // ^error,msg="Undefined set print command: \"enum on\"", and no
        // release before it had the option either. What gdb does have is the
        // pretty formatter for structures, which is the same switch the
        // display side needs; enumerators themselves are printed by name
        // whenever the type is known, so nothing else has to be asked for.
        return {QStringLiteral("set print pretty %1")
                    .arg(enabled ? QStringLiteral("on") : QStringLiteral("off"))};
    case Backend::Lldb:
        return {QStringLiteral("settings set target.enable-synthetic-value %1")
                    .arg(enabled ? QStringLiteral("true") : QStringLiteral("false"))};
    case Backend::Cdb:
        // cdb prints enumerators by name through natvis; there is no switch
        // that suppresses it, so nothing is sent rather than something wrong.
        break;
    case Backend::Unknown:
        break;
    }
    return {};
}

QStringList dynamicTypeCommands(Backend backend, bool enabled)
{
    switch (backend) {
    case Backend::Gdb:
        return {QStringLiteral("set print object %1")
                    .arg(enabled ? QStringLiteral("on") : QStringLiteral("off"))};
    case Backend::Lldb:
        return {QStringLiteral("settings set target.prefer-dynamic-value %1")
                    .arg(enabled ? QStringLiteral("run-target")
                                 : QStringLiteral("no-dynamic-values"))};
    case Backend::Cdb:
    case Backend::Unknown:
        break;
    }
    return {};
}

QStringList sourceMappingCommands(Backend backend,
                                  const QList<PathMapping>& mappings)
{
    QList<PathMapping> valid;
    for (const PathMapping& mapping : mappings) {
        if (!mapping.isValid()) {
            continue;
        }
        if (valid.size() >= SymbolSettings::kMaxMappings) {
            break;
        }
        valid.append(mapping);
    }
    if (valid.isEmpty()) {
        return {};
    }
    switch (backend) {
    case Backend::Gdb: {
        // One rule per command: gdb appends each substitute-path rule to its
        // list (a repeated FROM replaces its own target, which is what a
        // settings file means by listing it twice).
        QStringList commands;
        for (const PathMapping& mapping : valid) {
            commands.append(substitutePathCommand(mapping));
        }
        return commands;
    }
    case Backend::Lldb: {
        // One command for *all* the rules: `settings set target.source-map`
        // replaces the whole map, so a second call drops the first pair
        // (measured on lldb 19.1.7: two calls leave only the second). lldb
        // takes repeated FROM TO pairs and keeps them as an ordered list.
        QStringList arguments;
        for (const PathMapping& mapping : valid) {
            arguments.append(quoteArgument(mapping.from));
            arguments.append(quoteArgument(mapping.to));
        }
        return {QStringLiteral("settings set target.source-map %1")
                    .arg(arguments.join(QLatin1Char(' ')))};
    }
    case Backend::Cdb: {
        // cdb's .srcpath takes a single search path, not a mapping; the
        // destination is what matters, and the debugger finds the file under
        // it by name.
        QStringList commands;
        for (const PathMapping& mapping : valid) {
            commands.append(QStringLiteral(".srcpath+ %1")
                                .arg(quoteArgument(mapping.to)));
        }
        return commands;
    }
    case Backend::Unknown:
        break;
    }
    return {};
}

QStringList symbolPathCommands(Backend backend, const QStringList& paths)
{
    QStringList valid;
    for (const QString& path : paths) {
        if (!path.trimmed().isEmpty()) {
            valid.append(path);
        }
        if (valid.size() >= SymbolSettings::kMaxPaths) {
            break;
        }
    }
    if (valid.isEmpty()) {
        return {};
    }
    switch (backend) {
    case Backend::Gdb: {
        // gdb separates its search path with the platform's own separator:
        // ':' everywhere except Windows, where ';' is required because a
        // drive letter already contains a colon.
#ifdef Q_OS_WIN
        const QString separator = QStringLiteral(";");
#else
        const QString separator = QStringLiteral(":");
#endif
        return {
            QStringLiteral("set debug-file-directory %1")
                .arg(quoteArgument(valid.join(separator))),
            QStringLiteral("set solib-search-path %1")
                .arg(quoteArgument(valid.join(separator))),
        };
    }
    case Backend::Lldb:
        return {
            QStringLiteral("settings set target.debug-file-search-paths %1")
                .arg(quoteArgument(valid.join(QLatin1Char(' ')))),
            QStringLiteral("settings set target.exec-search-paths %1")
                .arg(quoteArgument(valid.join(QLatin1Char(' ')))),
        };
    case Backend::Cdb:
        return {QStringLiteral(".sympath+ %1")
                    .arg(quoteArgument(valid.join(QLatin1Char(';'))))};
    case Backend::Unknown:
        break;
    }
    return {};
}

QString natvisOriginName(NatvisOrigin origin)
{
    switch (origin) {
    case NatvisOrigin::Toolchain: return QStringLiteral("toolchain");
    case NatvisOrigin::Public:    return QStringLiteral("public");
    case NatvisOrigin::Private:   return QStringLiteral("private");
    case NatvisOrigin::Project:   return QStringLiteral("project");
    case NatvisOrigin::User:      return QStringLiteral("user");
    }
    return QStringLiteral("unknown");
}

NatvisOrigin natvisOriginFromName(const QString& name)
{
    const QString lower = name.trimmed().toLower();
    if (lower == QLatin1String("toolchain")) {
        return NatvisOrigin::Toolchain;
    }
    if (lower == QLatin1String("public")) {
        return NatvisOrigin::Public;
    }
    if (lower == QLatin1String("private")) {
        return NatvisOrigin::Private;
    }
    if (lower == QLatin1String("project")) {
        return NatvisOrigin::Project;
    }
    return NatvisOrigin::User;
}

QList<NatvisFile> orderNatvis(const QList<NatvisCandidate>& candidates)
{
    QList<NatvisCandidate> sorted;
    sorted.reserve(candidates.size());
    for (const NatvisCandidate& candidate : candidates) {
        if (!candidate.path.trimmed().isEmpty()) {
            sorted.append(candidate);
        }
    }
    // Lowest precedence first, so "later wins" is plain forward iteration.
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const NatvisCandidate& a, const NatvisCandidate& b) {
                         if (a.origin != b.origin) {
                             return int(a.origin) < int(b.origin);
                         }
                         return a.path < b.path;
                     });

    QSet<QString> claimed;
    QList<NatvisFile> ordered;
    ordered.reserve(sorted.size());
    for (const NatvisCandidate& candidate : sorted) {
        NatvisFile file;
        file.path = candidate.path;
        for (const QString& type : candidate.types) {
            const QString key = type.trimmed();
            if (key.isEmpty()) {
                continue;
            }
            if (claimed.contains(key)) {
                file.overrides = true;
            }
            claimed.insert(key);
        }
        ordered.append(file);
    }
    return ordered;
}

QList<QPair<QString, QStringList>> natvisConflicts(
    const QList<NatvisCandidate>& candidates)
{
    // Walk the ordered files and remember where each type was first claimed;
    // a second claim is the conflict. Ordering first means the returned path
    // list already reads "loser first, winner last".
    QList<NatvisFile> ordered = orderNatvis(candidates);
    QList<NatvisCandidate> sorted = candidates;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const NatvisCandidate& a, const NatvisCandidate& b) {
                         if (a.origin != b.origin) {
                             return int(a.origin) < int(b.origin);
                         }
                         return a.path < b.path;
                     });

    QHash<QString, QStringList> owners;
    QStringList order;
    for (const NatvisCandidate& candidate : sorted) {
        if (candidate.path.trimmed().isEmpty()) {
            continue;
        }
        for (const QString& raw : candidate.types) {
            const QString type = raw.trimmed();
            if (type.isEmpty()) {
                continue;
            }
            if (!owners.contains(type)) {
                order.append(type);
            }
            owners[type].append(candidate.path);
        }
    }

    QList<QPair<QString, QStringList>> conflicts;
    for (const QString& type : order) {
        if (owners.value(type).size() > 1) {
            conflicts.append({type, owners.value(type)});
        }
    }
    return conflicts;
}

QStringList natvisTypesIn(const QString& xml)
{
    // A scan rather than a DOM parse. A natvis the debugger itself is about
    // to reject must still be *loadable* by the IDE, and the extension is
    // uniformly `Name="..."` (with `<Type Name="X*">` wildcards kept verbatim:
    // the wildcard is part of what the file claims).
    QStringList types;
    const QStringList lines = xml.split(QLatin1Char('\n'));
    const QString marker = QStringLiteral("<Type");
    for (const QString& line : lines) {
        int at = line.indexOf(marker);
        while (at >= 0) {
            const int nameAt = line.indexOf(QStringLiteral("Name=\""), at);
            if (nameAt < 0) {
                break;
            }
            const int valueStart = nameAt + 6;
            const int valueEnd = line.indexOf(QLatin1Char('"'), valueStart);
            if (valueEnd < 0) {
                break;
            }
            const QString name = line.mid(valueStart, valueEnd - valueStart).trimmed();
            if (!name.isEmpty() && !types.contains(name)) {
                types.append(name);
            }
            at = line.indexOf(marker, valueEnd);
        }
    }
    return types;
}

QStringList natvisCommands(Backend backend, const QList<NatvisCandidate>& candidates)
{
    QStringList paths;
    for (const NatvisFile& file : orderNatvis(candidates)) {
        paths.append(file.path);
    }
    return natvisCommands(backend, paths);
}

QStringList natvisCommands(Backend backend, const QStringList& files)
{
    if (backend != Backend::Cdb) {
        // natvis is a Microsoft debugger format. Sending `.nvload` to gdb is
        // not "unsupported, ignored" — it is a syntax error in the console
        // the user is reading, so it is not sent at all.
        return {};
    }
    QStringList commands;
    for (const QString& file : files) {
        if (!file.trimmed().isEmpty()) {
            commands.append(QStringLiteral(".nvload %1").arg(quoteArgument(file)));
        }
    }
    return commands;
}

QStringList loadSymbolCommands(Backend backend, const QStringList& files)
{
    QStringList commands;
    for (const QString& file : files) {
        const QString trimmed = file.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        switch (backend) {
        case Backend::Gdb:
            commands.append(QStringLiteral("add-symbol-file %1")
                                .arg(quoteArgument(trimmed)));
            break;
        case Backend::Lldb:
            commands.append(QStringLiteral("target symbols add %1")
                                .arg(quoteArgument(trimmed)));
            break;
        case Backend::Cdb:
            commands.append(QStringLiteral(".reload /f %1")
                                .arg(quoteArgument(trimmed)));
            break;
        case Backend::Unknown:
            break;
        }
    }
    return commands;
}

QStringList startupCommands(Backend backend, const SymbolSettings& settings)
{
    QStringList commands;
    commands.append(sourceMappingCommands(backend, settings.sourceMappings));
    commands.append(symbolPathCommands(backend, settings.symbolSearchPaths));
    commands.append(natvisCommands(backend, settings.natvisFiles));
    commands.append(loadSymbolCommands(backend, settings.symbolFiles));
    if (settings.prettyPrinting) {
        commands.append(prettyPrintCommands(backend, true));
    }
    if (settings.showEnumerators) {
        commands.append(enumDisplayCommands(backend, true));
    }
    if (settings.dynamicType) {
        commands.append(dynamicTypeCommands(backend, true));
    }
    return commands;
}

QString describe(const SymbolSettings& settings)
{
    QStringList parts;
    if (settings.prettyPrinting) {
        parts.append(QStringLiteral("pretty-printing"));
    }
    if (settings.showEnumerators) {
        parts.append(QStringLiteral("enumerators by name"));
    }
    if (settings.dynamicType) {
        parts.append(QStringLiteral("dynamic types"));
    }
    if (!settings.sourceMappings.isEmpty()) {
        parts.append(QStringLiteral("%1 source mapping(s)")
                         .arg(settings.sourceMappings.size()));
    }
    if (!settings.symbolSearchPaths.isEmpty()) {
        parts.append(QStringLiteral("%1 symbol path(s)")
                         .arg(settings.symbolSearchPaths.size()));
    }
    if (!settings.natvisFiles.isEmpty()) {
        parts.append(QStringLiteral("%1 natvis file(s)")
                         .arg(settings.natvisFiles.size()));
    }
    if (parts.isEmpty()) {
        return QStringLiteral("symbol layer off — variables print in raw form");
    }
    return parts.join(QStringLiteral(", "));
}

}  // namespace LightCpp::Workbench::Debug
