// `cargo test` as a TestFrameworkProvider.
//
// libtest's output is stable and line-oriented:
//
//   test_name: test          (from `cargo test -- --list`)
//   running 2 tests
//   test adds ... ok
//   test subs ... FAILED
//   thread 'subs' panicked at src/lib.rs:12:5:
//
// That is enough to enumerate, rerun one case (`cargo test <name> -- --exact`)
// and jump to the panic location.

#pragma once

#include "LightCpp/Plugin/TestFramework.hpp"

namespace LightCpp::Plugins::RustTest {

class CargoTestProvider final : public LightCpp::Plugin::TestFrameworkProvider {
public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString label() const override;

    [[nodiscard]] LightCpp::Plugin::TestCommand
    discoverCommand(const LightCpp::Plugin::TestRequest& request) const override;
    [[nodiscard]] QList<LightCpp::Plugin::TestCase>
    parseDiscovery(const LightCpp::Plugin::TestRunOutput& output) const override;

    [[nodiscard]] LightCpp::Plugin::TestCommand
    runCommand(const LightCpp::Plugin::TestRequest& request) const override;
    [[nodiscard]] QList<LightCpp::Plugin::TestOutcome>
    parseRun(const LightCpp::Plugin::TestRunOutput& output) const override;
};

}  // namespace LightCpp::Plugins::RustTest
