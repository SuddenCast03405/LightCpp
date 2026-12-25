// Rust 语言插件：认领 .rs，主语言 lang-rust。
// 工程格式（Cargo.toml）在 RustPlugin 里，工具链（cargo/rustc）在
// RustToolchainPlugin 里；禁用本插件只让 .rs 不再被当作 Rust 文件，
// Cargo 工程仍然可以打开、构建。

#include "SimpleLanguage.hpp"

namespace LightCpp::Plugins::Basics {

LanguageDescriptor rustDescriptor()
{
    LanguageDescriptor d;
    d.pluginName = "RustLanguage";
    d.version = "1.0.0";
    d.extensions = {QStringLiteral("rs")};
    d.displayName = QStringLiteral("Rust");
    d.languageId = QStringLiteral("rust");
    d.serverId = QStringLiteral("rust-analyzer");
    d.serverProgram = QStringLiteral("rust-analyzer");
    return d;
}

}  // namespace LightCpp::Plugins::Basics

using LightCpp::Plugins::Basics::rustDescriptor;
using LightCpp::Plugins::Basics::SimpleLanguage;

class RustLanguagePlugin final : public SimpleLanguage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.lightcpp.Plugin/1.0" FILE "metadata-rust.json")
    Q_INTERFACES(LightCpp::Plugin::Plugin LightCpp::Plugin::LanguageSupport)
public:
    RustLanguagePlugin() : SimpleLanguage(rustDescriptor()) {}
};

#include "rust.moc"
