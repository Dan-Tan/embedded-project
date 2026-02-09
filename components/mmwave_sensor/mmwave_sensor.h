#ifndef MMWAVE_SENSOR_H
#define MMWAVE_SENSOR_H

#include <stdint.h>
#include <stdbool.h>
#include "driver/i2c.h"
#include "driver/uart.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @struct sSensorStatus_t
 * @brief sensor status
 */
typedef struct{
  uint8_t workStatus;
  uint8_t workMode;
  uint8_t initStatus;
} mmwave_sensor_status_t;

/**
 * @struct sPrivateData_t
 * @brief speed mode data
 */
typedef struct{
  uint8_t number;
  float speed;
  float range;
  uint32_t energy;
} mmwave_target_data_t;

/**
 * @struct sPwmData_t
 * @brief config pwm data param
 */
typedef struct{
  uint8_t pwm1;
  uint8_t pwm2;
  uint8_t timer;
} mmwave_pwm_data_t;

/**
 * @enum eMode_t
 * @brief sensor work mode
 */
typedef enum{
  MMWAVE_EXIT_MODE  = 0x00,
  MMWAVE_SPEED_MODE = 0x01,
} mmwave_mode_t;

/**
 * @enum eSwitch_t
 * @brief Micromotion detection switch
 */
typedef enum{
  MMWAVE_ON  = 0x01,
  MMWAVE_OFF = 0x00,
} mmwave_switch_t;


typedef struct mmwave_sensor_t* mmwave_sensor_handle_t;

mmwave_sensor_handle_t mmwave_sensor_init_i2c(i2c_port_t port, uint8_t i2c_addr);
mmwave_sensor_handle_t mmwave_sensor_init_uart(uart_port_t port, uint32_t baud, uint8_t rx_pin, uint8_t tx_pin);
void mmwave_sensor_deinit(mmwave_sensor_handle_t handle);

bool mmwave_sensor_begin(mmwave_sensor_handle_t handle);
bool mmwave_sensor_motion_detection(mmwave_sensor_handle_t handle);
void mmwave_sensor_set_sensor_mode(mmwave_sensor_handle_t handle, mmwave_mode_t mode);
bool mmwave_sensor_set_delay(mmwave_sensor_handle_t handle, uint8_t trig, uint16_t keep);
uint8_t mmwave_sensor_get_trig_delay(mmwave_sensor_handle_t handle);
uint16_t mmwave_sensor_get_keep_timeout(mmwave_sensor_handle_t handle);
bool mmwave_sensor_set_detection_range(mmwave_sensor_handle_t handle, uint16_t min, uint16_t max, uint16_t trig);
uint16_t mmwave_sensor_get_trig_range(mmwave_sensor_handle_t handle);
uint16_t mmwave_sensor_get_max_range(mmwave_sensor_handle_t handle);
uint16_t mmwave_sensor_get_min_range(mmwave_sensor_handle_t handle);
bool mmwave_sensor_set_trig_sensitivity(mmwave_sensor_handle_t handle, uint8_t sensitivity);
uint8_t mmwave_sensor_get_trig_sensitivity(mmwave_sensor_handle_t handle);
bool mmwave_sensor_set_keep_sensitivity(mmwave_sensor_handle_t handle, uint8_t sensitivity);
uint8_t mmwave_sensor_get_keep_sensitivity(mmwave_sensor_handle_t handle);
mmwave_sensor_status_t mmwave_sensor_get_status(mmwave_sensor_handle_t handle);
uint8_t mmwave_sensor_get_target_number(mmwave_sensor_handle_t handle);
float mmwave_sensor_get_target_speed(mmwave_sensor_handle_t handle);
float mmwave_sensor_get_target_range(mmwave_sensor_handle_t handle);
uint32_t mmwave_sensor_get_target_energy(mmwave_sensor_handle_t handle);
void mmwave_sensor_get_target_data(mmwave_sensor_handle_t handle, mmwave_target_data_t* target_data);

#ifdef __cplusplus
}
#endif

#endif // MMWAVE_SENSOR_H