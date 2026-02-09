#include "mmwave_sensor.h"
#include "DFRobot_C4001.h"
#include <stdlib.h>
#include <cstring>

struct mmwave_sensor_t {
    DFRobot_C4001* sensor;
};

mmwave_sensor_handle_t mmwave_sensor_init_i2c(i2c_port_t port, uint8_t i2c_addr) {
    mmwave_sensor_handle_t handle = (mmwave_sensor_handle_t)malloc(sizeof(struct mmwave_sensor_t));
    if (handle == NULL) {
        return NULL;
    }
    handle->sensor = new DFRobot_C4001_I2C(port, i2c_addr);
    if (handle->sensor == NULL) {
        free(handle);
        return NULL;
    }
    return handle;
}

mmwave_sensor_handle_t mmwave_sensor_init_uart(uart_port_t port, uint32_t baud, uint8_t rx_pin, uint8_t tx_pin) {
    mmwave_sensor_handle_t handle = (mmwave_sensor_handle_t)malloc(sizeof(struct mmwave_sensor_t));
    if (handle == NULL) {
        return NULL;
    }
    handle->sensor = new DFRobot_C4001_UART(port, baud, rx_pin, tx_pin);
    if (handle->sensor == NULL) {
        free(handle);
        return NULL;
    }
    return handle;
}

void mmwave_sensor_deinit(mmwave_sensor_handle_t handle) {
    if (handle) {
        if (handle->sensor) {
            delete handle->sensor;
        }
        free(handle);
    }
}

bool mmwave_sensor_begin(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        // The real begin is now part of the constructor in the C++ classes
        // This function can be used for a presence check
        if (handle->sensor->uartI2CFlag == I2C_FLAG) {
             DFRobot_C4001_I2C* i2c_sensor = static_cast<DFRobot_C4001_I2C*>(handle->sensor);
             return i2c_sensor->begin();
        } else {
             DFRobot_C4001_UART* uart_sensor = static_cast<DFRobot_C4001_UART*>(handle->sensor);
             return uart_sensor->begin();
        }
    }
    return false;
}


bool mmwave_sensor_motion_detection(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->motionDetection();
    }
    return false;
}

void mmwave_sensor_set_sensor_mode(mmwave_sensor_handle_t handle, mmwave_mode_t mode) {
    if (handle && handle->sensor) {
        handle->sensor->setSensorMode((eMode_t)mode);
    }
}

bool mmwave_sensor_set_delay(mmwave_sensor_handle_t handle, uint8_t trig, uint16_t keep) {
    if (handle && handle->sensor) {
        return handle->sensor->setDelay(trig, keep);
    }
    return false;
}

uint8_t mmwave_sensor_get_trig_delay(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTrigDelay();
    }
    return 0;
}

uint16_t mmwave_sensor_get_keep_timeout(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getKeepTimerout();
    }
    return 0;
}

bool mmwave_sensor_set_detection_range(mmwave_sensor_handle_t handle, uint16_t min, uint16_t max, uint16_t trig) {
    if (handle && handle->sensor) {
        return handle->sensor->setDetectionRange(min, max, trig);
    }
    return false;
}

uint16_t mmwave_sensor_get_trig_range(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTrigRange();
    }
    return 0;
}

uint16_t mmwave_sensor_get_max_range(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getMaxRange();
    }
    return 0;
}

uint16_t mmwave_sensor_get_min_range(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getMinRange();
    }
    return 0;
}

bool mmwave_sensor_set_trig_sensitivity(mmwave_sensor_handle_t handle, uint8_t sensitivity) {
    if (handle && handle->sensor) {
        return handle->sensor->setTrigSensitivity(sensitivity);
    }
    return false;
}

uint8_t mmwave_sensor_get_trig_sensitivity(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTrigSensitivity();
    }
    return 0;
}

bool mmwave_sensor_set_keep_sensitivity(mmwave_sensor_handle_t handle, uint8_t sensitivity) {
    if (handle && handle->sensor) {
        return handle->sensor->setKeepSensitivity(sensitivity);
    }
    return false;
}

uint8_t mmwave_sensor_get_keep_sensitivity(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getKeepSensitivity();
    }
    return 0;
}

mmwave_sensor_status_t mmwave_sensor_get_status(mmwave_sensor_handle_t handle) {
    mmwave_sensor_status_t status;
    memset(&status, 0, sizeof(mmwave_sensor_status_t));
    if (handle && handle->sensor) {
        sSensorStatus_t cpp_status = handle->sensor->getStatus();
        status.workStatus = cpp_status.workStatus;
        status.workMode = cpp_status.workMode;
        status.initStatus = cpp_status.initStatus;
    }
    return status;
}

uint8_t mmwave_sensor_get_target_number(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTargetNumber();
    }
    return 0;
}

float mmwave_sensor_get_target_speed(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTargetSpeed();
    }
    return 0.0;
}

float mmwave_sensor_get_target_range(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTargetRange();
    }
    return 0.0;
}

uint32_t mmwave_sensor_get_target_energy(mmwave_sensor_handle_t handle) {
    if (handle && handle->sensor) {
        return handle->sensor->getTargetEnergy();
    }
    return 0;
}

void mmwave_sensor_get_target_data(mmwave_sensor_handle_t handle, mmwave_target_data_t* target_data)
{
    if (handle && handle->sensor && target_data) {
        target_data->number = handle->sensor->getTargetNumber();
        target_data->range = handle->sensor->getTargetRange();
        target_data->speed = handle->sensor->getTargetSpeed();
        target_data->energy = handle->sensor->getTargetEnergy();
    }
}