lightcpp_add_language_plugin(CdbPassive
    PASSIVE
    METADATA ${LIGHTCPP_IDE_DIR}/CdbPlugin/metadata.json
    SOURCES
        ${LIGHTCPP_IDE_DIR}/CdbPlugin/CdbPlugin.cpp
        ${LIGHTCPP_IDE_DIR}/CdbPlugin/CdbDialect.cpp
        ${LIGHTCPP_IDE_DIR}/CdbPlugin/CdbPlugin.hpp
        ${LIGHTCPP_IDE_DIR}/CdbPlugin/CdbDialect.hpp
)
target_include_directories(CdbPassive PRIVATE
    ${LIGHTCPP_IDE_DIR}/CdbPlugin)
