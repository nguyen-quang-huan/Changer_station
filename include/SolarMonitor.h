#pragma once
#include <Arduino.h>
#include "Config.h"
#include "Ina3221Sensor.h"

class SolarMonitor {
private:
  Ina3221Sensor& _ina;
  uint8_t _inaChannel;
  float _voltage;
  float _current;
  float _power;

public:
  SolarMonitor(Ina3221Sensor& ina, uint8_t inaChannel = INA3221_CH_SOLAR);
  void begin();
  bool read();

  bool isOnline() const { return _ina.isOnline(); }
  float getVoltage() const { return _voltage; }
  float getCurrent() const { return _current; }
  float getPower() const { return _power; }
};