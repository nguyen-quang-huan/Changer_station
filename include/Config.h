#pragma once
#include <Arduino.h>

#if __has_include("Secrets.h")
  #include "Secrets.h"
#else
  #define WIFI_SSID     "YOUR_WIFI_SSID"
  #define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif

// ============================================================================
// MQTT -> Node-RED (broker Mosquitto chay tren may tinh cua ban)
// Dat MQTT_HOST = IP LAN cua may chay Node-RED/Mosquitto trong Secrets.h
// ============================================================================
#ifndef MQTT_HOST
  #define MQTT_HOST     "192.168.1.100"
#endif
#ifndef MQTT_PORT
  #define MQTT_PORT     1883
#endif
#ifndef MQTT_USER
  #define MQTT_USER     nullptr
#endif
#ifndef MQTT_PASS
  #define MQTT_PASS     nullptr
#endif
#define MQTT_TOPIC_TELEMETRY "charger/station/telemetry"
#define MQTT_TOPIC_LWT       "charger/station/lwt"
#define MQTT_TOPIC_CONTROL   "charger/station/control"
#define MQTT_BUFFER_SIZE     1280
constexpr unsigned long MQTT_PUBLISH_MS = 1000UL;
constexpr unsigned long MQTT_RETRY_MS   = 5000UL;

// ============================================================================
// 1. CAU HINH PHAN CUNG (ESP32 DEVKIT - 2 KHAY SAC 18650 + NLMT)
// ============================================================================
#define PIN_I2C_SDA         21  // GPIO21 -> SDA (INA3221, OLED1, OLED2)
#define PIN_I2C_SCL         22  // GPIO22 -> SCL (INA3221, OLED1, OLED2)
#define PIN_ONEWIRE         17  // GPIO17 -> Bus 1-Wire DS18B20 (can tro keo 4.7k len 3.3V)

#define PIN_RELAY_1         25  // GPIO25 -> Relay dieu khien kenh sac 1
#define PIN_RELAY_2         26  // GPIO26 -> Relay dieu khien kenh sac 2

#define PIN_RELAY_SLOT1     PIN_RELAY_1
#define PIN_RELAY_SLOT2     PIN_RELAY_2

// Dia chi I2C tren bus chung (GPIO21 / GPIO22)
#define INA3221_ADDR        0x40  // Dia chi mac dinh INA3221 (A0 noi GND)
#define INA3221_CH_SOLAR    1     // Kenh 1 do Tam pin nang luong mat troi (NLMT)
#define INA3221_CH_SLOT1    2     // Kenh 2 do Khay pin 1
#define INA3221_CH_SLOT2    3     // Kenh 3 do Khay pin 2

// Gia tri dien tro Shunt (Ohm) cua tung kenh INA3221 (module mac dinh R100 = 0.1 Ohm, I_max ~ 1.638A)
// Neu tam pin NLMT co dong > 1.6A, hay thay R_shunt kenh 1 xuong 0.05 Ohm hoac 0.02 Ohm va cap nhat tai day.
constexpr float INA3221_SHUNT_OHM_SOLAR = 0.10f;
constexpr float INA3221_SHUNT_OHM_SLOT1 = 0.10f;
constexpr float INA3221_SHUNT_OHM_SLOT2 = 0.10f;

// 1: Lay tri tuyet doi dong dien (tuong thich ca 2 chieu dau day shunt)
// 0: Giu dau dong dien (phat hien dong xa nguoc khi am)
#define INA3221_USE_ABS_CURRENT 1

#define OLED_ADDR_SLOT1     0x3C  // Man hinh OLED O1 (Khay 1)
#define OLED_ADDR_SLOT2     0x3D  // Man hinh OLED O2 (Khay 2 - han lai tro dia chi sang 0x7A/0x3D)

#define NUM_SLOTS           2     // So khay sac pin 18650

// Muc kich Relay: 1 = Active HIGH (HIGH -> dong), 0 = Active LOW (LOW -> dong)
#define RELAY_ACTIVE_HIGH   1

#if RELAY_ACTIVE_HIGH
  constexpr int RELAY_ON  = HIGH;
  constexpr int RELAY_OFF = LOW;
#else
  constexpr int RELAY_ON  = LOW;
  constexpr int RELAY_OFF = HIGH;
#endif

// ============================================================================
// 2. CAU HINH DS18B20 (TUY CHON CO DINH DIA CHI ROM DE KHONG BI DAO KHAY)
// ============================================================================
// Dat thanh 1 sau khi xem dia chi ROM in ra Serial luc khoi dong
#define USE_FIXED_DS18B20_ADDR 0
#if USE_FIXED_DS18B20_ADDR
  const uint8_t DS18B20_ADDR_SLOT1[8] = {0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  const uint8_t DS18B20_ADDR_SLOT2[8] = {0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
#endif

// Dat thanh 1 de bat buoc phai co cam bien nhiet do moi cho phep sac
#define REQUIRE_TEMP_SENSOR 0

// ============================================================================
// 3. CAU HINH MANG WI-FI & HE THONG
// ============================================================================
constexpr unsigned long WIFI_CONNECT_TIMEOUT_MS    = 10000UL;
constexpr unsigned long WIFI_RECONNECT_INTERVAL_MS = 15000UL;
constexpr unsigned long INA_RECONNECT_INTERVAL_MS  = 3000UL;
constexpr uint32_t      WDT_TIMEOUT_SEC            = 10;

// ============================================================================
// 4. THAM SO NGUONG AN TOAN & LOGIC SAC PIN LI-ION 18650
// ============================================================================
constexpr float HARD_MAX_VOLTAGE          = 4.25f;   // Ngat khan cap neu qua ap (V)
constexpr float SAFE_RECOVER_V            = 4.10f;   // Muc ap an toan de xoa loi (V)
constexpr float HARD_MAX_CURRENT          = 1.50f;   // Ngat khan cap neu qua dong (A) - phu hop TP4056 1A & INA3221 0.1 Ohm
constexpr float HARD_MAX_TEMP             = 50.0f;   // Ngat khan cap neu qua nhiet (C)
constexpr float SAFE_RECOVER_TEMP         = 46.0f;   // Muc nhiet an toan de phuc hoi (C)
constexpr float BATTERY_PRESENT_V         = 1.50f;   // Nguong nhan dien co pin trong khay (V)
constexpr float FULL_CHARGE_V             = 4.15f;   // Dien ap nguong day pin (V)
constexpr float FULL_CHARGE_I             = 0.08f;   // Dong ket thuc sac (80 mA)
constexpr float MIN_CHARGE_LOAD_I         = 0.015f;  // Dong tai toi thieu khi dang sac (15 mA)
constexpr float CELL_INTERNAL_RES_OHM     = 0.08f;   // Noi tro uoc luong pin 18650 de bu ap khi tinh SoC%

constexpr unsigned long FULL_TIME_MS          = 3000UL;  // Duy tri dong thap 3s o ap cao -> Chot DAY PIN
constexpr unsigned long AUTO_CHARGE_MS        = 1500UL;  // Cho 1.5s on dinh roi tu dong dong sac
constexpr unsigned long CHARGE_GRACE_MS       = 2000UL;  // An han 2s sau khi bat relay de on dinh dong/ap
constexpr unsigned long TEMP_STALE_TIMEOUT_MS = 6000UL;  // Qua 6s khong cap nhat nhiet -> canh bao mat cam bien

// Xung danh thuc pin bi khoa BMS (kich hoat chu dong tu Web/Serial, gioi han so lan de bao ve relay)
constexpr unsigned long WAKE_INTERVAL_MS      = 2500UL;
constexpr unsigned long WAKE_DURATION_MS      = 350UL;
constexpr uint8_t       WAKE_MAX_ATTEMPTS     = 3;

enum SlotStatus : uint8_t {
  STATUS_EMPTY    = 0,
  STATUS_STANDBY  = 1,
  STATUS_CHARGING = 2,
  STATUS_FULL     = 3,
  STATUS_FAULT    = 4,
  STATUS_WAKING   = 5
};

enum FaultCode : uint8_t {
  FAULT_NONE          = 0,
  FAULT_OVER_VOLTAGE  = 1,
  FAULT_OVER_TEMP     = 2,
  FAULT_SENSOR_ERROR  = 3,
  FAULT_OVER_CURRENT  = 4,
  FAULT_TEMP_SENSOR   = 5,
  FAULT_NO_LOAD       = 6
};

#define LOG_PRINTLN(x)  Serial.println(x)
#define LOG_PRINTF(...) Serial.printf(__VA_ARGS__)
