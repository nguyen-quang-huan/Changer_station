#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "Config.h"
#include "BatterySlot.h"
#include "SolarMonitor.h"

// Giao tiep thuan MQTT <-> Node-RED (khong dung HTTP WebServer tren ESP32):
//   publish   charger/station/telemetry (JSON, moi 1s)
//   publish   charger/station/lwt       ("online"/"offline", retained, LWT)
//   subscribe charger/station/control   ({"slot":1,"cmd":"toggle"})
class MqttBridge {
private:
  WiFiClient _net;
  PubSubClient _client;
  BatterySlot* _slots;
  SolarMonitor& _solar;
  int _ds18b20Count;

  unsigned long _lastWifiTryMs;
  unsigned long _lastMqttTryMs;
  unsigned long _lastPubMs;

  bool connectNow();
  void publishTelemetry();
  void onMessage(char* topic, uint8_t* payload, unsigned int len);

public:
  MqttBridge(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar);
  void begin();
  void loop();
  bool connected() { return _client.connected(); }
  void setSensorCount(int ds18b20Count) { _ds18b20Count = ds18b20Count; }

  size_t buildStatusJson(char* buf, size_t len);
  // cmd: toggle|on|off|reset|wake|stop_all|reset_all|reset_solar
  bool applyControl(int slot, const char* cmd);
};
