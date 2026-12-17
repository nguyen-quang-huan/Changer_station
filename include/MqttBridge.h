#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "Config.h"
#include "BatterySlot.h"
#include "SolarMonitor.h"

class MqttBridge {
private:
  WiFiClient _wifiClient;
  PubSubClient _client;
  BatterySlot* _slots;
  SolarMonitor& _solar;

  unsigned long _lastReconnectAttempt;
  unsigned long _lastPublishTime;

  static MqttBridge* _instance;
  static void mqttCallback(char* topic, byte* payload, unsigned int length);

  void handleMessage(const char* topic, const char* payload);
  bool tryConnect();

public:
  MqttBridge(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar);
  void begin();
  void loop();
  bool publishTelemetry();
  bool isConnected();
};
