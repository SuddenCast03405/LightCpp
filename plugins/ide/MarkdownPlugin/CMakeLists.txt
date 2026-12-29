# MarkdownPlugin — dedicated C++ plugin for Markdown editing and preview.
#
# Uses lightcpp_add_language_plugin so it links only LightCpp::Plugin, Qt6::Core
# and Qt6::Gui (compatible with standalone SDK builds in plugins.yml). Preview,
# outline and statistics panels are hosted by the IDE via
# IdeServices::showPluginPanel().

lightcpp_add_language_plugin(MarkdownPlugin
    SOURCES
        MarkdownCore.cpp
        MarkdownCore.hpp
        MarkdownSyntaxHighlighter.cpp
        MarkdownSyntaxHighlighter.hpp
        MarkdownPlugin.cpp
        MarkdownPlugin.hpp
    METADATA metadata.json)
