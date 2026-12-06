#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "Config.h"
#include "BatterySlot.h"
#include "SolarMonitor.h"

class WebDashboard {
private:
  WebServer _server;
  BatterySlot* _slots;
  SolarMonitor& _solar;

  void handleRoot();
  void handleStatus();
  void handleControl();

public:
  WebDashboard(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar);
  void begin();
  void handleClient();
};