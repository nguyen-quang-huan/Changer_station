#include "BatterySlot.h"

BatterySlot::BatterySlot(uint8_t id, uint8_t relayPin, Ina3221Sensor& ina, uint8_t inaChannel)
  : _id(id),
    _relayPin(relayPin),
    _ina(ina),
    _inaChannel(inaChannel),
    _voltage(0.0f),
    _current(0.0f),
    _temperature(0.0f),
    _relayActive(false),
    _inaOnline(false),
    _manualPaused(false),
    _isWakePulsing(false),
    _status(STATUS_EMPTY),
    _fault(FAULT_NONE),
    _fullTimer(0),
    _standbyTimer(0),
    _relayStartTime(0),
    _lastEnergyMs(0),
    _sessionMah(0.0f),
    _sessionWh(0.0f),
    _overVoltCount(0),
    _overTempCount(0),
    _safeRecoverCount(0),
    _noLoadCount(0) {}

void BatterySlot::begin() {
  pinMode(_relayPin, OUTPUT);
  digitalWrite(_relayPin, RELAY_OFF);
  _relayActive = false;

  LOG_PRINTF(">> Slot %d -> INA3221 CH%d (%s) | Control Pin: G%d\n",
             _id, _inaChannel, _ina.isOnline() ? "ONLINE" : "OFFLINE", _relayPin);
}

bool BatterySlot::readPower() {
  if (!_ina.isOnline()) {
    _voltage = 0.0f;
    _current = 0.0f;
    return false;
  }
  return _ina.readChannel(_inaChannel, _voltage, _current);
}

void BatterySlot::setTemperature(float t) {
  if (t > -10.0f && t < 85.0f) {
    _temperature = t;
  }
}

bool BatterySlot::setRelay(bool enable, bool isManual) {
  if (!enable) {
    _relayActive = false;
    digitalWrite(_relayPin, RELAY_OFF);
    _noLoadCount = 0;
    _fullTimer = 0;
    _standbyTimer = 0;
    _relayStartTime = 0;
    _lastEnergyMs = 0;
    if (isManual) _manualPaused = true;

    _status = (_voltage >= BATTERY_PRESENT_V) ? STATUS_STANDBY : STATUS_EMPTY;
    if (_voltage <= SAFE_RECOVER_V) {
      _fault = FAULT_NONE;
      _overVoltCount = 0;
    }
    return true;
  }

  if (!_ina.isOnline()) {
    LOG_PRINTF("[KHE %d] TU CHOI BAT: Cam bien INA3221 dang offline!\n", _id);
    return false;
  }

  if (_status == STATUS_FAULT || _voltage > HARD_MAX_VOLTAGE || _temperature > HARD_MAX_TEMP) {
    LOG_PRINTF("[KHE %d] TU CHOI BAT: Qua nguong an toan (V=%.3fV, T=%.1fC)!\n",
               _id, _voltage, _temperature);
    _relayActive = false;
    digitalWrite(_relayPin, RELAY_OFF);
    return false;
  }

  if (!_relayActive && _voltage < BATTERY_PRESENT_V) {
    LOG_PRINTF("[KHE %d] TU CHOI BAT: KHAY KHONG CO PIN (V=%.3fV < %.2fV)!\n",
               _id, _voltage, BATTERY_PRESENT_V);
    _relayActive = false;
    digitalWrite(_relayPin, RELAY_OFF);
    _status = STATUS_EMPTY;
    return false;
  }

  if (isManual) _manualPaused = false;
  _relayActive = true;
  _relayStartTime = millis();
  _lastEnergyMs = _relayStartTime;
  digitalWrite(_relayPin, RELAY_ON);
  _status = STATUS_CHARGING;
  _fullTimer = 0;
  _standbyTimer = 0;
  _noLoadCount = 0;
  LOG_PRINTF("[KHE %d] BAT SAC (Pin V=%.3fV, I=%.3fA)\n", _id, _voltage, _current);
  return true;
}

void BatterySlot::updateStateMachine() {
  if (!_ina.isOnline()) {
    setRelay(false);
    _status = STATUS_EMPTY;
    _fault = FAULT_NONE;
    return;
  }

  unsigned long now = millis();

  // 1. BẢO VỆ QUÁ ÁP[cite: 7]
  if (_voltage > HARD_MAX_VOLTAGE) {
    _overVoltCount++;
    if (_overVoltCount >= 3) {
      if (_relayActive) {
        setRelay(false);
        LOG_PRINTF("[KHE %d] CANH BAO QUA AP (V=%.3fV) -> NGAT SAC!\n", _id, _voltage);
      }
      _status = STATUS_FAULT;
      _fault = FAULT_OVER_VOLTAGE;
      _safeRecoverCount = 0;
      return;
    }
  } else {
    _overVoltCount = 0;
  }

  // 2. BẢO VỆ QUÁ NHIỆT[cite: 7]
  if (_temperature > HARD_MAX_TEMP) {
    _overTempCount++;
    if (_overTempCount >= 4) {
      if (_relayActive) {
        setRelay(false);
        LOG_PRINTF("[KHE %d] CANH BAO QUA NHIET (T=%.1fC) -> NGAT SAC!\n", _id, _temperature);
      }
      _status = STATUS_FAULT;
      _fault = FAULT_OVER_TEMP;
      _safeRecoverCount = 0;
      return;
    }
  } else {
    _overTempCount = 0;
  }

  // 3. TỰ ĐỘNG PHỤC HỒI TỪ FAULT[cite: 7]
  if (_status == STATUS_FAULT || _fault != FAULT_NONE) {
    if (!_relayActive && _voltage <= SAFE_RECOVER_V && _temperature <= SAFE_RECOVER_TEMP) {
      _safeRecoverCount++;
      if (_safeRecoverCount >= 2) {
        resetFault();
        LOG_PRINTF("[KHE %d] THONG SO AN TOAN (V=%.3fV, T=%.1fC) -> DA XOA LOI!\n",
                   _id, _voltage, _temperature);
      }
    } else {
      _safeRecoverCount = 0;
    }
    return;
  }

  // 4. PHÁT HIỆN RÚT PIN HOẶC HỞ TIẾP XÚC KHI ĐANG SẠC (Ân hạn 2.0s)[cite: 7]
  if (_relayActive) {
    bool gracePeriodOver = (_relayStartTime > 0 && (now - _relayStartTime >= 2000UL));

    if (gracePeriodOver && _voltage < BATTERY_PRESENT_V) {
      LOG_PRINTF("[KHE %d] DA RUT PIN (V=%.3fV) -> NGAT SAC!\n", _id, _voltage);
      setRelay(false);
      _status = STATUS_EMPTY;
      return;
    }

    if (gracePeriodOver && _current < MIN_CHARGE_LOAD_I && _voltage < 4.10f) {
      _noLoadCount++;
      if (_noLoadCount >= 5) {
        LOG_PRINTF("[KHE %d] HO TIEP XUC / KHONG DONG TAI (V=%.3fV, I=%.3fA) -> TAM DUNG!\n",
                   _id, _voltage, _current);
        setRelay(false, true);
        _noLoadCount = 0;
        return;
      }
    } else {
      _noLoadCount = 0;
    }
  } else {
    _noLoadCount = 0;
  }

  // 5. MÁY TRẠNG THÁI VẬN HÀNH (CHỐT ĐẦY PIN & TỰ ĐỘNG SẠC)[cite: 7]
  if (_relayActive) {
    _status = STATUS_CHARGING;
    if (_current > 0.0f && _lastEnergyMs > 0 && now > _lastEnergyMs) {
      float dtHours = (now - _lastEnergyMs) / 3600000.0f;
      _sessionMah += (_current * 1000.0f) * dtHours;
      _sessionWh  += (_voltage * _current) * dtHours;
    }
    _lastEnergyMs = now;
    bool gracePeriodOver = (_relayStartTime > 0 && (now - _relayStartTime >= 2000UL));

    if (gracePeriodOver && _voltage >= FULL_CHARGE_V && _current <= FULL_CHARGE_I) {
      if (_fullTimer == 0) {
        _fullTimer = now;
      } else if (now - _fullTimer >= FULL_TIME_MS) {
        setRelay(false);
        _status = STATUS_FULL;
        _fullTimer = 0;
        LOG_PRINTF("[KHE %d] PIN DA DAY (V=%.3fV, I=%.3fA) -> NGAT VA KHOA SAC!\n",
                   _id, _voltage, _current);
      }
    } else {
      _fullTimer = 0;
    }
  } else {
    _fullTimer = 0;
    _lastEnergyMs = 0;
    digitalWrite(_relayPin, RELAY_OFF);

    if (_voltage < BATTERY_PRESENT_V) {
      _status = STATUS_EMPTY;
      _manualPaused = false;
      _standbyTimer = 0;
      _sessionMah = 0.0f;
      _sessionWh = 0.0f;
    } else if (_status != STATUS_FULL) {
      _status = STATUS_STANDBY;
      if (!_manualPaused && _voltage < FULL_CHARGE_V && _temperature <= SAFE_RECOVER_TEMP) {
        if (_standbyTimer == 0) {
          _standbyTimer = now;
        } else if (now - _standbyTimer >= AUTO_CHARGE_MS) {
          setRelay(true);
        }
      } else {
        _standbyTimer = 0;
      }
    }
  }
}

void BatterySlot::resetFault() {
  _fault = FAULT_NONE;
  _overVoltCount = 0;
  _overTempCount = 0;
  _safeRecoverCount = 0;
  _noLoadCount = 0;
  _standbyTimer = 0;
  _status = (_voltage >= BATTERY_PRESENT_V) ? STATUS_STANDBY : STATUS_EMPTY;
}

const char* BatterySlot::getStatusText() const {
  if (!_ina.isOnline()) return "LOI CAM BIEN";
  if (_manualPaused && _status == STATUS_STANDBY) return "TAM DUNG";
  switch (_status) {
    case STATUS_EMPTY:    return "TRONG";
    case STATUS_STANDBY:  return "CHO SAC";
    case STATUS_CHARGING: return "DANG SAC";
    case STATUS_FULL:     return "DAY PIN";
    case STATUS_FAULT:
      if (_fault == FAULT_OVER_VOLTAGE) return "QUA AP!";
      if (_fault == FAULT_OVER_TEMP)    return "QUA NHIET!";
      return "LOI!";
    default:              return "CHO";
  }
}