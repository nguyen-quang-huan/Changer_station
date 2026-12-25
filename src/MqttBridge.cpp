#include "MqttBridge.h"
#include "EventLog.h"

static int slotJson(char* b, size_t n, const BatterySlot& s) {
  return snprintf(b, n,
    "{\"v\":%.3f,\"i\":%.3f,\"p\":%.3f,\"t\":%.1f,\"tv\":%d,\"r\":%d,\"st\":\"%s\","
    "\"code\":%u,\"fault\":%u,\"paused\":%d,\"online\":%d,\"err\":\"%s\","
    "\"soc\":%u,\"mah\":%.1f,\"wh\":%.3f,\"sec\":%lu}",
    s.getVoltage(), s.getCurrent(), s.getPower(), s.getTemperature(),
    s.isTempValid() ? 1 : 0, s.isRelayActive() ? 1 : 0, s.getStatusText(),
    (unsigned)s.getStatus(), (unsigned)s.getFault(), s.isManualPaused() ? 1 : 0,
    s.isOnline() ? 1 : 0, s.getFaultDetail(),
    (unsigned)s.getSocPercent(), s.getChargedMah(), s.getChargedWh(),
    (unsigned long)s.getChargeSeconds());
}

// Tim gia tri cua "key" trong JSON phang don gian
static bool jsonGet(const char* json, const char* key, char* out, size_t outLen) {
  char pat[24];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char* p = strstr(json, pat);
  if (!p) return false;
  p = strchr(p + strlen(pat), ':');
  if (!p) return false;
  p++;
  while (*p == ' ' || *p == '"') p++;
  size_t n = 0;
  while (*p && *p != '"' && *p != ',' && *p != '}' && *p != ' ' && n < outLen - 1) out[n++] = *p++;
  out[n] = '\0';
  return n > 0;
}

MqttBridge::MqttBridge(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar)
  : _client(_net),
    _slots(slots),
    _solar(solar),
    _ds18b20Count(0),
    _lastWifiTryMs(0),
    _lastMqttTryMs(0),
    _lastPubMs(0) {}

void MqttBridge::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  LOG_PRINTF("[WIFI] Dang ket noi toi %s", WIFI_SSID);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < WIFI_CONNECT_TIMEOUT_MS) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    EventLog::add("[WIFI] Da ket noi %s (IP: %s, RSSI: %d dBm)",
                  WIFI_SSID, WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    EventLog::add("[WIFI] Chua ket noi duoc %s, se tu dong thu lai!", WIFI_SSID);
  }

  _client.setServer(MQTT_HOST, MQTT_PORT);
  _client.setBufferSize(MQTT_BUFFER_SIZE);
  _client.setSocketTimeout(2);
  _client.setKeepAlive(10);
  _client.setCallback([this](char* t, uint8_t* p, unsigned int l) { onMessage(t, p, l); });

  if (WiFi.status() == WL_CONNECTED) {
    connectNow();
  }
}

bool MqttBridge::connectNow() {
  char clientId[32];
  snprintf(clientId, sizeof(clientId), "changer-%06X", (unsigned)(ESP.getEfuseMac() & 0xFFFFFF));
  bool ok = _client.connect(clientId, MQTT_USER, MQTT_PASS,
                            MQTT_TOPIC_LWT, 0, true, "offline");
  if (ok) {
    _client.publish(MQTT_TOPIC_LWT, "online", true);
    _client.subscribe(MQTT_TOPIC_CONTROL);
    EventLog::add("[MQTT] Da ket noi %s:%d", MQTT_HOST, MQTT_PORT);
    publishTelemetry();
  } else {
    EventLog::add("[MQTT] Ket noi %s:%d that bai (rc=%d) - Kiem tra IP/Mosquitto/Firewall",
                  MQTT_HOST, MQTT_PORT, _client.state());
  }
  return ok;
}

size_t MqttBridge::buildStatusJson(char* buf, size_t len) {
  char s1[256], s2[256];
  slotJson(s1, sizeof(s1), _slots[0]);
  slotJson(s2, sizeof(s2), _slots[1]);

  char ip[20];
  int rssi = 0;
  if (WiFi.status() == WL_CONNECTED) {
    snprintf(ip, sizeof(ip), "%s", WiFi.localIP().toString().c_str());
    rssi = WiFi.RSSI();
  } else {
    snprintf(ip, sizeof(ip), "0.0.0.0");
  }

  int n = snprintf(buf, len,
    "{\"ts\":%lu,\"wifi\":{\"ssid\":\"%s\",\"rssi\":%d,\"ip\":\"%s\"},\"mqtt\":%d,"
    "\"s1\":%s,\"s2\":%s,"
    "\"solar\":{\"on\":%d,\"v\":%.3f,\"i\":%.3f,\"p\":%.3f,\"pk\":%.2f,\"wh\":%.3f},"
    "\"limits\":{\"max_v\":%.2f,\"full_v\":%.2f,\"full_i\":%.2f,\"max_t\":%.1f},"
    "\"sys\":{\"up\":%lu,\"ds\":%d}}",
    (unsigned long)millis(), WIFI_SSID, rssi, ip, _client.connected() ? 1 : 0,
    s1, s2,
    _solar.isOnline() ? 1 : 0, _solar.getVoltage(), _solar.getCurrent(),
    _solar.getPower(), _solar.getPeakPower(), _solar.getEnergyWh(),
    HARD_MAX_VOLTAGE, FULL_CHARGE_V, FULL_CHARGE_I, HARD_MAX_TEMP,
    (unsigned long)(millis() / 1000UL), _ds18b20Count);
  return (n > 0) ? (size_t)n : 0;
}

void MqttBridge::publishTelemetry() {
  if (!_client.connected()) return;
  static char buf[MQTT_BUFFER_SIZE];
  size_t n = buildStatusJson(buf, sizeof(buf));
  if (n > 0 && n < sizeof(buf)) {
    _client.publish(MQTT_TOPIC_TELEMETRY, (const uint8_t*)buf, n, false);
    _lastPubMs = millis();
  }
}

bool MqttBridge::applyControl(int slot, const char* cmd) {
  if (!strcmp(cmd, "reset_solar")) {
    _solar.resetEnergy();
    EventLog::add("[SOLAR] Da dat lai san luong Wh.");
    return true;
  }
  if (!strcmp(cmd, "stop_all")) {
    for (int i = 0; i < NUM_SLOTS; i++) _slots[i].setRelay(false, true);
    EventLog::add("[SYS] NGAT KHAN CAP toan tram.");
    return true;
  }
  if (!strcmp(cmd, "reset_all")) {
    for (int i = 0; i < NUM_SLOTS; i++) _slots[i].resetFault();
    EventLog::add("[SYS] Da xoa loi tat ca khay.");
    return true;
  }
  if (slot < 1 || slot > NUM_SLOTS) return false;
  BatterySlot& s = _slots[slot - 1];
  if (!strcmp(cmd, "toggle"))      s.setRelay(!s.isRelayActive(), true);
  else if (!strcmp(cmd, "on"))     s.setRelay(true, true);
  else if (!strcmp(cmd, "off"))    s.setRelay(false, true);
  else if (!strcmp(cmd, "reset")) { s.resetFault(); EventLog::add("[KHE %d] Xoa loi thu cong.", slot); }
  else if (!strcmp(cmd, "wake"))   s.triggerWakePulse();
  else return false;
  return true;
}

void MqttBridge::onMessage(char* topic, uint8_t* payload, unsigned int len) {
  char body[96];
  size_t n = (len < sizeof(body) - 1) ? len : sizeof(body) - 1;
  memcpy(body, payload, n);
  body[n] = '\0';

  char slotStr[8] = "0";
  char cmd[24];
  jsonGet(body, "slot", slotStr, sizeof(slotStr));
  if (!jsonGet(body, "cmd", cmd, sizeof(cmd))) return;
  if (applyControl(atoi(slotStr), cmd)) {
    publishTelemetry();
  }
}

void MqttBridge::loop() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (now - _lastWifiTryMs >= WIFI_RECONNECT_INTERVAL_MS) {
      _lastWifiTryMs = now;
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  if (!_client.connected()) {
    if (now - _lastMqttTryMs >= MQTT_RETRY_MS) {
      _lastMqttTryMs = now;
      connectNow();
    }
    return;
  }

  _client.loop();

  if (now - _lastPubMs >= MQTT_PUBLISH_MS) {
    publishTelemetry();
  }
}
