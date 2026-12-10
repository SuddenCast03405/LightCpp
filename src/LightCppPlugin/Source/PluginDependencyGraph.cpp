#include "LightCpp/Plugin/PluginDependencyGraph.hpp"

#include <QSet>

namespace LightCpp::Plugin {

PluginDependencyGraph::PluginDependencyGraph(QStringList coreProvidedIds)
    : coreProvided_(std::move(coreProvidedIds))
{
}

void PluginDependencyGraph::addNode(PluginNode node)
{
    for (PluginNode& existing : nodes_) {
        if (existing.key == node.key) {
            existing = std::move(node);
            return;
        }
    }
    nodes_.append(std::move(node));
}

QStringList PluginDependencyGraph::keys() const
{
    QStringList out;
    out.reserve(nodes_.size());
    for (const PluginNode& node : nodes_) {
        out.append(node.key);
    }
    return out;
}

bool PluginDependencyGraph::contains(const QString& key) const
{
    return node(key) != nullptr;
}

const PluginNode* PluginDependencyGraph::node(const QString& key) const
{
    for (const PluginNode& entry : nodes_) {
        if (entry.key == key) {
            return &entry;
        }
    }
    return nullptr;
}

QString PluginDependencyGraph::keyForId(const QString& id) const
{
    for (const PluginNode& entry : nodes_) {
        if (entry.manifest.id == id) {
            return entry.key;
        }
    }
    return {};
}

bool PluginDependencyGraph::isCoreProvided(const QString& id) const
{
    return coreProvided_.contains(id);
}

QStringList PluginDependencyGraph::identitiesOf(const PluginNode& node)
{
    QStringList ids{node.manifest.id};
    for (const QString& capability : node.manifest.capabilities) {
        if (!ids.contains(capability)) {
            ids.append(capability);
        }
    }
    return ids;
}

bool PluginDependencyGraph::satisfies(const QString& id) const
{
    if (coreProvided_.contains(id)) {
        return true;
    }
    for (const PluginNode& entry : nodes_) {
        if (identitiesOf(entry).contains(id)) {
            // Only an available plugin can satisfy a dependency; a disabled
            // one is exactly the state the caller is asking about.
            return entry.available;
        }
    }
    return false;
}

QStringList PluginDependencyGraph::directDependents(const QString& id) const
{
    QStringList out;
    for (const PluginNode& entry : nodes_) {
        if (!entry.available) {
            continue;
        }
        if (entry.manifest.dependencies.contains(id)
            && !out.contains(entry.key)) {
            out.append(entry.key);
        }
    }
    return out;
}

QStringList PluginDependencyGraph::transitiveDependentsOfPlugin(
    const QString& key) const
{
    const PluginNode* entry = node(key);
    if (entry == nullptr) {
        return {};
    }
    QStringList ordered;
    for (const QString& identity : identitiesOf(*entry)) {
        for (const QString& dependent : transitiveDependents(identity)) {
            if (!ordered.contains(dependent)) {
                ordered.append(dependent);
            }
        }
    }
    return ordered;
}

QStringList PluginDependencyGraph::transitiveDependents(const QString& id) const
{
    QStringList ordered;
    QSet<QString> seenKeys;
    QSet<QString> seenIds;
    // Breadth-first over *identities*: disabling a plugin also removes the
    // capabilities it provides, so a plugin that depends on cpp-base stops
    // working when the plugin providing cpp-base goes away, even though the
    // two ids differ.
    QStringList idFrontier{id};
    seenIds.insert(id);
    const QString seedKey = keyForId(id);
    if (!seedKey.isEmpty()) {
        seenKeys.insert(seedKey);  // a plugin is never its own dependent
    }
    while (!idFrontier.isEmpty()) {
        QStringList nextIds;
        for (const QString& identity : idFrontier) {
            for (const PluginNode& candidate : nodes_) {
                if (!candidate.available || seenKeys.contains(candidate.key)) {
                    continue;
                }
                if (!candidate.manifest.dependencies.contains(identity)) {
                    continue;
                }
                seenKeys.insert(candidate.key);
                ordered.append(candidate.key);
                for (const QString& exposed : identitiesOf(candidate)) {
                    if (!seenIds.contains(exposed)) {
                        seenIds.insert(exposed);
                        nextIds.append(exposed);
                    }
                }
            }
        }
        idFrontier = nextIds;
    }
    return ordered;
}

QStringList PluginDependencyGraph::missingDependencies(const QString& key) const
{
    const PluginNode* entry = node(key);
    if (entry == nullptr) {
        return {};
    }
    QStringList missing;
    for (const QString& dependency : entry->manifest.dependencies) {
        if (!satisfies(dependency) && !missing.contains(dependency)) {
            missing.append(dependency);
        }
    }
    return missing;
}

bool PluginDependencyGraph::hardDependsOn(const QString& dependentKey,
                                          const QString& id) const
{
    const PluginNode* entry = node(dependentKey);
    return entry != nullptr && entry->manifest.dependencies.contains(id);
}

}  // namespace LightCpp::Plugin
