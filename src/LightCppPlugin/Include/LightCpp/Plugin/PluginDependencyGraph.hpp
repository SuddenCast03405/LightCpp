// PluginDependencyGraph — who stops working when a plugin goes away.
//
// The graph is built from manifests only (no plugin code runs), so it can be
// answered for plugins that are disabled, failed to load, or were never
// loaded in this process. That is what makes "disable X and ask about the
// plugins that need X" possible at all: at the moment of the click, the
// dependents may be loaded, disabled, or broken, and the answer must still
// be right.
//
// Dependency ids the IDE itself implements (C/C++ core, build system, git,
// debuggers) are declared as "core provided". Without that, every plugin
// would have to depend on a cpp-base plugin that does not exist as a file,
// and every load would look unsatisfied.

#pragma once

#include "LightCpp/Plugin/PluginManifest.hpp"

#include <QHash>
#include <QString>
#include <QStringList>

namespace LightCpp::Plugin {

/// One node of the graph: a plugin file the panel can show.
struct PluginNode {
    /// Identity inside the panel — the path relative to the plugins
    /// directory ("RustPlugin.so", "lua/zh-cn.lua").
    QString key;
    PluginManifest manifest;
    /// The file exists and is not on the disable list. A disabled plugin
    /// still occupies the graph (its dependents point at it), but it cannot
    /// satisfy anyone's requirement.
    bool available = true;
};

class PluginDependencyGraph {
public:
    explicit PluginDependencyGraph(QStringList coreProvidedIds = {});

    void addNode(PluginNode node);

    [[nodiscard]] QStringList keys() const;
    [[nodiscard]] bool contains(const QString& key) const;
    [[nodiscard]] const PluginNode* node(const QString& key) const;
    /// The key whose manifest declares `id`, or empty.
    [[nodiscard]] QString keyForId(const QString& id) const;
    [[nodiscard]] bool isCoreProvided(const QString& id) const;

    /// Plugins that name `id` in their hard dependencies, directly. Only
    /// available nodes are reported: a disabled dependent cannot be broken
    /// any further.
    [[nodiscard]] QStringList directDependents(const QString& id) const;
    /// Everything that stops working when `id` goes away, transitively,
    /// closest first. A plugin can satisfy a dependency with its id *or* one
    /// of its declared capabilities, so the walk follows both. Cycles are
    /// tolerated — each key appears once.
    [[nodiscard]] QStringList transitiveDependents(const QString& id) const;
    /// Same, seeded from a plugin key: the union over its id and every
    /// capability it provides. This is what "disable this plugin" needs —
    /// qt-cpp depends on the *capability* cpp-base, not on the plugin id.
    [[nodiscard]] QStringList transitiveDependentsOfPlugin(const QString& key) const;

    /// Hard dependencies of `key` that nothing satisfies: not provided by
    /// the IDE itself, not present as a plugin, or present but disabled.
    [[nodiscard]] QStringList missingDependencies(const QString& key) const;

    /// True when `dependentKey` names `id` as a hard dependency (not just a
    /// recommendation). Used to decide whether a plugin must be disabled
    /// together with its dependency or merely warned about.
    [[nodiscard]] bool hardDependsOn(const QString& dependentKey,
                                     const QString& id) const;

    /// Available plugin keys in load order: every dependency is listed before
    /// the plugins that need it. Ready keys keep the order they were added
    /// in (alphabetical from the loader), so the result is deterministic.
    /// Keys with a missing or disabled dependency, and keys trapped in a
    /// cycle, are left out — the caller reports them.
    [[nodiscard]] QStringList loadOrder() const;

private:
    [[nodiscard]] bool satisfies(const QString& id) const;
    /// ids a node answers to: its own id plus its capabilities.
    [[nodiscard]] static QStringList identitiesOf(const PluginNode& node);

    QList<PluginNode> nodes_;
    QStringList coreProvided_;
};

}  // namespace LightCpp::Plugin
