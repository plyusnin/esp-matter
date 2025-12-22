/*
 * ESP32-C6 Matter-over-Thread Sleep Sensor
 * 
 * Main application entry point.
 * 
 * Features:
 * - Matter ICD (Intermittently Connected Device) for low-power operation
 * - Internal temperature sensor exposed as Matter Temperature Measurement cluster
 * - OTA update support via Matter OTA Requestor
 * - Thread networking (Sleepy End Device)
 */

#include <esp_err.h>
#include <esp_log.h>
#include <nvs_flash.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <esp_matter.h>
#include <esp_matter_core.h>
#include <esp_matter_endpoint.h>
#include <esp_matter_cluster.h>
#include <esp_matter_attribute.h>
#include <esp_matter_ota.h>

#include <app_reset.h>
#include <led_driver.h>

#include "app_driver.h"

static const char *TAG = "sleep_sensor";

using namespace esp_matter;
using namespace esp_matter::attribute;
using namespace esp_matter::cluster;
using namespace esp_matter::endpoint;
using namespace chip::app::Clusters;

// Endpoint IDs
static uint16_t root_endpoint_id = 0;
static uint16_t temperature_endpoint_id = 0;

// WS2812 RGB LED (common on ESP32-C6 DevKit boards)
// If your hardware uses a different GPIO, change this value.
#define RGB_LED_GPIO 8
#define RGB_LED_RMT_CHANNEL 0

static led_driver_handle_t rgb_led_handle = nullptr;

// Temperature update interval (ms)
#define TEMPERATURE_UPDATE_INTERVAL_MS 30000

// Stay active duration after boot for commissioning (10 minutes)
#define COMMISSIONING_ACTIVE_DURATION_MS 600000

// ============================================================================
// Matter Event Callback
// ============================================================================

static void app_event_cb(const ChipDeviceEvent *event, intptr_t arg)
{
    switch (event->Type) {
    case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
        ESP_LOGI(TAG, "Commissioning complete");
        break;

    case chip::DeviceLayer::DeviceEventType::kFabricCommitted:
        ESP_LOGI(TAG, "Fabric committed");
        break;

    case chip::DeviceLayer::DeviceEventType::kFabricRemoved:
        ESP_LOGI(TAG, "Fabric removed");
        break;

    case chip::DeviceLayer::DeviceEventType::kThreadStateChange:
        ESP_LOGI(TAG, "Thread state changed");
        break;

    case chip::DeviceLayer::DeviceEventType::kThreadConnectivityChange:
        if (event->ThreadConnectivityChange.Result == chip::DeviceLayer::kConnectivity_Established) {
            ESP_LOGI(TAG, "Thread network connected");
        } else {
            ESP_LOGI(TAG, "Thread network disconnected");
        }
        break;

    case chip::DeviceLayer::DeviceEventType::kInterfaceIpAddressChanged:
        ESP_LOGI(TAG, "IP address changed");
        break;

    default:
        break;
    }
}

// ============================================================================
// Matter Attribute Update Callback
// ============================================================================

static esp_err_t app_attribute_update_cb(attribute::callback_type_t type,
                                          uint16_t endpoint_id,
                                          uint32_t cluster_id,
                                          uint32_t attribute_id,
                                          esp_matter_attr_val_t *val,
                                          void *priv_data)
{
    if (type == PRE_UPDATE) {
        // Handle attribute writes before they're applied
        ESP_LOGI(TAG, "Attribute pre-update: endpoint=%d, cluster=0x%04lX, attribute=0x%04lX",
                 endpoint_id, cluster_id, attribute_id);
    } else if (type == POST_UPDATE) {
        // Handle attribute writes after they're applied
        ESP_LOGI(TAG, "Attribute post-update: endpoint=%d, cluster=0x%04lX, attribute=0x%04lX",
                 endpoint_id, cluster_id, attribute_id);
    }

    return ESP_OK;
}

// ============================================================================
// Matter Identification Callback
// ============================================================================

static esp_err_t app_identification_cb(identification::callback_type_t type,
                                        uint16_t endpoint_id,
                                        uint8_t effect_id,
                                        uint8_t effect_variant,
                                        void *priv_data)
{
    ESP_LOGI(TAG, "Identify callback: type=%d, endpoint=%d, effect=%d",
             type, endpoint_id, effect_id);

    if (type == identification::callback_type_t::START) {
        ESP_LOGI(TAG, "Identification started");
        // Could blink an LED here if available
    } else if (type == identification::callback_type_t::STOP) {
        ESP_LOGI(TAG, "Identification stopped");
    }

    return ESP_OK;
}

// ============================================================================
// Temperature Sensor Task
// ============================================================================

static void temperature_sensor_task(void *arg)
{
    ESP_LOGI(TAG, "Temperature sensor task started");

    // Initial delay to let Matter stack initialize
    vTaskDelay(pdMS_TO_TICKS(5000));

    while (true) {
        // Read internal chip temperature
        float temperature_celsius = 0.0f;
        esp_err_t err = app_driver_temperature_read(&temperature_celsius);

        if (err == ESP_OK) {
            // Convert to Matter units (0.01 °C, represented as int16_t)
            // Matter Temperature Measurement MeasuredValue is in units of 0.01 degrees Celsius
            int16_t matter_temp = (int16_t)(temperature_celsius * 100);

            ESP_LOGI(TAG, "Chip temperature: %.2f °C (Matter value: %d)", 
                     temperature_celsius, matter_temp);

            // Update Matter attribute
            if (temperature_endpoint_id != 0) {
                esp_matter_attr_val_t val = esp_matter_nullable_int16(matter_temp);
                
                err = attribute::update(temperature_endpoint_id,
                                        TemperatureMeasurement::Id,
                                        TemperatureMeasurement::Attributes::MeasuredValue::Id,
                                        &val);
                
                if (err != ESP_OK) {
                    ESP_LOGW(TAG, "Failed to update temperature attribute: %s", esp_err_to_name(err));
                }
            }
        } else {
            ESP_LOGW(TAG, "Failed to read temperature: %s", esp_err_to_name(err));
        }

        // Wait before next reading
        vTaskDelay(pdMS_TO_TICKS(TEMPERATURE_UPDATE_INTERVAL_MS));
    }
}

static void set_startup_led_orange(void)
{
    led_driver_config_t cfg = {
        .gpio = RGB_LED_GPIO,
        .channel = RGB_LED_RMT_CHANNEL,
    };

    rgb_led_handle = led_driver_init(&cfg);
    if (!rgb_led_handle) {
        ESP_LOGW(TAG, "RGB LED init failed (gpio=%d, rmt_channel=%d)", cfg.gpio, cfg.channel);
        return;
    }

    // Orange: hue ~30°, fully saturated, medium brightness.
    // Note: led_driver uses hue in degrees [0..359] and brightness/saturation in percent [0..100].
    (void)led_driver_set_hue(rgb_led_handle, 30);
    (void)led_driver_set_saturation(rgb_led_handle, 100);
    (void)led_driver_set_brightness(rgb_led_handle, 30);
    (void)led_driver_set_power(rgb_led_handle, true);
}

// ============================================================================
// Create Matter Data Model
// ============================================================================

static esp_err_t create_matter_data_model(void)
{
    esp_err_t err = ESP_OK;

    // Create node (the device itself)
    node::config_t node_config;
    node_t *node = node::create(&node_config, app_attribute_update_cb, app_identification_cb);
    if (!node) {
        ESP_LOGE(TAG, "Failed to create Matter node");
        return ESP_FAIL;
    }

    // ========================================================================
    // Endpoint 0: Root Node (created automatically)
    // ========================================================================
    root_endpoint_id = 0;
    ESP_LOGI(TAG, "Root endpoint: %d", root_endpoint_id);

    // ========================================================================
    // Endpoint 1: Temperature Sensor
    // ========================================================================
    temperature_sensor::config_t temp_sensor_config;
    // Set min/max measured values (in 0.01 °C units)
    // ESP32 internal sensor range is approximately -40°C to 125°C
    temp_sensor_config.temperature_measurement.min_measured_value = nullable<int16_t>(-4000);  // -40.00 °C
    temp_sensor_config.temperature_measurement.max_measured_value = nullable<int16_t>(12500);  // 125.00 °C
    temp_sensor_config.temperature_measurement.measured_value = nullable<int16_t>(2500);       // 25.00 °C initial
    
    endpoint_t *temp_endpoint = temperature_sensor::create(node, &temp_sensor_config,
                                                            ENDPOINT_FLAG_NONE, NULL);
    if (!temp_endpoint) {
        ESP_LOGE(TAG, "Failed to create temperature sensor endpoint");
        return ESP_FAIL;
    }
    
    temperature_endpoint_id = endpoint::get_id(temp_endpoint);
    ESP_LOGI(TAG, "Temperature sensor endpoint: %d", temperature_endpoint_id);

    return ESP_OK;
}

// ============================================================================
// Application Main Entry Point
// ============================================================================

extern "C" void app_main(void)
{
    esp_err_t err = ESP_OK;

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "  ESP32-C6 Matter Sleep Sensor");
    ESP_LOGI(TAG, "  Matter-over-Thread ICD Device");
    ESP_LOGI(TAG, "========================================");

    set_startup_led_orange();

    // ========================================================================
    // Initialize NVS
    // ========================================================================
    err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition was truncated, erasing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    // ========================================================================
    // Initialize Temperature Sensor Driver
    // ========================================================================
    err = app_driver_temperature_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize temperature sensor: %s", esp_err_to_name(err));
        // Continue anyway, we'll handle errors in the read function
    }

    // ========================================================================
    // Create Matter Data Model
    // ========================================================================
    err = create_matter_data_model();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create Matter data model: %s", esp_err_to_name(err));
        return;
    }

    // ========================================================================
    // Initialize ESP Matter
    // ========================================================================
    err = esp_matter::start(app_event_cb);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start ESP Matter: %s", esp_err_to_name(err));
        return;
    }
    ESP_LOGI(TAG, "Matter stack started");

    // ========================================================================
    // Initialize OTA Requestor
    // ========================================================================
#if CONFIG_ENABLE_OTA_REQUESTOR
    err = esp_matter_ota_requestor_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to initialize OTA requestor: %s", esp_err_to_name(err));
        // Non-fatal, continue without OTA
    } else {
        ESP_LOGI(TAG, "OTA requestor initialized");
    }
#endif

    // ========================================================================
    // Start Temperature Sensor Task
    // ========================================================================
    xTaskCreate(temperature_sensor_task, 
                "temp_sensor", 
                4096, 
                NULL, 
                5, 
                NULL);

    ESP_LOGI(TAG, "Application started successfully");
    ESP_LOGI(TAG, "Device will stay active for commissioning for %d seconds",
             COMMISSIONING_ACTIVE_DURATION_MS / 1000);
    ESP_LOGI(TAG, "Look for QR code and pairing code in the logs above");
}
