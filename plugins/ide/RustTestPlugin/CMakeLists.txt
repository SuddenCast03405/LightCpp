# RustTestPlugin — `cargo test` as a test framework adapter.

lightcpp_add_language_plugin(RustTestPlugin
    SOURCES
        RustTestPlugin.cpp
        CargoTestProvider.cpp
)
