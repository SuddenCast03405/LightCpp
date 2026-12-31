# JsDebugPlugin — js-debug's DAP server as the JS/TS debugger backend.
#
# Node and the adapter script are external; this plugin only contributes the
# profile (script path, TCP transport, launch defaults) and resolves node.

lightcpp_add_language_plugin(JsDebugPlugin
    SOURCES
        JsDebugPlugin.cpp
)
