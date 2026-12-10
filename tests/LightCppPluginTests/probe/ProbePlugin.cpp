// DependencyProbe — 只用于测试的插件：声明对 "rust" 的硬依赖。
//
// 它存在的意义是把"依赖缺失就不加载"这条规则变成可执行的事实：
// 测试把一个真实的 RustPlugin 和这个探针放进同一个临时目录，
// 先禁用 rust 再加载，探针必须被拒绝并给出指名道姓的原因；
// 不禁用时两者都要加载，且 rust 必须排在探针之前。

#include "LightCpp/Plugin/Plugin.hpp"

#include <QString>

namespace LightCpp::Plugins::TestProbe {

class ProbePlugin final : public QObject, public LightCpp::Plugin::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin)

public:
    QString name() const override { return QStringLiteral("DependencyProbe"); }
    QString version() const override { return QStringLiteral("1.0.0"); }
    QString publisher() const override { return QStringLiteral("LightCpp Tests"); }

    bool initialize(LightCpp::Plugin::IdeServices* services) override
    {
        services_ = services;
        return true;
    }
    void shutdown() override { services_ = nullptr; }

private:
    LightCpp::Plugin::IdeServices* services_ = nullptr;
};

}  // namespace LightCpp::Plugins::TestProbe

#include "ProbePlugin.moc"
