lightcpp_add_language_plugin(LldbPassive
    PASSIVE
    METADATA ${LIGHTCPP_IDE_DIR}/LldbPlugin/metadata.json
    SOURCES
        ${LIGHTCPP_IDE_DIR}/LldbPlugin/LldbPlugin.cpp
        ${LIGHTCPP_IDE_DIR}/LldbPlugin/LldbDialect.cpp
        ${LIGHTCPP_IDE_DIR}/LldbPlugin/LldbPlugin.hpp
        ${LIGHTCPP_IDE_DIR}/LldbPlugin/LldbDialect.hpp
)
target_include_directories(LldbPassive PRIVATE
    ${LIGHTCPP_IDE_DIR}/LldbPlugin)
