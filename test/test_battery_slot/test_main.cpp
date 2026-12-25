#include <Arduino.h>
#include <unity.h>
#include "Config.h"
#include "EventLog.h"
#include "Ina3221Sensor.h"
#include "BatterySlot.h"
#include "SolarMonitor.h"

class MockIna3221 : public Ina3221Sensor {
public:
  bool mockOnline = true;
  bool mockReadOk = true;
  float v[4] = {0, 0, 0, 0};
  float i[4] = {0, 0, 0, 0};

  bool begin() override { return mockOnline; }
  bool reconnect() override { return mockOnline; }
  bool isOnline() const override { return mockOnline; }
  bool readChannel(uint8_t ch, float& voltage, float& current, float shuntOhms) override {
    if (!mockOnline || !mockReadOk || ch < 1 || ch > 3) return false;
    voltage = v[ch];
    current = i[ch];
    return true;
  }
};

void test_soc_estimation_curve() {
  TEST_ASSERT_EQUAL_UINT8(0, BatterySlot::estimateSocPercent(0.0f, 0.0f, false));
  TEST_ASSERT_EQUAL_UINT8(0, BatterySlot::estimateSocPercent(3.00f, 0.0f, false));
  TEST_ASSERT_EQUAL_UINT8(50, BatterySlot::estimateSocPercent(3.75f, 0.0f, false));
  TEST_ASSERT_EQUAL_UINT8(100, BatterySlot::estimateSocPercent(4.20f, 0.0f, false));
  // Khi dang sac 1A (bu noi tro 0.08 Ohm), 3.83V tuong duong ~3.75V OCV -> 50%
  TEST_ASSERT_EQUAL_UINT8(50, BatterySlot::estimateSocPercent(3.83f, 1.0f, true));
}

void test_over_voltage_and_current_protection() {
  MockIna3221 ina;
  BatterySlot slot(1, PIN_RELAY_SLOT1, ina, INA3221_CH_SLOT1);
  slot.begin();

  // Qua ap 3 lan lien tiep -> STATUS_FAULT / FAULT_OVER_VOLTAGE
  ina.v[INA3221_CH_SLOT1] = 4.30f;
  ina.i[INA3221_CH_SLOT1] = 0.50f;
  for (int k = 0; k < 3; k++) {
    slot.readPower();
    slot.updateStateMachine();
  }
  TEST_ASSERT_EQUAL_UINT8(STATUS_FAULT, slot.getStatus());
  TEST_ASSERT_EQUAL_UINT8(FAULT_OVER_VOLTAGE, slot.getFault());
  TEST_ASSERT_FALSE(slot.isRelayActive());

  // Phuc hoi khi ap giam <= SAFE_RECOVER_V trong 2 chu ky
  ina.v[INA3221_CH_SLOT1] = 4.00f;
  ina.i[INA3221_CH_SLOT1] = 0.0f;
  for (int k = 0; k < 2; k++) {
    slot.readPower();
    slot.updateStateMachine();
  }
  TEST_ASSERT_EQUAL_UINT8(STATUS_STANDBY, slot.getStatus());
  TEST_ASSERT_EQUAL_UINT8(FAULT_NONE, slot.getFault());

  // Qua dong 3 lan lien tiep -> FAULT_OVER_CURRENT
  ina.v[INA3221_CH_SLOT1] = 3.80f;
  ina.i[INA3221_CH_SLOT1] = 1.80f;
  for (int k = 0; k < 3; k++) {
    slot.readPower();
    slot.updateStateMachine();
  }
  TEST_ASSERT_EQUAL_UINT8(STATUS_FAULT, slot.getStatus());
  TEST_ASSERT_EQUAL_UINT8(FAULT_OVER_CURRENT, slot.getFault());
}

void test_ina_offline_and_recovery() {
  MockIna3221 ina;
  BatterySlot slot(1, PIN_RELAY_SLOT1, ina, INA3221_CH_SLOT1);
  slot.begin();

  ina.mockOnline = false;
  slot.readPower();
  slot.updateStateMachine();
  TEST_ASSERT_EQUAL_UINT8(STATUS_FAULT, slot.getStatus());
  TEST_ASSERT_EQUAL_UINT8(FAULT_SENSOR_ERROR, slot.getFault());
  TEST_ASSERT_FALSE(slot.isOnline());

  ina.mockOnline = true;
  ina.v[INA3221_CH_SLOT1] = 3.70f;
  ina.i[INA3221_CH_SLOT1] = 0.0f;
  slot.readPower();
  slot.updateStateMachine();
  TEST_ASSERT_EQUAL_UINT8(FAULT_NONE, slot.getFault());
  TEST_ASSERT_TRUE(slot.isOnline());
}

void test_event_log_ring_buffer() {
  EventLog::clear();
  for (int i = 0; i < 20; i++) {
    EventLog::add("Event #%d", i);
  }
  TEST_ASSERT_EQUAL_UINT8(EVENT_LOG_CAPACITY, EventLog::count());
  EventEntry first;
  TEST_ASSERT_TRUE(EventLog::get(0, first));
  TEST_ASSERT_EQUAL_STRING("Event #4", first.message);
}

void setup() {
  delay(500);
  UNITY_BEGIN();
  RUN_TEST(test_soc_estimation_curve);
  RUN_TEST(test_over_voltage_and_current_protection);
  RUN_TEST(test_ina_offline_and_recovery);
  RUN_TEST(test_event_log_ring_buffer);
  UNITY_END();
}

void loop() {}
