#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#include "Config.h"
#include "Ina3221Sensor.h"
#include "BatterySlot.h"
#include "OledDisplay.h"
#include "SolarMonitor.h"
#include "WebDashboard.h"
#include "MqttBridge.h"

// Khởi tạo 1 module INA3221 dùng chung cho cả 3 kênh
Ina3221Sensor ina3221(Wire, INA3221_ADDR);

BatterySlot slots[NUM_SLOTS] = {
  BatterySlot(1, PIN_RELAY_SLOT1, ina3221, INA3221_CH_SLOT1),
  BatterySlot(2, PIN_RELAY_SLOT2, ina3221, INA3221_CH_SLOT2)
};

OledDisplay displays;
SolarMonitor solar(ina3221, INA3221_CH_SOLAR);
MqttBridge mqttBridge(slots, solar);
WebDashboard webDashboard(slots, solar, &mqttBridge);

OneWire oneWire(PIN_ONEWIRE);
DallasTemperature tempSensors(&oneWire);

unsigned long lastInaTime = 0;
unsigned long lastTempReqTime = 0;
unsigned long lastLogTime = 0;
unsigned long lastOledTime = 0;
bool isWaitingTemp = false;
int ds18b20Count = 0;

void setup() {
  Serial.begin(115200);
  delay(500);
  LOG_PRINTLN("\n========================================================");
  LOG_PRINTLN("   TRAM SAC PIN 18650 2 KENH (INA3221) + NLMT + WEB     ");
  LOG_PRINTLN("========================================================");

  // 1. Khởi tạo Bus I2C (G33 = SDA, G32 = SCL)[cite: 14]
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(30);

  // 2. Khởi tạo module INA3221 3 kênh (0x40)
  ina3221.begin();

  for (int i = 0; i < NUM_SLOTS; i++) {
    slots[i].begin();
  }
  solar.begin();

  // 3. Khởi tạo 2 màn hình OLED O1 (0x3C) & O2 (0x3D)
  displays.begin();

  // 4. Quét cảm biến nhiệt độ DS18B20 trên chân G25[cite: 14]
  tempSensors.begin();
  tempSensors.setWaitForConversion(false);
  ds18b20Count = tempSensors.getDeviceCount();

  LOG_PRINTF(">> DS18B20 (G%d): Phat hien %d cam bien tren bus.\n", PIN_ONEWIRE, ds18b20Count);
  if (ds18b20Count == 0) {
    LOG_PRINTLN("   [!] CANH BAO: Khong tim thay DS18B20! Kiem tra tro keo 4.7k.");
  } else {
    DeviceAddress da;
    for (int i = 0; i < ds18b20Count; i++) {
      if (tempSensors.getAddress(da, i)) {
        tempSensors.setResolution(da, 10);
      }
    }
  }

  // 5. Khởi động Wi-Fi, Web Server & MQTT Bridge (Node-RED)
  webDashboard.begin();
  mqttBridge.begin();
}

void loop() {
  unsigned long now = millis();

  // Xử lý yêu cầu từ trình duyệt Web & giao tiếp MQTT
  webDashboard.handleClient();
  mqttBridge.loop();

  // Task 1: Đọc cả 3 kênh từ INA3221 & cập nhật trạng thái (Mỗi 200ms)[cite: 8]
  if (now - lastInaTime >= 200) {
    lastInaTime = now;
    for (int i = 0; i < NUM_SLOTS; i++) {
      slots[i].readPower();
      slots[i].updateStateMachine();
    }
    solar.read();
  }

  // Task 2: Đọc nhiệt độ DS18B20 bất đồng bộ (Mỗi 1000ms)[cite: 8]
  if (!isWaitingTemp && (now - lastTempReqTime >= 1000)) {
    tempSensors.requestTemperatures();
    lastTempReqTime = now;
    isWaitingTemp = true;
  }

  if (isWaitingTemp && (now - lastTempReqTime >= 200)) {
    ds18b20Count = tempSensors.getDeviceCount();
    if (ds18b20Count == 1) {
      float t = tempSensors.getTempCByIndex(0);
      if (t > -10.0f && t < 85.0f) {
        for (int i = 0; i < NUM_SLOTS; i++) slots[i].setTemperature(t);
      }
    } else if (ds18b20Count >= 2) {
      for (int i = 0; i < NUM_SLOTS; i++) {
        if (i < ds18b20Count) {
          float t = tempSensors.getTempCByIndex(i);
          if (t > -10.0f && t < 85.0f) slots[i].setTemperature(t);
        }
      }
    }
    isWaitingTemp = false;
  }

  // Task 3: Điều khiển bật/tắt thủ công qua Serial Monitor ('1' hoặc '2')[cite: 8]
  if (Serial.available()) {
    int key = Serial.read();
    if (key >= '1' && key <= '2') {
      int idx = key - '1';
      slots[idx].setRelay(!slots[idx].isRelayActive(), true);
    }
  }

  // Task 4: Cập nhật 2 màn hình OLED (Chỉ hiển thị Khay 1 & Khay 2)
  if (now - lastOledTime >= 500) {
    lastOledTime = now;
    displays.update(slots);
  }

  // Task 5: In thông số giám sát lên Serial Monitor (Mỗi 2 giây)
  if (now - lastLogTime >= 2000) {
    lastLogTime = now;
    LOG_PRINTF("[DATA] S1: %.2fV/%.3fA (%s) | S2: %.2fV/%.3fA (%s) || SOLAR: %.2fV | %.3fA | %.2fW\n",
               slots[0].getVoltage(), slots[0].getCurrent(), slots[0].getStatusText(),
               slots[1].getVoltage(), slots[1].getCurrent(), slots[1].getStatusText(),
               solar.getVoltage(), solar.getCurrent(), solar.getPower());
  }
}