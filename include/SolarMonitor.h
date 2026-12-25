#pragma once
#include <Arduino.h>
#include "Config.h"
#include "Ina3221Sensor.h"

class SolarMonitor {
private:
  Ina3221Sensor& _ina;
  uint8_t _inaChannel;
  float _shuntOhms;
  float _voltage;
  float _current;
  float _power;
  float _peakPower;
  float _energyWh;
  unsigned long _lastSampleMs;

public:
  SolarMonitor(Ina3221Sensor& ina,
               uint8_t inaChannel = INA3221_CH_SOLAR,
               float shuntOhms = INA3221_SHUNT_OHM_SOLAR);
  void begin();
  bool read();
  void resetEnergy();

  bool isOnline() const { return _ina.isOnline(); }
  float getVoltage() const { return _voltage; }
  float getCurrent() const { return _current; }
  float getPower() const { return _power; }
  float getPeakPower() const { return _peakPower; }
  float getEnergyWh() const { return _energyWh; }
};
