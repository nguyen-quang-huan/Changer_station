#ifndef PIO_UNIT_TESTING

#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <esp_task_wdt.h>
#include <esp_idf_version.h>

#include "Config.h"
#include "EventLog.h"
#include "Ina3221Sensor.h"
#include "BatterySlot.h"
#include "OledDisplay.h"
#include "SolarMonitor.h"
#include "MqttBridge.h"

// 1 module INA3221 dung chung cho 3 kenh (CH1=Solar, CH2=Slot1, CH3=Slot2)
Ina3221Sensor ina3221(Wire, INA3221_ADDR);

BatterySlot slots[NUM_SLOTS] = {
  BatterySlot(1, PIN_RELAY_SLOT1, ina3221, INA3221_CH_SLOT1, INA3221_SHUNT_OHM_SLOT1),
  BatterySlot(2, PIN_RELAY_SLOT2, ina3221, INA3221_CH_SLOT2, INA3221_SHUNT_OHM_SLOT2)
};

OledDisplay displays;
SolarMonitor solar(ina3221, INA3221_CH_SOLAR, INA3221_SHUNT_OHM_SOLAR);
MqttBridge mqttBridge(slots, solar);

OneWire oneWire(PIN_ONEWIRE);
DallasTemperature tempSensors(&oneWire);

unsigned long lastInaTime       = 0;
unsigned long lastInaRetryTime  = 0;
unsigned long lastTempReqTime   = 0;
unsigned long lastTempRescanMs  = 0;
unsigned long lastLogTime       = 0;
unsigned long lastOledTime      = 0;
bool isWaitingTemp              = false;
int ds18b20Count                = 0;

static void initWatchdog() {
#if ESP_IDF_VERSION_MAJOR >= 5
  esp_task_wdt_config_t wdtCfg = {};
  wdtCfg.timeout_ms = WDT_TIMEOUT_SEC * 1000UL;
  wdtCfg.idle_core_mask = 0;
  wdtCfg.trigger_panic = true;
  if (esp_task_wdt_reconfigure(&wdtCfg) != ESP_OK) {
    esp_task_wdt_init(&wdtCfg);
  }
  esp_task_wdt_add(NULL);
#else
  esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
  esp_task_wdt_add(NULL);
#endif
}

static void scanDs18b20() {
  tempSensors.begin();
  tempSensors.setWaitForConversion(false);
  ds18b20Count = tempSensors.getDeviceCount();
  mqttBridge.setSensorCount(ds18b20Count);

  if (ds18b20Count == 0) {
    EventLog::add("[DS18B20] Khong tim thay cam bien tren GPIO%d (kiem tra tro 4.7k)", PIN_ONEWIRE);
    return;
  }

  EventLog::add("[DS18B20] Phat hien %d cam bien tren GPIO%d", ds18b20Count, PIN_ONEWIRE);
  DeviceAddress da;
  for (int i = 0; i < ds18b20Count; i++) {
    if (tempSensors.getAddress(da, i)) {
      tempSensors.setResolution(da, 10);
      LOG_PRINTF("   -> DS18B20[%d] ROM: %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X\n",
                 i, da[0], da[1], da[2], da[3], da[4], da[5], da[6], da[7]);
    }
  }
}

static void readDs18b20Results() {
  if (ds18b20Count == 0) return;

#if USE_FIXED_DS18B20_ADDR
  float t1 = tempSensors.getTempC(DS18B20_ADDR_SLOT1);
  float t2 = tempSensors.getTempC(DS18B20_ADDR_SLOT2);
  slots[0].setTemperature(t1);
  slots[1].setTemperature(t2);
#else
  if (ds18b20Count == 1) {
    float t = tempSensors.getTempCByIndex(0);
    for (int i = 0; i < NUM_SLOTS; i++) {
      slots[i].setTemperature(t);
    }
  } else {
    for (int i = 0; i < NUM_SLOTS; i++) {
      if (i < ds18b20Count) {
        float t = tempSensors.getTempCByIndex(i);
        slots[i].setTemperature(t);
      }
    }
  }
#endif
}

static void handleSerialCommands() {
  while (Serial.available()) {
    int key = Serial.read();
    if (key == '1' || key == '2') {
      int idx = key - '1';
      slots[idx].setRelay(!slots[idx].isRelayActive(), true);
    } else if (key == 'w') {
      slots[0].triggerWakePulse();
    } else if (key == 'W') {
      slots[1].triggerWakePulse();
    } else if (key == 'r' || key == 'R') {
      for (int i = 0; i < NUM_SLOTS; i++) slots[i].resetFault();
      EventLog::add("[SYS] Da xoa loi tat ca khay qua Serial.");
    } else if (key == 'h' || key == 'H') {
      LOG_PRINTLN("Lenh Serial: [1/2] Bat-Tat khay 1/2 | [w/W] Danh thuc khay 1/2 | [r] Xoa loi | [h] Tro giup");
    }
  }
}

void setup() {
  // 0. Dam bao Relay TAT ngay lap tuc truoc khi khoi tao bat ky ngoai vi nao
  pinMode(PIN_RELAY_SLOT1, OUTPUT);
  pinMode(PIN_RELAY_SLOT2, OUTPUT);
  digitalWrite(PIN_RELAY_SLOT1, RELAY_OFF);
  digitalWrite(PIN_RELAY_SLOT2, RELAY_OFF);

  Serial.begin(115200);
  delay(300);
  LOG_PRINTLN("\n========================================================");
  LOG_PRINTLN("   TRAM SAC PIN 18650 2 KENH (INA3221) + NLMT + MQTT    ");
  LOG_PRINTLN("========================================================");

  // 1. Khoi tao Bus I2C (GPIO21 = SDA, GPIO22 = SCL)
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);
  Wire.setTimeOut(30);

  // 2. Khoi tao INA3221 3 kenh (0x40), 2 khay sac & giam sat NLMT
  ina3221.begin();
  for (int i = 0; i < NUM_SLOTS; i++) {
    slots[i].begin();
  }
  solar.begin();

  // 3. Khoi tao 2 man hinh OLED O1 (0x3C) & O2 (0x3D)
  displays.begin();

  // 4. Quet cam bien nhiet do DS18B20 mot lan tren GPIO17
  scanDs18b20();

  // 5. Khoi dong Wi-Fi STA & MQTT (ket noi Node-RED qua Mosquitto)
  mqttBridge.begin();

  // 6. Bat Hardware Watchdog Timer (10 giay)
  initWatchdog();
  EventLog::add("[SYS] He thong san sang! (Nhan 'h' tren Serial de xem lenh)");
}

void loop() {
  esp_task_wdt_reset();
  unsigned long now = millis();

  // Xu ly Wi-Fi STA & MQTT (gui telemetry 1s, nhan lenh dieu khien)
  mqttBridge.loop();

  // Phuc hoi tu dong INA3221 neu bi mat ket noi I2C
  if (!ina3221.isOnline() && (now - lastInaRetryTime >= INA_RECONNECT_INTERVAL_MS)) {
    lastInaRetryTime = now;
    ina3221.reconnect();
  }

  // Task 1: Doc 3 kenh INA3221 & cap nhat may trang thai (moi 200ms)
  if (now - lastInaTime >= 200UL) {
    lastInaTime = now;
    for (int i = 0; i < NUM_SLOTS; i++) {
      slots[i].readPower();
      slots[i].updateStateMachine();
    }
    solar.read();
  }

  // Task 2: Doc nhiet do DS18B20 bat dong bo (moi 1000ms, khong quet bus lap lai)
  if (ds18b20Count > 0) {
    if (!isWaitingTemp && (now - lastTempReqTime >= 1000UL)) {
      tempSensors.requestTemperatures();
      lastTempReqTime = now;
      isWaitingTemp = true;
    }
    if (isWaitingTemp && (now - lastTempReqTime >= 220UL)) {
      readDs18b20Results();
      isWaitingTemp = false;
    }
  }

  // Chi quet lai bus 1-Wire moi 10s neu mat cam bien hoac chua phat hien cam bien
  bool anyTempInvalid = (!slots[0].isTempValid() || !slots[1].isTempValid());
  if (!isWaitingTemp && (ds18b20Count == 0 || anyTempInvalid) && (now - lastTempRescanMs >= 10000UL)) {
    lastTempRescanMs = now;
    scanDs18b20();
  }

  // Task 3: Dieu khien qua Serial Monitor
  handleSerialCommands();

  // Task 4: Cap nhat 2 man hinh OLED (moi 500ms)
  if (now - lastOledTime >= 500UL) {
    lastOledTime = now;
    displays.update(slots);
  }

  // Task 5: In thong so giam sat dinh ky len Serial (moi 2 giay)
  if (now - lastLogTime >= 2000UL) {
    lastLogTime = now;
    LOG_PRINTF("[DATA] S1:%.2fV/%.0fmA/%u%% (%.1fC,%s) | S2:%.2fV/%.0fmA/%u%% (%.1fC,%s) || SOL:%.2fV/%.0fmA/%.2fW (%.3fWh)\n",
               slots[0].getVoltage(), slots[0].getCurrent() * 1000.0f, slots[0].getSocPercent(),
               slots[0].getTemperature(), slots[0].getStatusText(),
               slots[1].getVoltage(), slots[1].getCurrent() * 1000.0f, slots[1].getSocPercent(),
               slots[1].getTemperature(), slots[1].getStatusText(),
               solar.getVoltage(), solar.getCurrent() * 1000.0f, solar.getPower(), solar.getEnergyWh());
  }
}

#endif // PIO_UNIT_TESTING
