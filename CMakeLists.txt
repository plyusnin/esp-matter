## Root ESP-IDF project entrypoint
#
# The actual application sources live under the `app/` directory, but the VS Code
# ESP-IDF extension (and some ESP-IDF tooling flows) expect a top-level
# `CMakeLists.txt` in the opened workspace folder.
#
# This file mirrors the real project definition and explicitly points ESP-IDF's
# PROJECT_DIR at `app/` so sdkconfig/partitions/components resolve correctly.

# The following lines of boilerplate have to be in your project's
# temporary or final CMakeLists.txt file, in this exact order.
cmake_minimum_required(VERSION 3.16)

# Set the project directory
set(PROJECT_DIR "${CMAKE_CURRENT_LIST_DIR}/app")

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

project(sleep_sensor)
