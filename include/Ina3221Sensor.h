#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "Config.h"

class Ina3221Sensor {
private:
  TwoWire& _wire;
  uint8_t _addr;
  bool _online;
  uint8_t _consecutiveErrors;
  uint16_t _manufacturerId;
  uint16_t _dieId;

  bool readRegister16(uint8_t reg, uint16_t& value);
  bool writeRegister16(uint8_t reg, uint16_t value);

public:
  Ina3221Sensor(TwoWire& wire = Wire, uint8_t addr = INA3221_ADDR);
  virtual ~Ina3221Sensor() = default;

  virtual bool begin();
  virtual bool reconnect();
  static void recoverI2CBus(uint8_t sdaPin = PIN_I2C_SDA, uint8_t sclPin = PIN_I2C_SCL);

  virtual bool readChannel(uint8_t channel, float& voltage, float& current, float shuntOhms = 0.10f);
  virtual bool readChannelSigned(uint8_t channel, float& voltage, float& currentSigned, float shuntOhms = 0.10f);

  virtual bool isOnline() const { return _online; }
  uint8_t getErrorCount() const { return _consecutiveErrors; }
  uint16_t getManufacturerId() const { return _manufacturerId; }
  uint16_t getDieId() const { return _dieId; }
};
