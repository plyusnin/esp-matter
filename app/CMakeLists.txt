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

# Include ESP-Matter CMake
set(EXTRA_COMPONENT_DIRS
    "${ESP_MATTER_PATH}/components"
    "${ESP_MATTER_PATH}/device_hal/device"
    "${ESP_MATTER_PATH}/examples/common"
)

# Include ESP-IDF
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(sleep_sensor)
