#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "Config.h"

class Ina3221Sensor {
private:
  TwoWire& _wire;
  uint8_t _addr;
  bool _online;

  bool readRegister16(uint8_t reg, uint16_t& value);

public:
  Ina3221Sensor(TwoWire& wire = Wire, uint8_t addr = INA3221_ADDR);
  bool begin();
  bool readChannel(uint8_t channel, float& voltage, float& current);
  bool isOnline() const { return _online; }
};