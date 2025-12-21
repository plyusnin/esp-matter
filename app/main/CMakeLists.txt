idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp_matter
        esp_matter_console
        app_reset
        driver
        esp_timer
        temperature_sensor
        nvs_flash
)

# Enable C++17 for Matter
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 17)
