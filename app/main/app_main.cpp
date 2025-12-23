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
#include <esp_system.h>
#include <nvs_flash.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstring>

#include <sdkconfig.h>

#include <esp_matter.h>
#include <esp_matter_core.h>
#include <esp_matter_endpoint.h>
#include <esp_matter_cluster.h>
#include <esp_matter_attribute.h>
#include <esp_matter_ota.h>

#include <app_reset.h>
#include <led_driver.h>
#include <led_strip.h>

#if CONFIG_OPENTHREAD_ENABLED
#include <esp_openthread_types.h>
#include <platform/ESP32/OpenthreadLauncher.h>
#endif

// Matter onboarding (QR + manual pairing code)
#include <app/server/OnboardingCodesUtil.h>
#include <app/server/Server.h>
#include <platform/CHIPDeviceLayer.h>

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
        ESP_LOGI(TAG, "*** COMMISSIONING COMPLETE - Device should now be operational ***");
        break;

    case chip::DeviceLayer::DeviceEventType::kCHIPoBLEConnectionEstablished:
        ESP_LOGI(TAG, "BLE connection established");
        break;
    
    case chip::DeviceLayer::DeviceEventType::kCommissioningSessionStarted:
        ESP_LOGI(TAG, "Commissioning session started");
        break;

    case chip::DeviceLayer::DeviceEventType::kFabricCommitted:
        ESP_LOGI(TAG, "*** FABRIC COMMITTED - Credentials saved to NVS ***");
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

static void set_startup_led_random(void)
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

    // Write the color once (avoid multiple intermediate refreshes/logs inside led_driver_set_*).
    led_strip_t *strip = (led_strip_t *) rgb_led_handle;
    if (strip) {
        // Random hue, full saturation, full brightness.
        // HSV: H in degrees [0, 359], S=255, V=255.
        uint32_t rnd = esp_random();
        uint16_t hue_deg = (uint16_t)(rnd % 360);

        // Fast HSV->RGB conversion optimized for S=255 and V=255.
        // Produces vivid colors (no washed-out whites/grays).
        uint8_t red = 0;
        uint8_t green = 0;
        uint8_t blue = 0;
        {
            uint32_t region = hue_deg / 60; // 0..5
            uint32_t rem = hue_deg - (region * 60);
            // Scale remainder from 0..59 to 0..255
            uint8_t t = (uint8_t)((rem * 255U) / 60U);
            uint8_t q = (uint8_t)(255U - t);
            switch (region) {
            case 0: red = 255; green = t; blue = 0; break;
            case 1: red = q; green = 255; blue = 0; break;
            case 2: red = 0; green = 255; blue = t; break;
            case 3: red = 0; green = q; blue = 255; break;
            case 4: red = t; green = 0; blue = 255; break;
            default: // case 5
                red = 255; green = 0; blue = q; break;
            }
        }

        ESP_LOGI(TAG, "Startup LED color (HSV): H=%u S=255 V=255 -> RGB: R=%u G=%u B=%u", hue_deg, red, green, blue);

        esp_err_t err = strip->set_pixel(strip, 0, red, green, blue);
        if (err == ESP_OK) {
            (void) strip->refresh(strip, 100);
        }
    }
}

static void init_openthread_platform_config(void)
{
#if CONFIG_OPENTHREAD_ENABLED
    esp_openthread_platform_config_t config;
    memset(&config, 0, sizeof(config));

#if CONFIG_OPENTHREAD_RADIO_NATIVE
    config.radio_config.radio_mode = RADIO_MODE_NATIVE;
#elif CONFIG_OPENTHREAD_RADIO_SPINEL_UART
    config.radio_config.radio_mode = RADIO_MODE_UART_RCP;
#else
    config.radio_config.radio_mode = RADIO_MODE_SPI_RCP;
#endif

    config.host_config.host_connection_mode = HOST_CONNECTION_MODE_NONE;
    config.port_config.storage_partition_name = "nvs";
    config.port_config.netif_queue_size = 10;
    config.port_config.task_queue_size = 10;

    esp_err_t err = set_openthread_platform_config(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "set_openthread_platform_config failed: %s", esp_err_to_name(err));
    }
#endif // CONFIG_OPENTHREAD_ENABLED
}

static void print_onboarding_codes(void)
{
    // Print both the QR code and manual pairing code to the log.
    // For Thread devices, Apple Home generally commissions via BLE (to pass Thread credentials).
    chip::RendezvousInformationFlags flags = chip::RendezvousInformationFlag::kBLE;
    PrintOnboardingCodes(flags);
}

// ============================================================================
// Create Matter Data Model
// ============================================================================

static esp_err_t create_matter_data_model(void)
{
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

    set_startup_led_random();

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
    init_openthread_platform_config();
    err = esp_matter::start(app_event_cb);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start ESP Matter: %s", esp_err_to_name(err));
        return;
    }
    ESP_LOGI(TAG, "Matter stack started");

    // Print QR/manual onboarding codes for commissioning (e.g. Home Assistant)
    print_onboarding_codes();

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
