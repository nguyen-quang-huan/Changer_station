#pragma once
#include <Arduino.h>
#include "Config.h"
#include "Ina3221Sensor.h"

class BatterySlot {
private:
  uint8_t _id;
  uint8_t _relayPin;
  Ina3221Sensor& _ina;
  uint8_t _inaChannel;
  float _shuntOhms;

  float _voltage;
  float _current;
  float _temperature;

  bool _relayActive;
  bool _manualPaused;
  bool _tempValid;
  bool _tempEverSeen;
  bool _isWakePulsing;
  bool _wakeRelayHigh;

  SlotStatus _status;
  FaultCode _fault;

  unsigned long _fullTimer;
  unsigned long _standbyTimer;
  unsigned long _relayStartTime;
  unsigned long _lastTempUpdateMs;
  unsigned long _lastEnergyMs;
  unsigned long _chargeMsAccum;
  unsigned long _wakePhaseStartMs;

  float _chargedMah;
  float _chargedWh;
  uint32_t _chargeSeconds;

  uint8_t _overVoltCount;
  uint8_t _overCurrCount;
  uint8_t _overTempCount;
  uint8_t _safeRecoverCount;
  uint8_t _noLoadCount;
  uint8_t _i2cFailCount;
  uint8_t _tempFailCount;
  uint8_t _wakeAttempts;

  void cutRelayImmediate();
  void resetSessionMetrics();
  void updateEnergy(unsigned long now);

public:
  BatterySlot(uint8_t id, uint8_t relayPin, Ina3221Sensor& ina,
              uint8_t inaChannel, float shuntOhms = 0.10f);

  void begin();
  bool readPower();
  void setTemperature(float t);
  void markTemperatureError();
  void updateStateMachine();
  bool setRelay(bool enable, bool isManual = false);
  bool triggerWakePulse();
  void resetFault();

  static uint8_t estimateSocPercent(float voltage, float current, bool isCharging);

  uint8_t getId() const { return _id; }
  float getVoltage() const { return _voltage; }
  float getCurrent() const { return _current; }
  float getPower() const { return _voltage * _current; }
  float getTemperature() const { return _temperature; }
  bool isTempValid() const { return _tempValid; }
  bool isRelayActive() const { return _relayActive; }
  bool isOnline() const { return _ina.isOnline() && (_i2cFailCount < 3); }
  bool hasBattery() const { return (_voltage >= BATTERY_PRESENT_V); }
  bool isManualPaused() const { return _manualPaused; }
  bool isWakePulsing() const { return _isWakePulsing; }

  uint8_t getSocPercent() const;
  float getChargedMah() const { return _chargedMah; }
  float getChargedWh() const { return _chargedWh; }
  uint32_t getChargeSeconds() const { return _chargeSeconds; }

  SlotStatus getStatus() const { return _status; }
  FaultCode getFault() const { return _fault; }
  const char* getStatusText() const;
  const char* getFaultDetail() const;
};
