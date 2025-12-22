# The following lines of boilerplate have to be in your project's
# temporary or final CMakeLists.txt file, in this exact order.
cmake_minimum_required(VERSION 3.16)

# Set the project directory
set(PROJECT_DIR ${CMAKE_CURRENT_LIST_DIR})

# Include ESP-Matter path
if(NOT DEFINED ENV{ESP_MATTER_PATH})
    message(FATAL_ERROR "ESP_MATTER_PATH environment variable is not set. "
                        "Please set it to the path of the esp-matter repository.")
endif()

set(ESP_MATTER_PATH $ENV{ESP_MATTER_PATH})

# Make the Matter SDK path available to esp-matter components.
set(MATTER_SDK_PATH "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip")
set(ENV{MATTER_SDK_PATH} "${MATTER_SDK_PATH}")

# Default to the ESP32-C6 DevKitC device definitions if none are provided.
if(NOT DEFINED ENV{ESP_MATTER_DEVICE_PATH})
    set(ENV{ESP_MATTER_DEVICE_PATH} "${ESP_MATTER_PATH}/device_hal/device/esp32c6_devkit_c")
    message(STATUS "ESP_MATTER_DEVICE_PATH not set, defaulting to ${ESP_MATTER_PATH}/device_hal/device/esp32c6_devkit_c")
endif()

# Include ESP-Matter CMake
set(EXTRA_COMPONENT_DIRS
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/connectedhomeip/connectedhomeip/config/esp32/components"
    "${ESP_MATTER_PATH}/device_hal/button_driver/iot_button"
    "${ESP_MATTER_PATH}/device_hal/device"
    "${ESP_MATTER_PATH}/device_hal/led_driver"
    "${ESP_MATTER_PATH}/examples/common"
)

# Include ESP-IDF
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Ensure connectedhomeip uses the generated build config headers from
# app/build/esp-idf/chip/gen/include (e.g. SystemBuildConfig.h/AppBuildConfig.h).
add_compile_definitions(CHIP_HAVE_CONFIG_H=1)

# Matter's CryptoPAL expects mbedTLS HKDF (mbedtls_hkdf). In some container/workspace
# setups the Kconfig symbol isn't propagated into the generated sdkconfig.h, which
# leaves hkdf.c compiled as an empty translation unit.
add_compile_definitions(CONFIG_MBEDTLS_HKDF_C=1)

# esp-matter's OTA image CMake expects a numeric PROJECT_VER_NUMBER to pass to
# ota_image_tool.py as --version. ESP-IDF's git-based PROJECT_VER (e.g. "<sha>-dirty")
# doesn't always produce a numeric PROJECT_VER_NUMBER, so default to 1.
if(NOT DEFINED PROJECT_VER_NUMBER OR "${PROJECT_VER_NUMBER}" STREQUAL "")
    set(PROJECT_VER_NUMBER 1)
endif()

project(sleep_sensor)

# ESP-IDF currently defaults to -std=gnu++2b for chip targets. connectedhomeip
# defines its own to_underlying() helper, which becomes ambiguous with
# std::to_underlying() under C++23.
#
# Add a later -std flag so the *last* -std wins and we effectively build as C++20.
idf_build_set_property(CXX_COMPILE_OPTIONS "-std=gnu++20" APPEND)
