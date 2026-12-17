#include "Telemetry.h"
#include <WiFi.h>
#include <string.h>

static void sanitizeJsonStr(const char* src, char* dst, size_t dstSize) {
  if (!src || dstSize == 0) {
    if (dstSize > 0) dst[0] = '\0';
    return;
  }
  size_t j = 0;
  for (size_t i = 0; src[i] != '\0' && j + 2 < dstSize; i++) {
    char c = src[i];
    if (c == '"' || c == '\\') {
      dst[j++] = '\\';
    }
    if ((uint8_t)c >= 0x20) {
      dst[j++] = c;
    }
  }
  dst[j] = '\0';
}

size_t buildTelemetryJson(char* out, size_t outSize,
                          BatterySlot slots[NUM_SLOTS],
                          SolarMonitor& solar,
                          bool mqttConnected) {
  if (!out || outSize == 0) return 0;

  bool wifiOk = (WiFi.status() == WL_CONNECTED);
  char safeSsid[48];
  char ipStr[20];
  int rssi = 0;

  if (wifiOk) {
    String ssid = WiFi.SSID();
    sanitizeJsonStr(ssid.c_str(), safeSsid, sizeof(safeSsid));
    String ip = WiFi.localIP().toString();
    snprintf(ipStr, sizeof(ipStr), "%s", ip.c_str());
    rssi = WiFi.RSSI();
  } else {
    snprintf(safeSsid, sizeof(safeSsid), "%s", "");
    snprintf(ipStr, sizeof(ipStr), "%s", "0.0.0.0");
  }

  float s1p = slots[0].getPower();
  float s2p = (NUM_SLOTS >= 2) ? slots[1].getPower() : 0.0f;
  float loadW = s1p + s2p;
  float busEstW = (loadW > 0.02f) ? (loadW / CHARGER_EFFICIENCY) : 0.0f;

  bool solarOn = solar.isOnline();
  float solarV = solarOn ? solar.getVoltage() : 0.0f;
  float solarI = solarOn ? solar.getCurrent() : 0.0f;
  float solarW = solarOn ? solar.getPower() : 0.0f;

  // Logic nhận diện nhánh cấp nguồn qua mạch ghép Diode (OR-ing Diode)
  bool dSolar = (solarOn && solarI >= SOLAR_ACTIVE_CURRENT_A && solarV >= SOLAR_ACTIVE_VOLTAGE_V);
  float gridEstW = 0.0f;
  float solarPct = 0.0f;
  bool dGrid = false;
  const char* mode = "STANDBY";

  if (busEstW <= 0.02f) {
    gridEstW = 0.0f;
    solarPct = dSolar ? 100.0f : 0.0f;
    dGrid = false;
    mode = dSolar ? "SOLAR_IDLE" : "STANDBY";
  } else {
    float effectiveSolarW = dSolar ? ((solarW < busEstW) ? solarW : busEstW) : 0.0f;
    gridEstW = busEstW - effectiveSolarW;
    if (gridEstW < 0.05f) {
      gridEstW = 0.0f;
    }
    solarPct = (busEstW > 0.0f) ? (effectiveSolarW / busEstW) * 100.0f : 0.0f;
    if (solarPct > 100.0f) solarPct = 100.0f;
    if (solarPct < 0.0f) solarPct = 0.0f;

    dGrid = (gridEstW >= 0.05f);
    if (dSolar && !dGrid) {
      mode = "SOLAR";
    } else if (dSolar && dGrid) {
      mode = "HYBRID";
    } else {
      mode = "GRID";
    }
  }

  int written = snprintf(
    out, outSize,
    "{\"ts\":%lu,"
    "\"wifi\":{\"ssid\":\"%s\",\"rssi\":%d,\"ip\":\"%s\"},"
    "\"mqtt\":%d,"
    "\"s1\":{\"v\":%.3f,\"i\":%.3f,\"p\":%.3f,\"t\":%.1f,\"r\":%d,\"st\":\"%s\",\"code\":%d,\"fault\":%d,\"paused\":%d,\"online\":%d,\"mah\":%.1f,\"wh\":%.3f},"
    "\"s2\":{\"v\":%.3f,\"i\":%.3f,\"p\":%.3f,\"t\":%.1f,\"r\":%d,\"st\":\"%s\",\"code\":%d,\"fault\":%d,\"paused\":%d,\"online\":%d,\"mah\":%.1f,\"wh\":%.3f},"
    "\"solar\":{\"on\":%d,\"v\":%.3f,\"i\":%.3f,\"p\":%.2f},"
    "\"power\":{\"mode\":\"%s\",\"load_w\":%.2f,\"bus_est_w\":%.2f,\"solar_w\":%.2f,\"grid_est_w\":%.2f,\"solar_pct\":%.1f,\"grid_v_nom\":%.2f,\"d_solar\":%d,\"d_grid\":%d},"
    "\"limits\":{\"max_v\":%.2f,\"full_v\":%.2f,\"full_i\":%.3f,\"max_t\":%.1f}}",
    (unsigned long)millis(),
    safeSsid, rssi, ipStr,
    mqttConnected ? 1 : 0,
    slots[0].getVoltage(), slots[0].getCurrent(), s1p, slots[0].getTemperature(),
    slots[0].isRelayActive() ? 1 : 0, slots[0].getStatusText(),
    (int)slots[0].getStatus(), (int)slots[0].getFault(),
    slots[0].isManualPaused() ? 1 : 0, slots[0].isOnline() ? 1 : 0,
    slots[0].getSessionMah(), slots[0].getSessionWh(),
    slots[1].getVoltage(), slots[1].getCurrent(), s2p, slots[1].getTemperature(),
    slots[1].isRelayActive() ? 1 : 0, slots[1].getStatusText(),
    (int)slots[1].getStatus(), (int)slots[1].getFault(),
    slots[1].isManualPaused() ? 1 : 0, slots[1].isOnline() ? 1 : 0,
    slots[1].getSessionMah(), slots[1].getSessionWh(),
    solarOn ? 1 : 0, solarV, solarI, solarW,
    mode, loadW, busEstW, solarW, gridEstW, solarPct, GRID_ADAPTER_NOMINAL_V,
    dSolar ? 1 : 0, dGrid ? 1 : 0,
    HARD_MAX_VOLTAGE, FULL_CHARGE_V, FULL_CHARGE_I, HARD_MAX_TEMP
  );

  if (written <= 0 || (size_t)written >= outSize) {
    return 0;
  }
  return (size_t)written;
}

bool executeSlotCommand(BatterySlot slots[NUM_SLOTS], int slot, const char* cmd) {
  if (!cmd || cmd[0] == '\0') return false;

  if (strcmp(cmd, "stop_all") == 0) {
    for (int i = 0; i < NUM_SLOTS; i++) {
      slots[i].setRelay(false, true);
    }
    LOG_PRINTLN("[CMD] NGAT KHAN CAP TOAN BO CAC KHAY SAC!");
    return true;
  }

  if (strcmp(cmd, "reset_all") == 0) {
    for (int i = 0; i < NUM_SLOTS; i++) {
      slots[i].resetFault();
    }
    LOG_PRINTLN("[CMD] DA XOA LOI TOAN BO CAC KHAY SAC.");
    return true;
  }

  if (slot < 1 || slot > NUM_SLOTS) {
    return false;
  }

  int idx = slot - 1;
  if (strcmp(cmd, "toggle") == 0) {
    slots[idx].setRelay(!slots[idx].isRelayActive(), true);
    return true;
  }
  if (strcmp(cmd, "on") == 0) {
    return slots[idx].setRelay(true, true);
  }
  if (strcmp(cmd, "off") == 0) {
    return slots[idx].setRelay(false, true);
  }
  if (strcmp(cmd, "reset") == 0) {
    slots[idx].resetFault();
    return true;
  }
  return false;
}
