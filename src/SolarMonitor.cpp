#include "SolarMonitor.h"

SolarMonitor::SolarMonitor(Ina3221Sensor& ina, uint8_t inaChannel)
  : _ina(ina), _inaChannel(inaChannel), _voltage(0.0f), _current(0.0f), _power(0.0f) {}

void SolarMonitor::begin() {
  LOG_PRINTF(">> Solar Monitor -> INA3221 CH%d (%s)\n",
             _inaChannel, _ina.isOnline() ? "ONLINE" : "OFFLINE");
}

bool SolarMonitor::read() {
  if (!_ina.isOnline()) {
    _voltage = 0.0f;
    _current = 0.0f;
    _power   = 0.0f;
    return false;
  }

  if (_ina.readChannel(_inaChannel, _voltage, _current)) {
    _power = _voltage * _current;
    return true;
  }
  return false;
}