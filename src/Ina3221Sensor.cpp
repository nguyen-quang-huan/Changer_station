#include "Ina3221Sensor.h"

Ina3221Sensor::Ina3221Sensor(TwoWire& wire, uint8_t addr)
  : _wire(wire), _addr(addr), _online(false) {}

bool Ina3221Sensor::begin() {
  _wire.beginTransmission(_addr);
  if (_wire.endTransmission() == 0) {
    _online = true;
    // Thanh ghi 0x00: Bật cả 3 kênh (CH1, CH2, CH3), lấy trung bình 16 mẫu (0x7527)
    _wire.beginTransmission(_addr);
    _wire.write(0x00);
    _wire.write(0x75);
    _wire.write(0x27);
    _wire.endTransmission();
    LOG_PRINTF("[INA3221] Module 3 kenh (0x%02X): KHOI TAO THANH CONG\n", _addr);
    return true;
  }

  _online = false;
  LOG_PRINTF("[INA3221] Module 3 kenh (0x%02X): KHONG TIM THAY!\n", _addr);
  return false;
}

bool Ina3221Sensor::readRegister16(uint8_t reg, uint16_t& value) {
  _wire.beginTransmission(_addr);
  _wire.write(reg);
  if (_wire.endTransmission(false) != 0) return false;
  if (_wire.requestFrom((int)_addr, 2) != 2) return false;
  value = ((uint16_t)_wire.read() << 8) | _wire.read();
  return true;
}

bool Ina3221Sensor::readChannel(uint8_t channel, float& voltage, float& current) {
  if (!_online || channel < 1 || channel > 3) {
    voltage = 0.0f;
    current = 0.0f;
    return false;
  }

  // Thanh ghi INA3221: CH1 (0x01, 0x02), CH2 (0x03, 0x04), CH3 (0x05, 0x06)
  uint8_t shuntReg = (channel * 2) - 1;
  uint8_t busReg   = channel * 2;

  uint16_t rawBus = 0;
  uint16_t rawShunt = 0;

  if (!readRegister16(busReg, rawBus)) return false;
  if (!readRegister16(shuntReg, rawShunt)) return false;

  // Bus Voltage: 13-bit (dịch phải 3 bit), 1 LSB = 8 mV (0.008 V)
  int16_t busData = ((int16_t)rawBus) >> 3;
  float vMeas = (busData > 0) ? (busData * 0.008f) : 0.0f;

  // Shunt Voltage: 13-bit có dấu (dịch phải 3 bit), 1 LSB = 40 uV (0.04 mV), R_shunt = 0.1 Ohm (100 mOhm)
  int16_t shuntData = ((int16_t)rawShunt) >> 3;
  float vShunt_mV = shuntData * 0.04f;
  float iMeas = vShunt_mV / 100.0f;

  if (iMeas < 0.0f) iMeas = -iMeas;
  if (iMeas < 0.008f) iMeas = 0.0f; // Cắt nhiễu dòng tĩnh < 8mA[cite: 7]
  if (vMeas < 0.05f)  vMeas = 0.0f; // Cắt nhiễu áp thả nổi < 50mV khi khay trống[cite: 7]

  voltage = vMeas;
  current = iMeas;
  return true;
}
