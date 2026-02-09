/*!
 * @file DFRobot_C4001.h
 * @brief Define the basic structure of the DFRobot_C4001 class, the implementation of the basic methods
 * @copyright	Copyright (c) 2010 DFRobot Co.Ltd (http://www.dfrobot.com)
 * @license The MIT License (MIT)
 * @author [ZhixinLiu](zhixin.liu@dfrobot.com)
 * @version V1.0
 * @date 2023-02-02
 * @url https://github.com/DFRobot/DFRobot_C4001
 */
#ifndef __DFROBOT_C4001_H__
#define __DFROBOT_C4001_H__

#include <string>
#include <cstdint>
#include "driver/i2c.h"
#include "driver/uart.h"

/**
 * @struct sSensorStatus_t
 * @brief sensor status
 * @note sensor status
 */
typedef struct{
  uint8_t workStatus;
  uint8_t workMode;
  uint8_t initStatus;
}sSensorStatus_t;


/**
 * @struct sPrivateData_t
 * @brief speed mode data
 */
typedef struct{
  uint8_t number;
  float speed;
  float range;
  uint32_t energy;
}sPrivateData_t;

/**
 * @struct sResponseData_t
 * @brief response data
 */
typedef struct{
  bool status;
  float response1;
  float response2;
  float response3;
}sResponseData_t;


/**
 * @struct sPwmData_t
 * @brief config pwm data param
 */
typedef struct{
  uint8_t pwm1;
  uint8_t pwm2;
  uint8_t timer;
}sPwmData_t;

/**
 * @struct sAllData_t
 * @brief sensor return data
 */
typedef struct{
  uint8_t exist;
  sSensorStatus_t sta;
  sPrivateData_t target;
}sAllData_t;

/**
 * @enum eMode_t
 * @brief sensor work mode
 */
typedef enum{
  eExitMode  = 0x00,
  eSpeedMode = 0x01,
}eMode_t;

/**
 * @enum eSwitch_t
 * @brief Micromotion detection switch
 */
typedef enum{
  eON  = 0x01,
  eOFF = 0x00,
}eSwitch_t;

/**
 * @enum eSetMode_t
 * @brief Set parameters for the sensor working status
 */
typedef enum{
  eStartSen   = 0x55,
  eStopSen    = 0x33,
  eResetSen   = 0xCC,
  eRecoverSen = 0xAA,
  eSaveParams = 0x5C,
  eChangeMode = 0x3B,
}eSetMode_t;

class DFRobot_C4001{
public:
#define DEVICE_ADDR_0   0x2A
#define DEVICE_ADDR_1   0x2B
#define TIME_OUT        100     ///< time out
#define I2C_FLAG        0x01
#define UART_FLAG       0x02


#define REG_STATUS              0x00
#define REG_CTRL0               0x01
#define REG_CTRL1               0x02
#define REG_SOFT_VERSION        0x03
#define REG_RESULT_STATUS       0x10
#define REG_TRIG_SENSITIVITY    0x20
#define REG_KEEP_SENSITIVITY    0x21
#define REG_TRIG_DELAY          0x22
#define REG_KEEP_TIMEOUT_L      0x23
#define REG_KEEP_TIMEOUT_H      0x24
#define REG_E_MIN_RANGE_L       0x25
#define REG_E_MIN_RANGE_H       0x26
#define REG_E_MAX_RANGE_L       0x27
#define REG_E_MAX_RANGE_H       0x28
#define REG_E_TRIG_RANGE_L      0x29
#define REG_E_TRIG_RANGE_H      0x2A

#define REG_RESULT_OBJ_MUN      0x10
#define REG_RESULT_RANGE_L      0x11
#define REG_RESULT_RANGE_H      0x12
#define REG_RESULT_SPEED_L      0x13
#define REG_RESULT_SPEED_H      0x14
#define REG_RESULT_ENERGY_L     0x15
#define REG_RESULT_ENERGY_H     0x16
#define REG_CFAR_THR_L          0x20
#define REG_CFAR_THR_H          0x21
#define REG_T_MIN_RANGE_L       0x22
#define REG_T_MIN_RANGE_H       0x23
#define REG_T_MAX_RANGE_L       0x24
#define REG_T_MAX_RANGE_H       0x25
#define REG_MICRO_MOTION        0x26


  #define START_SENSOR    "sensorStart"
  #define STOP_SENSOR     "sensorStop"
  #define SAVE_CONFIG     "saveConfig"
  #define RECOVER_SENSOR  "resetCfg"        ///< factory data reset
  #define RESET_SENSOR    "resetSystem"     ///< RESET_SENSOR
  #define SPEED_MODE      "setRunApp 1"
  #define EXIST_MODE      "setRunApp 0"


  DFRobot_C4001();
  virtual ~DFRobot_C4001();
  uint8_t  uartI2CFlag = 0;

  bool motionDetection(void);
  void setSensor(eSetMode_t mode);
  bool setDelay(uint8_t trig , uint16_t keep);
  uint8_t getTrigDelay(void);
  uint16_t getKeepTimerout(void);
  uint16_t getTrigRange(void);
  uint16_t getMaxRange(void);
  uint16_t getMinRange(void);
  bool setDetectionRange(uint16_t min, uint16_t max, uint16_t trig);
  bool setTrigSensitivity(uint8_t sensitivity);
  bool setKeepSensitivity(uint8_t sensitivity);
  uint8_t getTrigSensitivity(void);
  uint8_t getKeepSensitivity(void);
  sSensorStatus_t getStatus(void);
  bool setIoPolaity(uint8_t value);
  uint8_t getIoPolaity(void);
  bool setPwm(uint8_t pwm1 , uint8_t pwm2, uint8_t timer);
  sPwmData_t getPwm(void);
  bool setSensorMode(eMode_t mode);
  uint8_t getTargetNumber(void);
  float getTargetSpeed(void);
  float getTargetRange(void);
  uint32_t getTargetEnergy(void);
  bool setDetectThres(uint16_t min, uint16_t max, uint16_t thres);
  uint16_t getTMinRange(void);
  uint16_t getTMaxRange(void);
  uint16_t getThresRange(void);
  void setFrettingDetection(eSwitch_t sta);
  eSwitch_t getFrettingDetection(void);

protected:
  sResponseData_t wRCMD(std::string cmd1, uint8_t count);
  void writeCMD(std::string cmd1 , std::string cmd2, uint8_t count);
  sAllData_t anaysisData(uint8_t * data, uint8_t len);
  sResponseData_t anaysisResponse(uint8_t *data, uint8_t len ,uint8_t count);
  bool sensorStop(void);
private:
  uint8_t  _addr;
  uint8_t  _M_Flag = 0;
  sPrivateData_t _buffer;
  virtual void writeReg(uint8_t reg, uint8_t *data, uint8_t len) = 0;
  virtual int16_t readReg(uint8_t reg, uint8_t *data, uint8_t len) = 0;
};

class DFRobot_C4001_I2C:public DFRobot_C4001{
public:
  DFRobot_C4001_I2C(i2c_port_t port, uint8_t addr = DEVICE_ADDR_0);
  bool begin(void);
protected:
  virtual void writeReg(uint8_t reg, uint8_t *data, uint8_t len);
  virtual int16_t readReg(uint8_t reg, uint8_t *data, uint8_t len);
private:
  i2c_port_t _i2c_port;
  uint8_t _I2C_addr;
};

class DFRobot_C4001_UART:public DFRobot_C4001{
public:
  DFRobot_C4001_UART(uart_port_t port, uint32_t baud, uint8_t rxpin, uint8_t txpin);
  bool begin(void);
protected:
  virtual void writeReg(uint8_t reg, uint8_t *data, uint8_t len);
  virtual int16_t readReg(uint8_t reg, uint8_t *data, uint8_t len);
private:
  uart_port_t _uart_port;
  uint32_t _baud;
  uint8_t _rxpin;
  uint8_t _txpin;
};
#endif
