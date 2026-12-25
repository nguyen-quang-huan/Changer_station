#include "SolarMonitor.h"

SolarMonitor::SolarMonitor(Ina3221Sensor& ina, uint8_t inaChannel, float shuntOhms)
  : _ina(ina),
    _inaChannel(inaChannel),
    _shuntOhms(shuntOhms),
    _voltage(0.0f),
    _current(0.0f),
    _power(0.0f),
    _peakPower(0.0f),
    _energyWh(0.0f),
    _lastSampleMs(0) {}

void SolarMonitor::begin() {
  LOG_PRINTF(">> Solar Monitor -> INA3221 CH%d (R=%.3f Ohm, %s)\n",
             _inaChannel, _shuntOhms, _ina.isOnline() ? "ONLINE" : "OFFLINE");
}

void SolarMonitor::resetEnergy() {
  _energyWh = 0.0f;
  _peakPower = _power;
}

bool SolarMonitor::read() {
  unsigned long now = millis();
  if (!_ina.isOnline()) {
    _voltage = 0.0f;
    _current = 0.0f;
    _power   = 0.0f;
    _lastSampleMs = 0;
    return false;
  }

  if (_ina.readChannel(_inaChannel, _voltage, _current, _shuntOhms)) {
    _power = _voltage * _current;
    if (_power > _peakPower) {
      _peakPower = _power;
    }
    if (_lastSampleMs > 0) {
      unsigned long dtMs = now - _lastSampleMs;
      if (dtMs > 0 && dtMs <= 5000UL && _power > 0.0f) {
        _energyWh += _power * (dtMs / 3600000.0f);
      }
    }
    _lastSampleMs = now;
    return true;
  }
  return false;
}
