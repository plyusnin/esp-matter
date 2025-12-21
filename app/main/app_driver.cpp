/*
 * Application Driver - Temperature Sensor Implementation
 * 
 * Uses the ESP32-C6 internal temperature sensor to read chip temperature.
 * The temperature is exposed via Matter Temperature Measurement cluster.
 */

#include "app_driver.h"
#include <esp_log.h>
#include <driver/temperature_sensor.h>

static const char *TAG = "app_driver";

// Temperature sensor handle
static temperature_sensor_handle_t temp_sensor = NULL;

esp_err_t app_driver_temperature_init(void)
{
    esp_err_t err = ESP_OK;

    ESP_LOGI(TAG, "Initializing internal temperature sensor");

    // Configure temperature sensor
    // ESP32-C6 internal sensor range: approximately -40°C to 125°C
    temperature_sensor_config_t temp_sensor_config = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    
    // Install temperature sensor
    err = temperature_sensor_install(&temp_sensor_config, &temp_sensor);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install temperature sensor: %s", esp_err_to_name(err));
        return err;
    }

    // Enable temperature sensor
    err = temperature_sensor_enable(temp_sensor);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enable temperature sensor: %s", esp_err_to_name(err));
        temperature_sensor_uninstall(temp_sensor);
        temp_sensor = NULL;
        return err;
    }

    ESP_LOGI(TAG, "Temperature sensor initialized successfully");
    return ESP_OK;
}

esp_err_t app_driver_temperature_read(float *temperature_celsius)
{
    if (temperature_celsius == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (temp_sensor == NULL) {
        ESP_LOGW(TAG, "Temperature sensor not initialized");
        *temperature_celsius = 0.0f;
        return ESP_ERR_INVALID_STATE;
    }

    // Read temperature
    esp_err_t err = temperature_sensor_get_celsius(temp_sensor, temperature_celsius);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to read temperature: %s", esp_err_to_name(err));
        return err;
    }

    return ESP_OK;
}

esp_err_t app_driver_temperature_deinit(void)
{
    if (temp_sensor != NULL) {
        temperature_sensor_disable(temp_sensor);
        temperature_sensor_uninstall(temp_sensor);
        temp_sensor = NULL;
        ESP_LOGI(TAG, "Temperature sensor deinitialized");
    }

    return ESP_OK;
}
