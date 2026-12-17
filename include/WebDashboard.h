#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "Config.h"
#include "BatterySlot.h"
#include "SolarMonitor.h"

class MqttBridge;

class WebDashboard {
private:
  WebServer _server;
  BatterySlot* _slots;
  SolarMonitor& _solar;
  MqttBridge* _mqtt;

  void sendCorsHeaders();
  void handleOptions();
  void handleRoot();
  void handleStatus();
  void handleControl();

public:
  WebDashboard(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar, MqttBridge* mqtt = nullptr);
  void begin();
  void handleClient();
};