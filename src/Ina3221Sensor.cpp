#include "Ina3221Sensor.h"
#include "EventLog.h"
#include <math.h>

namespace {
constexpr uint8_t  REG_CONFIG      = 0x00;
constexpr uint8_t  REG_MANUF_ID    = 0xFE;
constexpr uint8_t  REG_DIE_ID      = 0xFF;
// Bat 3 kenh (CH1-CH3), trung binh 16 mau, thoi gian chuyen doi 1.1ms, do lien tuc
constexpr uint16_t INA3221_CFG_VAL = 0x7527;
constexpr uint8_t  MAX_I2C_ERRORS  = 3;
}

Ina3221Sensor::Ina3221Sensor(TwoWire& wire, uint8_t addr)
  : _wire(wire),
    _addr(addr),
    _online(false),
    _consecutiveErrors(0),
    _manufacturerId(0),
    _dieId(0) {}

void Ina3221Sensor::recoverI2CBus(uint8_t sdaPin, uint8_t sclPin) {
  pinMode(sdaPin, INPUT_PULLUP);
  pinMode(sclPin, OUTPUT);
  digitalWrite(sclPin, HIGH);
  delayMicroseconds(10);

  // Neu SDA bi keo thap (slave treo bus), tao 9 xung clock SCL de giai phong bus
  if (digitalRead(sdaPin) == LOW) {
    for (int i = 0; i < 9; i++) {
      digitalWrite(sclPin, LOW);
      delayMicroseconds(10);
      digitalWrite(sclPin, HIGH);
      delayMicroseconds(10);
      if (digitalRead(sdaPin) == HIGH) break;
    }
    // Tao dieu kien STOP
    pinMode(sdaPin, OUTPUT);
    digitalWrite(sdaPin, LOW);
    delayMicroseconds(10);
    digitalWrite(sclPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(sdaPin, HIGH);
    delayMicroseconds(10);
  }

  Wire.begin(sdaPin, sclPin);
  Wire.setClock(100000);
  Wire.setTimeOut(30);
}

bool Ina3221Sensor::writeRegister16(uint8_t reg, uint16_t value) {
  _wire.beginTransmission(_addr);
  _wire.write(reg);
  _wire.write((uint8_t)(value >> 8));
  _wire.write((uint8_t)(value & 0xFF));
  return (_wire.endTransmission() == 0);
}

bool Ina3221Sensor::readRegister16(uint8_t reg, uint16_t& value) {
  _wire.beginTransmission(_addr);
  _wire.write(reg);
  if (_wire.endTransmission(false) != 0) return false;
  if (_wire.requestFrom((int)_addr, 2) != 2) return false;
  uint8_t hi = _wire.read();
  uint8_t lo = _wire.read();
  value = ((uint16_t)hi << 8) | lo;
  return true;
}

bool Ina3221Sensor::begin() {
  _wire.beginTransmission(_addr);
  if (_wire.endTransmission() != 0) {
    _online = false;
    EventLog::add("[INA3221] Module (0x%02X): KHONG TIM THAY!", _addr);
    return false;
  }

  if (!writeRegister16(REG_CONFIG, INA3221_CFG_VAL)) {
    _online = false;
    EventLog::add("[INA3221] Module (0x%02X): Loi ghi cau hinh!", _addr);
    return false;
  }

  uint16_t readBack = 0;
  if (!readRegister16(REG_CONFIG, readBack)) {
    _online = false;
    EventLog::add("[INA3221] Module (0x%02X): Loi doc kiem tra cau hinh!", _addr);
    return false;
  }

  readRegister16(REG_MANUF_ID, _manufacturerId);
  readRegister16(REG_DIE_ID, _dieId);

  _online = true;
  _consecutiveErrors = 0;
  EventLog::add("[INA3221] OK (0x%02X, CFG=0x%04X, ID=0x%04X/0x%04X)",
                _addr, readBack, _manufacturerId, _dieId);
  return true;
}

bool Ina3221Sensor::reconnect() {
  if (_online) return true;
  recoverI2CBus();
  return begin();
}

bool Ina3221Sensor::readChannelSigned(uint8_t channel, float& voltage, float& currentSigned, float shuntOhms) {
  if (!_online || channel < 1 || channel > 3 || shuntOhms <= 0.0f) {
    voltage = 0.0f;
    currentSigned = 0.0f;
    return false;
  }

  // Thanh ghi INA3221: CH1 (0x01/0x02), CH2 (0x03/0x04), CH3 (0x05/0x06)
  uint8_t shuntReg = (channel * 2) - 1;
  uint8_t busReg   = channel * 2;

  uint16_t rawBus = 0;
  uint16_t rawShunt = 0;

  if (!readRegister16(busReg, rawBus) || !readRegister16(shuntReg, rawShunt)) {
    if (_consecutiveErrors < 255) _consecutiveErrors++;
    if (_consecutiveErrors >= MAX_I2C_ERRORS) {
      _online = false;
      EventLog::add("[INA3221] MAT KET NOI I2C (loi lien tiep %u lan)!", _consecutiveErrors);
    }
    return false;
  }

  _consecutiveErrors = 0;

  // Bus Voltage: 13-bit co dau (dich phai 3 bit), 1 LSB = 8 mV
  int16_t busData = ((int16_t)rawBus) >> 3;
  float vMeas = (busData > 0) ? (busData * 0.008f) : 0.0f;

  // Shunt Voltage: 13-bit co dau (dich phai 3 bit), 1 LSB = 40 uV (0.04 mV)
  // I (A) = V_shunt (V) / R_shunt (Ohm) = (shuntData * 0.00004f) / shuntOhms
  int16_t shuntData = ((int16_t)rawShunt) >> 3;
  float vShuntV = shuntData * 0.00004f;
  float iMeas = vShuntV / shuntOhms;

  if (fabsf(iMeas) < 0.008f) iMeas = 0.0f; // Cat nhieu dong tinh < 8 mA
  if (vMeas < 0.05f)         vMeas = 0.0f; // Cat nhieu ap tha noi < 50 mV

  voltage = vMeas;
  currentSigned = iMeas;
  return true;
}

bool Ina3221Sensor::readChannel(uint8_t channel, float& voltage, float& current, float shuntOhms) {
  float iSigned = 0.0f;
  if (!readChannelSigned(channel, voltage, iSigned, shuntOhms)) {
    return false;
  }
#if INA3221_USE_ABS_CURRENT
  current = (iSigned < 0.0f) ? -iSigned : iSigned;
#else
  current = iSigned;
#endif
  return true;
}
