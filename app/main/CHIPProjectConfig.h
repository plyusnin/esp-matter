/*
 * CHIP Project Configuration for Sleep Sensor
 * 
 * This header provides compile-time configuration for the Matter stack.
 */

#pragma once

// Device identification
#define CHIP_DEVICE_CONFIG_DEVICE_VENDOR_ID 0xFFF1
#define CHIP_DEVICE_CONFIG_DEVICE_PRODUCT_ID 0x8001
#define CHIP_DEVICE_CONFIG_DEVICE_VENDOR_NAME "Espressif"
#define CHIP_DEVICE_CONFIG_DEVICE_PRODUCT_NAME "SleepSensor"

// Software version for OTA
#define CHIP_DEVICE_CONFIG_DEVICE_SOFTWARE_VERSION 1
#define CHIP_DEVICE_CONFIG_DEVICE_SOFTWARE_VERSION_STRING "1.0.0"

// Enable ICD (Intermittently Connected Device) features
#define CHIP_CONFIG_ICD_CLIENTS_SUPPORTED_PER_FABRIC 2
#define CHIP_CONFIG_ICD_IDLE_MODE_DURATION_SEC 300
#define CHIP_CONFIG_ICD_ACTIVE_MODE_DURATION_MS 10000
#define CHIP_CONFIG_ICD_ACTIVE_MODE_THRESHOLD_MS 1000

// Commissioning timeout - stay awake for 10 minutes
#define CHIP_DEVICE_CONFIG_DISCOVERY_TIMEOUT_SECS 600

// Enable Thread
#define CHIP_DEVICE_CONFIG_ENABLE_THREAD 1
#define CHIP_DEVICE_CONFIG_THREAD_FTD 0

// Disable unused transports
#define CHIP_DEVICE_CONFIG_ENABLE_WIFI 0
#define CHIP_DEVICE_CONFIG_ENABLE_WIFI_STATION 0
#define CHIP_DEVICE_CONFIG_ENABLE_WIFI_AP 0

// Enable OTA Requestor
#define CHIP_DEVICE_CONFIG_ENABLE_OTA_REQUESTOR 1
