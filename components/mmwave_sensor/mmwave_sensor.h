#ifndef MMWAVE_SENSOR_H
#define MMWAVE_SENSOR_H

#include "esp_err.h"
#include <stdbool.h>

// Define GPIOs for I2C for mmWave sensor communication
#define MMWAVE_I2C_SDA_GPIO 21
#define MMWAVE_I2C_SCL_GPIO 4
#define MMWAVE_I2C_ADDR     0x2B
#define MMWAVE_I2C_PORT     I2C_NUM_0

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes the mmWave sensor and I2C peripheral.
 * 
 * @return ESP_OK on success, or an error code.
 */
esp_err_t mmwave_init(void);

/**
 * @brief Checks if human presence is detected by the sensor.
 * 
 * @return true if presence is detected, false otherwise.
 */
bool mmwave_is_presence_detected(void);

/**
 * @brief Sets the sensor's detection range.
 * 
 * @param min_cm Minimum detection distance in centimeters.
 * @param max_cm Maximum detection distance in centimeters.
 * @param trigger_cm Trigger distance in centimeters.
 * @return ESP_OK on success, or an error code.
 */
esp_err_t mmwave_set_detection_range(uint16_t min_cm, uint16_t max_cm, uint16_t trigger_cm);

// Add other function prototypes for configuration as needed, e.g.:
// esp_err_t mmwave_set_sensitivity(uint8_t sens);
// esp_err_t mmwave_set_delay(uint16_t trig_delay, uint16_t keep_delay);

#ifdef __cplusplus
}
#endif

#endif // MMWAVE_SENSOR_H
