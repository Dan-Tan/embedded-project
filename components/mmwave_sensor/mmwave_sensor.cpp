#include "mmwave_sensor.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h" // For vTaskDelay

static const char *TAG = "MMWAVE_SENSOR";

// Correct registers from the DFRobot_C4001.h library for the C4001 (SEN0610) sensor
#define REG_STATUS              0x00
#define REG_CTRL0               0x01
#define REG_CTRL1               0x02
#define REG_SOFT_VERSION        0x03
#define REG_RESULT_STATUS       0x10
#define REG_RESULT_RANGE_L      0x11
#define REG_RESULT_RANGE_H      0x12
#define REG_RESULT_SPEED_L      0x13
#define REG_RESULT_SPEED_H      0x14
#define REG_RESULT_ENERGY_L     0x15
#define REG_RESULT_ENERGY_H     0x16

// Registers for 'Presence Detection' mode
#define REG_E_MIN_RANGE_L       0x25
#define REG_E_MIN_RANGE_H       0x26
#define REG_E_MAX_RANGE_L       0x27
#define REG_E_MAX_RANGE_H       0x28
#define REG_E_TRIG_RANGE_L      0x29
#define REG_E_TRIG_RANGE_H      0x2A

// Commands for REG_CTRL0 and REG_CTRL1
typedef enum {
  eStartSen     = 0x55,
  eStopSen      = 0x33,
  eResetSen     = 0xCC,
  eRecoverSen   = 0xAA,
  eSaveParams   = 0x5C,
  eChangeMode   = 0x3B,
} eSetMode_t;


// Helper functions for I2C communication using ESP-IDF driver
static esp_err_t write_reg(uint8_t reg, const uint8_t *data, size_t len) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MMWAVE_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    if (len > 0) {
        i2c_master_write(cmd, data, len, true);
    }
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(MMWAVE_I2C_PORT, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C write to reg 0x%02X failed: %s", reg, esp_err_to_name(ret));
    }
    return ret;
}

static esp_err_t read_reg(uint8_t reg, uint8_t *data, size_t len) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (MMWAVE_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    
    i2c_master_start(cmd); // Repeated start
    i2c_master_write_byte(cmd, (MMWAVE_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    if (len > 1) {
        i2c_master_read(cmd, data, len - 1, I2C_MASTER_ACK);
    }
    if (len > 0) {
        i2c_master_read_byte(cmd, data + len - 1, I2C_MASTER_NACK);
    }
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(MMWAVE_I2C_PORT, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C read from reg 0x%02X failed: %s", reg, esp_err_to_name(ret));
    }
    return ret;
}

// Corresponds to DFRobot_C4001::setSensor
static esp_err_t set_sensor(eSetMode_t mode) {
    uint8_t temp = mode;
    uint8_t reg = REG_CTRL0;
    int delay_ms = 0;

    switch(mode) {
        case eStartSen:
            reg = REG_CTRL0;
            delay_ms = 200;
            break;
        case eStopSen:
            reg = REG_CTRL0;
            delay_ms = 200;
            break;
        case eResetSen:
            reg = REG_CTRL0;
            delay_ms = 1500;
            break;
        case eSaveParams:
            reg = REG_CTRL1;
            delay_ms = 500;
            break;
        case eRecoverSen:
            reg = REG_CTRL1;
            delay_ms = 800;
            break;
        case eChangeMode:
            reg = REG_CTRL1;
            delay_ms = 1500;
            break;
        default:
            return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret = write_reg(reg, &temp, 1);
    if (ret == ESP_OK && delay_ms > 0) {
        vTaskDelay(delay_ms / portTICK_PERIOD_MS);
    }
    return ret;
}


// Public C-API Implementation
extern "C" {

esp_err_t mmwave_init(void) {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = MMWAVE_I2C_SDA_GPIO,
        .scl_io_num = MMWAVE_I2C_SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master = {
            .clk_speed = 100000 // 100KHz
        }
    };
    esp_err_t ret = i2c_param_config(MMWAVE_I2C_PORT, &conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C param config failed: %s", esp_err_to_name(ret));
        return ret;
    }
    // No need to install driver if already installed
    ret = i2c_driver_install(MMWAVE_I2C_PORT, conf.mode, 0, 0, 0);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "I2C driver install failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "mmWave I2C driver initialized on SDA:%d, SCL:%d, Port:%d", MMWAVE_I2C_SDA_GPIO, MMWAVE_I2C_SCL_GPIO, MMWAVE_I2C_PORT);

    vTaskDelay(500 / portTICK_PERIOD_MS); // Wait for sensor to power up

    // Check sensor presence by reading software version
    uint8_t version;
    ret = read_reg(REG_SOFT_VERSION, &version, 1);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read sensor version. Is the sensor connected and address correct?");
        return ret;
    }
    ESP_LOGI(TAG, "Sensor software version: 0x%02X", version);

    // Start sensor operation
    ESP_LOGI(TAG, "Starting sensor...");
    ret = set_sensor(eStartSen);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start sensor.");
        return ret;
    }

    // Check status
    uint8_t status;
    ret = read_reg(REG_STATUS, &status, 1);
     if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read sensor status after starting.");
        return ret;
    }
    ESP_LOGI(TAG, "Sensor status: 0x%02X. WorkStatus: %d, WorkMode: %d, InitStatus: %d", 
        status, (status & 0x01), (status & 0x02) >> 1, (status & 0x80) >> 7);

    return ESP_OK;
}

bool mmwave_is_presence_detected(void) {
    uint8_t status = 0;
    // Add a small delay, as some I2C devices need time to prepare data for specific registers.
    vTaskDelay(10 / portTICK_PERIOD_MS); 
    esp_err_t err = read_reg(REG_RESULT_STATUS, &status, 1);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read presence status.");
        return false;
    }
    
    ESP_LOGD(TAG, "Raw presence status from REG_RESULT_STATUS: 0x%02X", status);
    // Per DFRobot_C4001::motionDetection, the first bit indicates motion/presence.
    return (status & 0x01);
}

esp_err_t mmwave_set_detection_range(uint16_t min_cm, uint16_t max_cm, uint16_t trigger_cm) {
    // Note: The C4001 sensor in presence detection mode (eExitMode) uses these registers.
    // Ensure the sensor is in the correct mode if issues arise.
    uint8_t data[6];
    data[0] = min_cm & 0xFF;
    data[1] = (min_cm >> 8) & 0xFF;
    data[2] = max_cm & 0xFF;
    data[3] = (max_cm >> 8) & 0xFF;
    data[4] = trigger_cm & 0xFF;
    data[5] = (trigger_cm >> 8) & 0xFF;
    
    esp_err_t err = write_reg(REG_E_MIN_RANGE_L, data, sizeof(data));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to write detection range settings.");
        return err;
    }

    // After setting parameters, they must be saved to take effect and persist.
    ESP_LOGI(TAG, "Detection range sent. Saving parameters to sensor flash...");
    err = set_sensor(eSaveParams);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save parameters.");
        return err;
    }
    
    ESP_LOGI(TAG, "Detection range successfully set and saved.");
    return ESP_OK;
}

} // extern "C"