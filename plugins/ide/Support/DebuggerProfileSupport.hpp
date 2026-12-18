// DebuggerProfileSupport — the two lookups every debugger plugin needs.
//
// gdb, lldb and cdb each recognise exactly one executable name family and
// resolve it the same way: the host's directories first, then PATH. Keeping
// that pair of functions here means the three plugins differ only in their
// table entry, which is the whole point of them being separate plugins.
//
// Header-only on purpose: these are a dozen lines each, and a shared library
// for them would add a deployment dependency to three plugins that otherwise
// need nothing but Qt Core.

#pragma once

#include <QFileInfo>
#include <QList>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include "LightCpp/Plugin/Debugger.hpp"

namespace LightCpp::Plugin::Support {

/// The profile id whose executableNames match `program`, or empty.
///
/// Exact names first, then the versioned spellings distributions install
/// (gdb-13, lldb-18). A separator only counts when a digit follows it, so
/// helper tools such as "gdb-add-index" or "lldb-server" stay unknown —
/// launching those in MI mode would produce a session that never answers.
inline QString identifyDebugger(const QString& program,
                                const QList<DebuggerProfile>& profiles)
{
    if (program.isEmpty()) {
        return {};
    }
    const QString name = QFileInfo(program).fileName().toLower();
    if (name.isEmpty()) {
        return {};
    }
    for (const DebuggerProfile& profile : profiles) {
        for (const QString& candidate : profile.executableNames) {
            if (name == candidate.toLower()) {
                return profile.id;
            }
        }
    }
    for (const DebuggerProfile& profile : profiles) {
        for (const QString& candidate : profile.executableNames) {
            const QString stem = candidate.toLower();
            if (!name.startsWith(stem) || name.size() <= stem.size()) {
                continue;
            }
            const QChar next = name.at(stem.size());
            const bool versioned =
                next.isDigit()
                || ((next == QLatin1Char('-') || next == QLatin1Char('.'))
                    && stem.size() + 1 < name.size()
                    && name.at(stem.size() + 1).isDigit());
            if (versioned) {
                return profile.id;
            }
        }
    }
    return {};
}

/// Resolve one profile to an executable. `searchDirectories` are tried first
/// (a kit's bin folder, the IDE's own directory); empty entries are ignored.
/// Empty result = not installed.
inline QString resolveDebugger(const DebuggerProfile& profile,
                               const QStringList& searchDirectories)
{
    for (const QString& directory : searchDirectories) {
        if (directory.isEmpty()) {
            continue;
        }
        const QFileInfo dirInfo(directory);
        if (!dirInfo.isDir()) {
            continue;
        }
        for (const QString& name : profile.executableNames) {
            const QFileInfo candidate(
                dirInfo.absoluteFilePath() + QLatin1Char('/') + name);
            if (candidate.isFile() && candidate.isExecutable()) {
                return candidate.absoluteFilePath();
            }
        }
    }
    for (const QString& name : profile.executableNames) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

}  // namespace LightCpp::Plugin::Support
