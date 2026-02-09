/*!
 * @file DFRobot_C4001.cpp
 * @brief Define the basic structure of the DFRobot_C4001 class, the implementation of the basic methods
 * @copyright	Copyright (c) 2010 DFRobot Co.Ltd (http://www.dfrobot.com)
 * @license The MIT License (MIT)
 * @author [ZhixinLiu](zhixin.liu@dfrobot.com)
 * @version V1.0
 * @date 2024-02-02
 * @url https://github.com/DFRobot/DFRobot_C4001
 */
#include "DFRobot_C4001.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h" // Add this include
#include <cstring>
#include <cstdio>
#include <cstdlib>

DFRobot_C4001::DFRobot_C4001(){}
DFRobot_C4001::~DFRobot_C4001(){}

// Helper to convert float to string with precision
static std::string float_to_string(float value, int precision) {
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
    return std::string(buffer);
}

sSensorStatus_t DFRobot_C4001::getStatus(void)
{
  sSensorStatus_t data;
  uint8_t temp[100] = {0};
  uint8_t len = 0;
  if(uartI2CFlag == I2C_FLAG){
    uint8_t status_byte = 0;
    readReg(REG_STATUS, &status_byte, 1);
    data.workStatus = (status_byte & 0x01);
    data.workMode   = (status_byte & 0x02) >> 1;
    data.initStatus = (status_byte & 0x80) >> 7;
  }else{
    sAllData_t allData;
    readReg(0, temp, 100);
    writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
    while(len == 0){
      vTaskDelay(pdMS_TO_TICKS(1000));
      len = readReg(0, temp, 100);
      allData = anaysisData(temp ,len);
    }
    data.workStatus = allData.sta.workStatus;
    data.workMode   = allData.sta.workMode;
    data.initStatus = allData.sta.initStatus;
  }
  return data;
}

bool DFRobot_C4001::motionDetection(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp = 0;
    readReg(REG_RESULT_STATUS, &temp, (uint8_t)1);
    if(temp&0x01){
      return true;
    }
    return false;
  }else{
    static bool old = false;
    uint8_t status = 0;
    uint8_t len = 0;
    uint8_t temp[100] = {0};
    sAllData_t data;
    len = readReg(0, temp, 100);
    data = anaysisData(temp ,len);
    if(data.exist){
      old = (bool)status;
      return (bool)data.exist;
    }else{
      return (bool)old;
    }
  }
}

void DFRobot_C4001::setSensor(eSetMode_t mode)
{
  uint8_t temp = mode;
  if(uartI2CFlag == I2C_FLAG){
    if(mode == eStartSen){
      writeReg(REG_CTRL0, &temp, (uint8_t)1);
      vTaskDelay(pdMS_TO_TICKS(200));  // must timer
    }else if(mode == eStopSen){
      writeReg(REG_CTRL0, &temp, (uint8_t)1);
      vTaskDelay(pdMS_TO_TICKS(200));  // must timer
    }else if(mode == eResetSen){
      writeReg(REG_CTRL0, &temp, (uint8_t)1);
      vTaskDelay(pdMS_TO_TICKS(1500));  // must timer
    }else if(mode == eSaveParams){
      writeReg(REG_CTRL1, &temp, (uint8_t)1);
      vTaskDelay(pdMS_TO_TICKS(500));  // must timer
    }else if(mode == eRecoverSen){
      writeReg(REG_CTRL1, &temp, (uint8_t)1);
      vTaskDelay(pdMS_TO_TICKS(800));  // must timer
    }else if(mode == eChangeMode){
      writeReg(REG_CTRL1, &temp, (uint8_t)1);
      vTaskDelay(pdMS_TO_TICKS(1500));  // must timer
    }
  }else{
    if(mode == eStartSen){
      writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(200));  // must timer
    }else if(mode == eStopSen){
      writeReg(0, (uint8_t *)STOP_SENSOR, strlen(STOP_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(200));  // must timer
    }else if(mode == eResetSen){
      writeReg(0, (uint8_t *)RESET_SENSOR, strlen(RESET_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(1500));  // must timer
    }else if(mode == eSaveParams){
      writeReg(0, (uint8_t *)STOP_SENSOR, strlen(STOP_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(200));  // must timer
      writeReg(0, (uint8_t *)SAVE_CONFIG, strlen(SAVE_CONFIG));
      vTaskDelay(pdMS_TO_TICKS(800));  // must timer
      writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
    }else if(mode == eRecoverSen){
      writeReg(0, (uint8_t *)STOP_SENSOR, strlen(STOP_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(200));
      writeReg(0, (uint8_t *)RECOVER_SENSOR, strlen(RECOVER_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(800));  // must timer
      writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
      vTaskDelay(pdMS_TO_TICKS(500));
    }
  }
}

bool DFRobot_C4001::setSensorMode(eMode_t mode)
{
  if(uartI2CFlag == I2C_FLAG){
    sSensorStatus_t data;
    data = getStatus();
    if(data.workMode == mode){
      return true;
    }else{
      setSensor(eChangeMode);
      data = getStatus();
      if(data.workMode == mode){
        return true;
      }else{
        return false;
      }
    }
  }else{
    sensorStop();
    if(mode == eExitMode){
      writeReg(0, (uint8_t *)EXIST_MODE, strlen(EXIST_MODE));
      vTaskDelay(pdMS_TO_TICKS(50));
    }else{
      writeReg(0, (uint8_t *)SPEED_MODE, strlen(SPEED_MODE));
      vTaskDelay(pdMS_TO_TICKS(50));
    }
    vTaskDelay(pdMS_TO_TICKS(50));
    writeReg(0, (uint8_t *)SAVE_CONFIG, strlen(SAVE_CONFIG));
    vTaskDelay(pdMS_TO_TICKS(500));
    writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
    vTaskDelay(pdMS_TO_TICKS(100));
    return true;
  }
}

bool DFRobot_C4001::setTrigSensitivity(uint8_t sensitivity)
{
  uint8_t temp = sensitivity;
  if(sensitivity > 9){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    writeReg(REG_TRIG_SENSITIVITY, &temp, (uint8_t)1);
    setSensor(eSaveParams);
    return true;
  }else{
    std::string data = "setSensitivity 255 1";
    data[19] = sensitivity + 0x30;
    writeCMD(data, data, (uint8_t)1);
    return true;
  }
}

uint8_t DFRobot_C4001::getTrigSensitivity(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp = 0;
    readReg(REG_TRIG_SENSITIVITY, &temp, (uint8_t)1);
    return temp;
  }else{
    sResponseData_t responseData;
    uint8_t temp[100] = {0};
    readReg(0, temp, 100);
    std::string data = "getSensitivity";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return responseData.response1;
    }
    return 0;
  }
}

bool DFRobot_C4001::setKeepSensitivity(uint8_t sensitivity)
{
  uint8_t temp = sensitivity;
  if(sensitivity > 9){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    writeReg(REG_KEEP_SENSITIVITY, &temp, (uint8_t)1);
    setSensor(eSaveParams);
    return true;
  }else{
    std::string data = "setSensitivity 1 255";
    data[15] = sensitivity + 0x30;
    writeCMD(data, data, (uint8_t)1);
    return true;
  }
}

uint8_t DFRobot_C4001::getKeepSensitivity(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp = 0;
    readReg(REG_KEEP_SENSITIVITY, &temp, (uint8_t)1);
    return temp;
  }else{
    sResponseData_t responseData;
    uint8_t temp[100] = {0};
    readReg(0, temp, 100);
    std::string data = "getSensitivity";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return responseData.response2;
    }
    return 0;
  }
}

bool DFRobot_C4001::setDelay(uint8_t trig , uint16_t keep)
{
  if(trig > 200){
    return false;
  }
  if(keep < 4 || keep > 3000){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[3] = {0};
    temp[0] = trig;
    temp[1] = keep;
    temp[2] = keep>>8;
    writeReg(REG_TRIG_DELAY, temp, (uint8_t)3);
    setSensor(eSaveParams);
    return true;
  }else{
    std::string data = "setLatency ";
    data += float_to_string((float)trig*0.01, 1);
    data += " ";
    data += float_to_string((float)keep*0.5, 1);
    writeCMD(data, data, (uint8_t)1);
    return true;
  }
}

uint8_t DFRobot_C4001::getTrigDelay(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp = 0;
    readReg(REG_TRIG_DELAY, &temp, (uint8_t)1);
    return temp;
  }else{
    sResponseData_t responseData;
    std::string data = "getLatency";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return responseData.response1*100;
    }
    return 0;
  }
}

uint16_t DFRobot_C4001::getKeepTimerout(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[2] = {0};
    readReg(REG_KEEP_TIMEOUT_L, temp, (uint8_t)2);
    return (((uint16_t)temp[1]) << 8) | temp[0];
  }else{
    sResponseData_t responseData;
    std::string data = "getLatency";
    responseData = wRCMD(data, (uint8_t)2);
    if(responseData.status){
      return responseData.response2*2;
    }
    return 0;
  }
}

bool DFRobot_C4001::setDetectionRange(uint16_t min, uint16_t max, uint16_t trig)
{
  if(max < 240 || max > 2000){
    return false;
  }
  if(min < 30 || min > max){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[10] = {0};
    temp[0] = (uint8_t)(min);
    temp[1] = (uint8_t)(min >> 8);
    temp[2] = (uint8_t)(max);
    temp[3] = (uint8_t)(max >> 8);
    temp[4] = (uint8_t)(trig);
    temp[5] = (uint8_t)(trig >> 8);
    writeReg(REG_E_MIN_RANGE_L, temp, (uint8_t)6);
    setSensor(eSaveParams);
    return true;
  }else{
    std::string data1 = "setRange ";
    std::string data2 = "setTrigRange ";
    data1 += float_to_string(((float)min)/100.0, 1);
    data1 += " ";
    data1 += float_to_string(((float)max)/100.0, 1);
    data2 += float_to_string(((float)trig)/100.0, 1);
    writeCMD(data1, data2, (uint8_t)2);
    return true;
  }
}

uint16_t DFRobot_C4001::getTrigRange(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[4] = {0};
    readReg(REG_E_TRIG_RANGE_L, temp, (uint8_t)2);
    return (uint16_t)(temp[0] | ((uint16_t)temp[1]) << 8);
  }else{
    sResponseData_t responseData;
    std::string data = "getTrigRange";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return responseData.response1*100;
    }
    return 0;
  }
}

uint16_t DFRobot_C4001::getMaxRange(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[4] = {0};
    readReg(REG_E_MAX_RANGE_L, temp, (uint8_t)2);
    return (uint16_t)(temp[0] | ((uint16_t)temp[1]) << 8);
  }else{
    sResponseData_t responseData;
    std::string data = "getRange";
    responseData = wRCMD(data, (uint8_t)2);
    if(responseData.status){
      return responseData.response2*100;
    }
    return 0;
  }
}

uint16_t DFRobot_C4001::getMinRange(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[4] = {0};
    readReg(REG_E_MIN_RANGE_L, temp, (uint8_t)2);
    return (uint16_t)(temp[0] | ((uint16_t)temp[1]) << 8);
  }else{
    sResponseData_t responseData;
    std::string data = "getRange";
    responseData = wRCMD(data, (uint8_t)2);
    if(responseData.status){
      return responseData.response1*100;
    }
    return 0;
  }
}

uint8_t DFRobot_C4001::getTargetNumber(void)
{
  static uint8_t flash_number = 0;
  uint8_t temp[10] = {0};
  if(uartI2CFlag == I2C_FLAG){
    readReg(REG_RESULT_OBJ_MUN, temp, (uint8_t)7);
    ESP_LOGI("DFRobot_C4001", "Raw data from REG_RESULT_OBJ_MUN: %02x %02x %02x %02x %02x %02x %02x", temp[0], temp[1], temp[2], temp[3], temp[4], temp[5], temp[6]);
    if(temp[0] == 1){
      flash_number = 0;
      _buffer.number = 1;
      _buffer.range  = (float)( int16_t((uint16_t)(temp[1] | ((uint16_t)temp[2]) << 8))) / 100.0;
      _buffer.speed  = (float)( int16_t((uint16_t)(temp[3] | ((uint16_t)temp[4]) << 8))) / 100.0;
      _buffer.energy = (uint16_t)(temp[5] | ((uint16_t)temp[6]) << 8);
    }else{
      if(flash_number++ > 10){
        _buffer.number = 0;
        _buffer.range  = 0;
        _buffer.speed  = 0;
        _buffer.energy = 0;
      }
    }
    return _buffer.number;
  }else{
    uint8_t len = 0;
    uint8_t temp_buf[100] = {0};
    sAllData_t data;
    len = readReg(0, temp_buf, 100);
    data = anaysisData(temp_buf ,len);
    if(data.target.number != 0){
      flash_number = 0;
      _buffer.number = data.target.number;
      _buffer.range  = data.target.range/100.0;
      _buffer.speed  = data.target.speed/100.0;
      _buffer.energy = data.target.energy;
    }else{
      _buffer.number = 1;
      if(flash_number++ > 10){
        _buffer.number = 0;
        _buffer.range  = 0;
        _buffer.speed  = 0;
        _buffer.energy = 0;
      }
    }
    return data.target.number;
  }
}

float DFRobot_C4001::getTargetSpeed(void)
{
  return _buffer.speed;
}

float DFRobot_C4001::getTargetRange(void)
{
  return _buffer.range;
}

uint32_t DFRobot_C4001::getTargetEnergy(void)
{
  return _buffer.energy;
}

bool DFRobot_C4001::setDetectThres(uint16_t min, uint16_t max, uint16_t thres)
{
  if(max > 2500){
    return false;
  }
  if(min > max){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[10] = {0};
    temp[0] = (uint8_t)(thres);
    temp[1] = (uint8_t)(thres >> 8);
    temp[2] = (uint8_t)(min);
    temp[3] = (uint8_t)(min >> 8);
    temp[4] = (uint8_t)(max);
    temp[5] = (uint8_t)(max >> 8);
    writeReg(REG_CFAR_THR_L, temp, (uint8_t)6);
    setSensor(eSaveParams);
    return true;
  }else{
    std::string data1 = "setRange ";
    std::string data2 = "setThrFactor ";
    data1 += float_to_string(((float)min)/100.0, 1);
    data1 += " ";
    data1 += float_to_string(((float)max)/100.0, 1);
    data2 += std::to_string(thres);
    writeCMD(data1, data2, (uint8_t)2);
    return true;
  }
}

bool DFRobot_C4001::setIoPolaity(uint8_t value)
{
  if(value > 1){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    return true;
  }else{
    std::string data = "setGpioMode 1 ";
    data += std::to_string(value);
    writeCMD(data, data, (uint8_t)1);
    return true;
  }
}

uint8_t DFRobot_C4001::getIoPolaity(void)
{
  if(uartI2CFlag == I2C_FLAG){
    return 0;
  }else{
    sResponseData_t responseData;
    std::string data = "getGpioMode 1";
    responseData = wRCMD(data, (uint8_t)2);
    if(responseData.status){
      return responseData.response2;
    }
    return 0;
  }
}

bool DFRobot_C4001::setPwm(uint8_t pwm1 , uint8_t pwm2, uint8_t timer)
{
  if(pwm1 > 100 || pwm2 > 100){
    return false;
  }
  if(uartI2CFlag == I2C_FLAG){
    return true;
  }else{
    std::string data = "setPwm ";
    data += std::to_string(pwm1);
    data += " ";
    data += std::to_string(pwm2);
    data += " ";
    data += std::to_string(timer);
    writeCMD(data, data, (uint8_t)1);
    return true;
  }
}

sPwmData_t DFRobot_C4001::getPwm(void)
{
  sPwmData_t pwmData;
  memset(&pwmData, 0, sizeof(sPwmData_t));
  if(uartI2CFlag == I2C_FLAG){
    return pwmData;
  }else{
    sResponseData_t responseData;
    std::string data = "getPwm";
    responseData = wRCMD(data, (uint8_t)3);
    if(responseData.status){
      pwmData.pwm1 = responseData.response1;
      pwmData.pwm2 = responseData.response2;
      pwmData.timer = responseData.response3;
    }
    return pwmData;
  }
}

uint16_t DFRobot_C4001::getTMinRange(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[4] = {0};
    readReg(REG_T_MIN_RANGE_L, temp, (uint8_t)2);
    return (uint16_t)(temp[0] | ((uint16_t)temp[1]) << 8);
  }else{
    sResponseData_t responseData;
    std::string data = "getRange";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return responseData.response1*100;
    }
    return 0;
  }
}

uint16_t DFRobot_C4001::getTMaxRange(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[4] = {0};
    readReg(REG_T_MAX_RANGE_L, temp, (uint8_t)2);
    return (uint16_t)(temp[0] | ((uint16_t)temp[1]) << 8);
  }else{
    sResponseData_t responseData;
    std::string data = "getRange";
    responseData = wRCMD(data, (uint8_t)2);
    if(responseData.status){
      return responseData.response2*100;
    }
    return 0;
  }
}

uint16_t DFRobot_C4001::getThresRange(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp[4] = {0};
    readReg(REG_CFAR_THR_L, temp, (uint8_t)2);
    return (uint16_t)(temp[0] | ((uint16_t)temp[1]) << 8);
  }else{
    sResponseData_t responseData;
    std::string data = "getThrFactor";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return responseData.response1;
    }
    return 0;
  }
}

void DFRobot_C4001::setFrettingDetection(eSwitch_t sta)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp = sta;
    writeReg(REG_MICRO_MOTION, &temp, (uint8_t)1);
    setSensor(eSaveParams);
  }else{
    std::string data = "setMicroMotion ";
    data += std::to_string(sta);
    writeCMD(data, data, (uint8_t)1);
  }
}

eSwitch_t DFRobot_C4001::getFrettingDetection(void)
{
  if(uartI2CFlag == I2C_FLAG){
    uint8_t temp = 0;
    readReg(REG_MICRO_MOTION, &temp, (uint8_t)1);
    return (eSwitch_t)temp;
  }else{
    sResponseData_t responseData;
    std::string data = "getMicroMotion";
    responseData = wRCMD(data, (uint8_t)1);
    if(responseData.status){
      return (eSwitch_t)responseData.response1;
    }
    return (eSwitch_t)0;
  }
}

sResponseData_t DFRobot_C4001::anaysisResponse(uint8_t *data, uint8_t len ,uint8_t count)
{
  sResponseData_t responseData;
  memset(&responseData, 0, sizeof(responseData));
  const char* resp_start = (const char*)data;

  // Find "Res"
  const char* res_ptr = strstr(resp_start, "Res");
  if (res_ptr == nullptr) {
      responseData.status = false;
      return responseData;
  }

  responseData.status = true;
  const char* current_ptr = res_ptr;

  float* responses[] = {&responseData.response1, &responseData.response2, &responseData.response3};
  int response_idx = 0;

  while( (current_ptr = strchr(current_ptr, ' ')) != nullptr && response_idx < count) {
      current_ptr++; // Move past the space
      responses[response_idx++][0] = atof(current_ptr);
  }

  return responseData;
}

sAllData_t DFRobot_C4001::anaysisData(uint8_t * data, uint8_t len)
{
  sAllData_t allData;
  memset(&allData, 0, sizeof(sAllData_t));

  char* data_str = (char*)data;
  char* start_ptr = strchr(data_str, '$');

  if(start_ptr == nullptr) {
    return allData;
  }

  if(0 == strncmp(start_ptr, "$DFHPD", strlen("$DFHPD"))){
    allData.sta.workMode = eExitMode;
    allData.sta.workStatus = 1;
    allData.sta.initStatus = 1;
    if(start_ptr[7] == '1'){
      allData.exist = 1;
    }else{
      allData.exist = 0;
    }
  } else if (0 == strncmp(start_ptr, "$DFDMD", strlen("$DFDMD"))) {
    allData.sta.workMode = eSpeedMode;
    allData.sta.workStatus = 1;
    allData.sta.initStatus = 1;

    char* mutable_data = strdup(start_ptr);
    char *token;
    char *parts[10];
    int index = 0;
    token = strtok(mutable_data, ",");
    while (token != NULL && index < 10) {
      parts[index++] = token;
      token = strtok(NULL, ",");
    }

    if(index > 5) {
        allData.target.number = atoi(parts[1]);
        allData.target.range = atof(parts[3]) * 100;
        allData.target.speed = atof(parts[4]) * 100;
        allData.target.energy = atof(parts[5]);
    }
    free(mutable_data);
  }
  return allData;
}

sResponseData_t DFRobot_C4001::wRCMD(std::string cmd1, uint8_t count)
{
  uint8_t len = 0;
  uint8_t temp[200] = {0};
  sResponseData_t responseData;
  sensorStop();
  writeReg(0, (uint8_t *)cmd1.c_str(), cmd1.length());
  vTaskDelay(pdMS_TO_TICKS(100));
  len = readReg(0, temp, 200);
  responseData = anaysisResponse(temp, len, count);
  vTaskDelay(pdMS_TO_TICKS(100));
  writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
  vTaskDelay(pdMS_TO_TICKS(100));
  return responseData;
}

void DFRobot_C4001::writeCMD(std::string cmd1 , std::string cmd2, uint8_t count)
{
  sensorStop();
  writeReg(0, (uint8_t *)cmd1.c_str(), cmd1.length());
  vTaskDelay(pdMS_TO_TICKS(100));
  if(count > 1){
    vTaskDelay(pdMS_TO_TICKS(100));
    writeReg(0, (uint8_t *)cmd2.c_str(), cmd2.length());
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  writeReg(0, (uint8_t *)SAVE_CONFIG, strlen(SAVE_CONFIG));
  vTaskDelay(pdMS_TO_TICKS(100));
  writeReg(0, (uint8_t *)START_SENSOR, strlen(START_SENSOR));
  vTaskDelay(pdMS_TO_TICKS(100));
}

bool DFRobot_C4001::sensorStop(void)
{
  uint8_t len = 0;
  uint8_t temp[200] = {0};
  writeReg(0, (uint8_t *)STOP_SENSOR, strlen(STOP_SENSOR));
  vTaskDelay(pdMS_TO_TICKS(1000));
  len = readReg(0, temp, 200);
  while(1){
    if(len != 0){
      if (strstr((const char *)temp, "sensorStop") != NULL) {
        return true;
      }
    }
    memset(temp, 0, 200);
    vTaskDelay(pdMS_TO_TICKS(400));
    writeReg(0, (uint8_t *)STOP_SENSOR, strlen(STOP_SENSOR));
    len = readReg(0, temp, 200);
  }
}

DFRobot_C4001_I2C::DFRobot_C4001_I2C(i2c_port_t port, uint8_t addr)
{
  this->_i2c_port = port;
  this->_I2C_addr = addr;
  uartI2CFlag = I2C_FLAG;
}

bool DFRobot_C4001_I2C::begin()
{
    esp_err_t ret;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, ( _I2C_addr << 1 ) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);
    ret = i2c_master_cmd_begin(_i2c_port, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return ret == ESP_OK;
}

void DFRobot_C4001_I2C::writeReg(uint8_t reg, uint8_t *data, uint8_t len)
{
  i2c_cmd_handle_t cmd = i2c_cmd_link_create();
  i2c_master_start(cmd);
  i2c_master_write_byte(cmd, (this->_I2C_addr << 1) | I2C_MASTER_WRITE, true);
  i2c_master_write_byte(cmd, reg, true);
  i2c_master_write(cmd, data, len, true);
  i2c_master_stop(cmd);
  i2c_master_cmd_begin(this->_i2c_port, cmd, 1000 / portTICK_PERIOD_MS);
  i2c_cmd_link_delete(cmd);
}

int16_t DFRobot_C4001_I2C::readReg(uint8_t reg, uint8_t *data, uint8_t len)
{
  esp_err_t ret = i2c_master_write_read_device(this->_i2c_port, this->_I2C_addr, &reg, 1, data, len, 1000 / portTICK_PERIOD_MS);
  if (ret == ESP_OK) {
    return len;
  }
  return -1;
}

DFRobot_C4001_UART::DFRobot_C4001_UART(uart_port_t port, uint32_t baud, uint8_t rxpin, uint8_t txpin)
{
    this->_uart_port = port;
    this->_baud = baud;
    this->_rxpin = rxpin;
    this->_txpin = txpin;
    uartI2CFlag = UART_FLAG;
}

bool DFRobot_C4001_UART::begin()
{
    uart_config_t uart_config = {
        .baud_rate = (int)this->_baud,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_APB,
    };
    uart_driver_install(this->_uart_port, 256 * 2, 0, 0, NULL, 0);
    uart_param_config(this->_uart_port, &uart_config);
    uart_set_pin(this->_uart_port, this->_txpin, this->_rxpin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    return true;
}

void DFRobot_C4001_UART::writeReg(uint8_t reg, uint8_t *data, uint8_t len)
{
  (void)reg; // reg is not used in UART mode for this library
  uart_write_bytes(this->_uart_port, (const char*)data, len);
}

int16_t DFRobot_C4001_UART::readReg(uint8_t reg, uint8_t *data, uint8_t len)
{
  (void)reg; // reg is not used in UART mode for this library
  return uart_read_bytes(this->_uart_port, data, len, pdMS_TO_TICKS(TIME_OUT));
}
