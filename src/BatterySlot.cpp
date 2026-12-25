#include "BatterySlot.h"
#include "EventLog.h"

BatterySlot::BatterySlot(uint8_t id, uint8_t relayPin, Ina3221Sensor& ina,
                         uint8_t inaChannel, float shuntOhms)
  : _id(id),
    _relayPin(relayPin),
    _ina(ina),
    _inaChannel(inaChannel),
    _shuntOhms(shuntOhms),
    _voltage(0.0f),
    _current(0.0f),
    _temperature(0.0f),
    _relayActive(false),
    _manualPaused(false),
    _tempValid(false),
    _tempEverSeen(false),
    _isWakePulsing(false),
    _wakeRelayHigh(false),
    _status(STATUS_EMPTY),
    _fault(FAULT_NONE),
    _fullTimer(0),
    _standbyTimer(0),
    _relayStartTime(0),
    _lastTempUpdateMs(0),
    _lastEnergyMs(0),
    _chargeMsAccum(0),
    _wakePhaseStartMs(0),
    _chargedMah(0.0f),
    _chargedWh(0.0f),
    _chargeSeconds(0),
    _overVoltCount(0),
    _overCurrCount(0),
    _overTempCount(0),
    _safeRecoverCount(0),
    _noLoadCount(0),
    _i2cFailCount(0),
    _tempFailCount(0),
    _wakeAttempts(0) {}

void BatterySlot::begin() {
  pinMode(_relayPin, OUTPUT);
  digitalWrite(_relayPin, RELAY_OFF);
  _relayActive = false;

  LOG_PRINTF(">> Slot %d -> INA3221 CH%d (R=%.3f Ohm, %s) | Relay: GPIO%d\n",
             _id, _inaChannel, _shuntOhms,
             _ina.isOnline() ? "ONLINE" : "OFFLINE", _relayPin);
}

void BatterySlot::cutRelayImmediate() {
  _relayActive = false;
  _isWakePulsing = false;
  _wakeRelayHigh = false;
  digitalWrite(_relayPin, RELAY_OFF);
  _noLoadCount = 0;
  _fullTimer = 0;
  _standbyTimer = 0;
  _relayStartTime = 0;
  _lastEnergyMs = 0;
}

void BatterySlot::resetSessionMetrics() {
  _chargedMah = 0.0f;
  _chargedWh = 0.0f;
  _chargeSeconds = 0;
  _chargeMsAccum = 0;
  _lastEnergyMs = 0;
}

void BatterySlot::updateEnergy(unsigned long now) {
  if (!_relayActive || _isWakePulsing) {
    _lastEnergyMs = 0;
    return;
  }
  if (_lastEnergyMs == 0) {
    _lastEnergyMs = now;
    return;
  }
  unsigned long dtMs = now - _lastEnergyMs;
  _lastEnergyMs = now;
  if (dtMs == 0 || dtMs > 5000UL) return;

  if (_current > 0.0f) {
    float dtHours = dtMs / 3600000.0f;
    _chargedMah += (_current * 1000.0f) * dtHours;
    _chargedWh  += (_voltage * _current) * dtHours;
  }
  _chargeMsAccum += dtMs;
  if (_chargeMsAccum >= 1000UL) {
    _chargeSeconds += _chargeMsAccum / 1000UL;
    _chargeMsAccum %= 1000UL;
  }
}

bool BatterySlot::readPower() {
  if (!_ina.isOnline()) {
    _voltage = 0.0f;
    _current = 0.0f;
    if (_i2cFailCount < 255) _i2cFailCount++;
    return false;
  }

  float v = 0.0f;
  float i = 0.0f;
  if (_ina.readChannel(_inaChannel, v, i, _shuntOhms)) {
    _voltage = v;
    _current = i;
    _i2cFailCount = 0;
    return true;
  }

  if (_i2cFailCount < 255) _i2cFailCount++;
  return false;
}

void BatterySlot::setTemperature(float t) {
  if (t > -10.0f && t < 85.0f) {
    _temperature = t;
    _tempValid = true;
    _tempEverSeen = true;
    _tempFailCount = 0;
    _lastTempUpdateMs = millis();
  } else {
    markTemperatureError();
  }
}

void BatterySlot::markTemperatureError() {
  if (_tempFailCount < 255) _tempFailCount++;
  if (_tempFailCount >= 3) {
    _tempValid = false;
  }
}

bool BatterySlot::setRelay(bool enable, bool isManual) {
  if (!enable) {
    cutRelayImmediate();
    if (isManual) _manualPaused = true;

    if (_status != STATUS_FAULT) {
      _status = (_voltage >= BATTERY_PRESENT_V) ? STATUS_STANDBY : STATUS_EMPTY;
    }
    return true;
  }

  if (!isOnline()) {
    EventLog::add("[KHE %d] Tu choi bat: INA3221 offline!", _id);
    return false;
  }

  bool tempUnsafe = (_tempValid && _temperature > HARD_MAX_TEMP);
  bool tempRequiredMissing = ((REQUIRE_TEMP_SENSOR || _tempEverSeen) && !_tempValid);

  if (_status == STATUS_FAULT || _voltage > HARD_MAX_VOLTAGE ||
      _current > HARD_MAX_CURRENT || tempUnsafe || tempRequiredMissing) {
    EventLog::add("[KHE %d] Tu choi bat: Qua nguong an toan (V=%.2fV T=%.1fC)!",
                  _id, _voltage, _temperature);
    cutRelayImmediate();
    return false;
  }

  if (!_relayActive && _voltage < BATTERY_PRESENT_V) {
    EventLog::add("[KHE %d] Tu choi bat: Khong co pin (V=%.2fV < %.2fV)!",
                  _id, _voltage, BATTERY_PRESENT_V);
    cutRelayImmediate();
    _status = STATUS_EMPTY;
    return false;
  }

  if (isManual) _manualPaused = false;
  _isWakePulsing = false;
  _wakeRelayHigh = false;
  _relayActive = true;
  _relayStartTime = millis();
  _lastEnergyMs = _relayStartTime;
  digitalWrite(_relayPin, RELAY_ON);
  _status = STATUS_CHARGING;
  _fullTimer = 0;
  _standbyTimer = 0;
  _noLoadCount = 0;
  EventLog::add("[KHE %d] BAT SAC (V=%.2fV, T=%.1fC)", _id, _voltage, _temperature);
  return true;
}

bool BatterySlot::triggerWakePulse() {
  if (!isOnline()) {
    EventLog::add("[KHE %d] Khong the danh thuc: INA3221 offline!", _id);
    return false;
  }
  if (_status == STATUS_FAULT && _fault != FAULT_NO_LOAD) {
    EventLog::add("[KHE %d] Khong the danh thuc khi dang loi (%s)!", _id, getStatusText());
    return false;
  }
  if (_voltage >= BATTERY_PRESENT_V) {
    EventLog::add("[KHE %d] Pin da co ap (%.2fV), khong can danh thuc!", _id, _voltage);
    return false;
  }

  _fault = FAULT_NONE;
  _manualPaused = false;
  _isWakePulsing = true;
  _wakeRelayHigh = true;
  _wakeAttempts = 1;
  _wakePhaseStartMs = millis();
  _relayActive = true;
  _status = STATUS_WAKING;
  digitalWrite(_relayPin, RELAY_ON);
  EventLog::add("[KHE %d] Bat dau xung danh thuc pin (lan 1/%u)...", _id, WAKE_MAX_ATTEMPTS);
  return true;
}

void BatterySlot::updateStateMachine() {
  unsigned long now = millis();

  // 0. KIEM TRA LOI CAM BIEN INA3221 (KHOI DONG HOAC MAT KET NOI RUNTIME)
  if (!isOnline()) {
    bool wasCharging = _relayActive;
    cutRelayImmediate();
    if (_fault != FAULT_SENSOR_ERROR) {
      EventLog::add("[KHE %d] LOI CAM BIEN INA3221 -> NGAT SAC!", _id);
    } else if (wasCharging) {
      EventLog::add("[KHE %d] NGAT RELAY do INA3221 offline!", _id);
    }
    _status = STATUS_FAULT;
    _fault = FAULT_SENSOR_ERROR;
    _safeRecoverCount = 0;
    return;
  }

  // Tu phuc hoi khi INA3221 da online tro lai
  if (_status == STATUS_FAULT && _fault == FAULT_SENSOR_ERROR) {
    resetFault();
    EventLog::add("[KHE %d] INA3221 da ket noi lai -> Da xoa loi!", _id);
    return;
  }

  // 1. BAO VE QUA AP
  if (_voltage > HARD_MAX_VOLTAGE) {
    _overVoltCount++;
    if (_overVoltCount >= 3) {
      if (_relayActive) {
        EventLog::add("[KHE %d] QUA AP (%.3fV) -> NGAT KHAN CAP!", _id, _voltage);
      }
      cutRelayImmediate();
      _status = STATUS_FAULT;
      _fault = FAULT_OVER_VOLTAGE;
      _safeRecoverCount = 0;
      return;
    }
  } else {
    _overVoltCount = 0;
  }

  // 2. BAO VE QUA DONG
  if (_current > HARD_MAX_CURRENT) {
    _overCurrCount++;
    if (_overCurrCount >= 3) {
      if (_relayActive) {
        EventLog::add("[KHE %d] QUA DONG (%.3fA) -> NGAT KHAN CAP!", _id, _current);
      }
      cutRelayImmediate();
      _status = STATUS_FAULT;
      _fault = FAULT_OVER_CURRENT;
      _safeRecoverCount = 0;
      return;
    }
  } else {
    _overCurrCount = 0;
  }

  // 3. BAO VE QUA NHIET & MAT CAM BIEN NHIET
  bool tempStale = (_tempValid && (now - _lastTempUpdateMs > TEMP_STALE_TIMEOUT_MS));
  if (tempStale) {
    _tempValid = false;
  }

  if ((REQUIRE_TEMP_SENSOR || _tempEverSeen) && !_tempValid) {
    if (_relayActive || _fault != FAULT_TEMP_SENSOR) {
      EventLog::add("[KHE %d] MAT CAM BIEN NHIET DS18B20 -> NGAT SAC!", _id);
    }
    cutRelayImmediate();
    _status = STATUS_FAULT;
    _fault = FAULT_TEMP_SENSOR;
    _safeRecoverCount = 0;
    return;
  }

  if (_tempValid && _temperature > HARD_MAX_TEMP) {
    _overTempCount++;
    if (_overTempCount >= 4) {
      if (_relayActive) {
        EventLog::add("[KHE %d] QUA NHIET (%.1fC) -> NGAT KHAN CAP!", _id, _temperature);
      }
      cutRelayImmediate();
      _status = STATUS_FAULT;
      _fault = FAULT_OVER_TEMP;
      _safeRecoverCount = 0;
      return;
    }
  } else {
    _overTempCount = 0;
  }

  // 4. XU LY CHE DO XUNG DANH THUC PIN BI KHOA BMS
  if (_isWakePulsing) {
    _status = STATUS_WAKING;
    if (_wakeRelayHigh) {
      if (now - _wakePhaseStartMs >= WAKE_DURATION_MS) {
        digitalWrite(_relayPin, RELAY_OFF);
        _relayActive = false;
        _wakeRelayHigh = false;
        _wakePhaseStartMs = now;
      }
    } else {
      // Cho 400ms sau khi tat relay de do chinh xac dien ap hoi phuc cua pin
      if (now - _wakePhaseStartMs >= 400UL && _voltage >= BATTERY_PRESENT_V) {
        _isWakePulsing = false;
        _status = STATUS_STANDBY;
        _standbyTimer = 0;
        EventLog::add("[KHE %d] Danh thuc pin THANH CONG (V=%.2fV)!", _id, _voltage);
        return;
      }
      if (now - _wakePhaseStartMs >= WAKE_INTERVAL_MS) {
        if (_wakeAttempts < WAKE_MAX_ATTEMPTS) {
          _wakeAttempts++;
          _wakeRelayHigh = true;
          _relayActive = true;
          _wakePhaseStartMs = now;
          digitalWrite(_relayPin, RELAY_ON);
          EventLog::add("[KHE %d] Xung danh thuc lan %u/%u...", _id, _wakeAttempts, WAKE_MAX_ATTEMPTS);
        } else {
          _isWakePulsing = false;
          _status = STATUS_EMPTY;
          EventLog::add("[KHE %d] Danh thuc that bai (khong phan hoi) -> Dung.", _id);
        }
      }
    }
    return;
  }

  // 5. TU DONG PHUC HOI TU FAULT
  if (_status == STATUS_FAULT || _fault != FAULT_NONE) {
    if (_fault == FAULT_NO_LOAD) {
      // Xoa loi ho tiep xuc khi rut pin ra khoi khay
      if (_voltage < BATTERY_PRESENT_V) {
        resetFault();
        resetSessionMetrics();
        EventLog::add("[KHE %d] Da rut pin -> Xoa canh bao ho tiep xuc.", _id);
      }
      return;
    }

    bool tempSafe = (!_tempValid) ? !(REQUIRE_TEMP_SENSOR || _tempEverSeen)
                                  : (_temperature <= SAFE_RECOVER_TEMP);
    if (!_relayActive && _voltage <= SAFE_RECOVER_V && _current <= HARD_MAX_CURRENT && tempSafe) {
      _safeRecoverCount++;
      if (_safeRecoverCount >= 2) {
        resetFault();
        EventLog::add("[KHE %d] Thong so an toan (V=%.2fV, T=%.1fC) -> Da xoa loi!",
                      _id, _voltage, _temperature);
      }
    } else {
      _safeRecoverCount = 0;
    }
    return;
  }

  // 6. TICH LUY DUNG LUONG (mAh / Wh) & KIEM TRA RUT PIN / HO TIEP XUC KHI DANG SAC
  if (_relayActive) {
    updateEnergy(now);
    bool gracePeriodOver = (_relayStartTime > 0 && (now - _relayStartTime >= CHARGE_GRACE_MS));

    if (gracePeriodOver && _voltage < BATTERY_PRESENT_V) {
      EventLog::add("[KHE %d] Da rut pin (V=%.2fV) -> Ngat sac!", _id, _voltage);
      cutRelayImmediate();
      resetSessionMetrics();
      _status = STATUS_EMPTY;
      return;
    }

    if (gracePeriodOver && _current < MIN_CHARGE_LOAD_I && _voltage < SAFE_RECOVER_V) {
      _noLoadCount++;
      if (_noLoadCount >= 5) {
        EventLog::add("[KHE %d] Ho tiep xuc / Khong dong tai (V=%.2fV, I=%.3fA) -> Tam dung!",
                      _id, _voltage, _current);
        cutRelayImmediate();
        _manualPaused = true;
        _status = STATUS_FAULT;
        _fault = FAULT_NO_LOAD;
        return;
      }
    } else {
      _noLoadCount = 0;
    }

    // CHOT DAY PIN
    _status = STATUS_CHARGING;
    if (gracePeriodOver && _voltage >= FULL_CHARGE_V && _current <= FULL_CHARGE_I) {
      if (_fullTimer == 0) {
        _fullTimer = now;
      } else if (now - _fullTimer >= FULL_TIME_MS) {
        cutRelayImmediate();
        _status = STATUS_FULL;
        EventLog::add("[KHE %d] PIN DAY (V=%.2fV, %.0f mAh) -> Ngat & khoa sac!",
                      _id, _voltage, _chargedMah);
      }
    } else {
      _fullTimer = 0;
    }
  } else {
    _fullTimer = 0;
    _lastEnergyMs = 0;
    digitalWrite(_relayPin, RELAY_OFF);

    if (_voltage < BATTERY_PRESENT_V) {
      if (_status != STATUS_EMPTY) {
        resetSessionMetrics();
      }
      _status = STATUS_EMPTY;
      _manualPaused = false;
      _standbyTimer = 0;
    } else if (_status != STATUS_FULL) {
      _status = STATUS_STANDBY;
      bool tempOk = (!_tempValid) ? !(REQUIRE_TEMP_SENSOR || _tempEverSeen)
                                  : (_temperature <= SAFE_RECOVER_TEMP);
      if (!_manualPaused && _voltage < FULL_CHARGE_V && tempOk) {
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
  _manualPaused = false;
  _isWakePulsing = false;
  _wakeRelayHigh = false;
  _overVoltCount = 0;
  _overCurrCount = 0;
  _overTempCount = 0;
  _safeRecoverCount = 0;
  _noLoadCount = 0;
  _standbyTimer = 0;
  _status = (_voltage >= BATTERY_PRESENT_V) ? STATUS_STANDBY : STATUS_EMPTY;
}

uint8_t BatterySlot::estimateSocPercent(float voltage, float current, bool isCharging) {
  if (voltage < BATTERY_PRESENT_V) return 0;

  // Bu sut ap noi tro khi dang sac de uoc luong OCV sat thuc te hon
  float vEff = isCharging ? (voltage - current * CELL_INTERNAL_RES_OHM) : voltage;

  static const float kVoltTable[] = {3.00f, 3.30f, 3.50f, 3.60f, 3.68f, 3.75f, 3.82f, 3.92f, 4.02f, 4.10f, 4.18f};
  static const uint8_t kSocTable[] = {0,     5,     10,    20,    35,    50,    65,    78,    88,    95,    100};
  constexpr size_t N = sizeof(kVoltTable) / sizeof(kVoltTable[0]);

  if (vEff <= kVoltTable[0]) return 0;
  if (vEff >= kVoltTable[N - 1]) return 100;

  for (size_t i = 0; i < N - 1; i++) {
    if (vEff >= kVoltTable[i] && vEff <= kVoltTable[i + 1]) {
      float ratio = (vEff - kVoltTable[i]) / (kVoltTable[i + 1] - kVoltTable[i]);
      float soc = kSocTable[i] + ratio * (kSocTable[i + 1] - kSocTable[i]);
      return (uint8_t)(soc + 0.5f);
    }
  }
  return 0;
}

uint8_t BatterySlot::getSocPercent() const {
  if (_status == STATUS_FULL) return 100;
  return estimateSocPercent(_voltage, _current, _relayActive);
}

const char* BatterySlot::getStatusText() const {
  if (!isOnline()) return "LOI CAM BIEN";
  if (_isWakePulsing || _status == STATUS_WAKING) return "DANH THUC";
  if (_manualPaused && _status == STATUS_STANDBY) return "TAM DUNG";
  switch (_status) {
    case STATUS_EMPTY:    return "TRONG";
    case STATUS_STANDBY:  return "CHO SAC";
    case STATUS_CHARGING: return "DANG SAC";
    case STATUS_FULL:     return "DAY PIN";
    case STATUS_FAULT:
      switch (_fault) {
        case FAULT_OVER_VOLTAGE: return "QUA AP!";
        case FAULT_OVER_CURRENT: return "QUA DONG!";
        case FAULT_OVER_TEMP:    return "QUA NHIET!";
        case FAULT_SENSOR_ERROR: return "LOI INA!";
        case FAULT_TEMP_SENSOR:  return "LOI NHIET!";
        case FAULT_NO_LOAD:      return "HO TIEP XUC";
        default:                 return "LOI!";
      }
    default:              return "CHO";
  }
}

const char* BatterySlot::getFaultDetail() const {
  switch (_fault) {
    case FAULT_NONE:         return "";
    case FAULT_OVER_VOLTAGE: return "Qua dien ap (>4.25V)";
    case FAULT_OVER_CURRENT: return "Qua dong sac (>1.5A)";
    case FAULT_OVER_TEMP:    return "Qua nhiet do (>50C)";
    case FAULT_SENSOR_ERROR: return "Mat ket noi INA3221";
    case FAULT_TEMP_SENSOR:  return "Mat cam bien DS18B20";
    case FAULT_NO_LOAD:      return "Ho tiep xuc / Khong dong tai";
    default:                 return "Loi he thong";
  }
}
