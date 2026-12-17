#pragma once
#include <Arduino.h>
#include "Config.h"
#include "BatterySlot.h"
#include "SolarMonitor.h"

// Tạo chuỗi JSON thống nhất cho cả HTTP (/api/status) và MQTT (charger/station/telemetry)
size_t buildTelemetryJson(char* out, size_t outSize,
                          BatterySlot slots[NUM_SLOTS],
                          SolarMonitor& solar,
                          bool mqttConnected);

// Thực thi lệnh điều khiển cho khay pin (toggle, on, off, reset, stop_all, reset_all)
bool executeSlotCommand(BatterySlot slots[NUM_SLOTS], int slot, const char* cmd);
