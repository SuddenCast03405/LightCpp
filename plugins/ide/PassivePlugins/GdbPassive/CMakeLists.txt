lightcpp_add_language_plugin(GdbPassive
    PASSIVE
    METADATA ${LIGHTCPP_IDE_DIR}/GdbPlugin/metadata.json
    SOURCES
        ${LIGHTCPP_IDE_DIR}/GdbPlugin/GdbPlugin.cpp
        ${LIGHTCPP_IDE_DIR}/GdbPlugin/GdbDialect.cpp
        ${LIGHTCPP_IDE_DIR}/GdbPlugin/GdbPlugin.hpp
        ${LIGHTCPP_IDE_DIR}/GdbPlugin/GdbDialect.hpp
)
target_include_directories(GdbPassive PRIVATE
    ${LIGHTCPP_IDE_DIR}/GdbPlugin)
