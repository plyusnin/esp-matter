/*
 * Application Driver - Temperature Sensor
 * 
 * Provides access to the ESP32-C6 internal temperature sensor.
 */

#pragma once

#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the internal temperature sensor
 * 
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t app_driver_temperature_init(void);

/**
 * @brief Read the current chip temperature
 * 
 * @param[out] temperature_celsius Pointer to store temperature in Celsius
 * @return ESP_OK on success, error code otherwise
 */
esp_err_t app_driver_temperature_read(float *temperature_celsius);

/**
 * @brief Deinitialize the temperature sensor
 * 
 * @return ESP_OK on success
 */
esp_err_t app_driver_temperature_deinit(void);

#ifdef __cplusplus
}
#endif
