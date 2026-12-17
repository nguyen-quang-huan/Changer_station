#include "MqttBridge.h"
#include "Telemetry.h"
#include <string.h>
#include <stdlib.h>

MqttBridge* MqttBridge::_instance = nullptr;

MqttBridge::MqttBridge(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar)
  : _client(_wifiClient),
    _slots(slots),
    _solar(solar),
    _lastReconnectAttempt(0),
    _lastPublishTime(0) {
  _instance = this;
}

void MqttBridge::begin() {
#if MQTT_ENABLED
  _client.setServer(MQTT_BROKER, MQTT_PORT);
  _client.setBufferSize(1024);
  _client.setKeepAlive(15);
  _client.setCallback(MqttBridge::mqttCallback);
  LOG_PRINTF("[MQTT] Khoi tao Bridge -> Broker %s:%d (Topic: %s)\n",
             MQTT_BROKER, MQTT_PORT, MQTT_TOPIC_TELEMETRY);
#else
  LOG_PRINTLN("[MQTT] Da tat trong Config.h (MQTT_ENABLED = 0).");
#endif
}

bool MqttBridge::isConnected() {
#if MQTT_ENABLED
  return _client.connected();
#else
  return false;
#endif
}

void MqttBridge::mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (!_instance) return;
  char buf[256];
  size_t copyLen = (length < sizeof(buf) - 1) ? length : (sizeof(buf) - 1);
  if (copyLen > 0 && payload != nullptr) {
    memcpy(buf, payload, copyLen);
  }
  buf[copyLen] = '\0';
  _instance->handleMessage(topic, buf);
}

static bool extractJsonInt(const char* json, const char* key, int& outVal) {
  if (!json || !key) return false;
  char pattern[32];
  snprintf(pattern, sizeof(pattern), "\"%s\"", key);
  const char* p = strstr(json, pattern);
  if (!p) return false;
  p = strchr(p + strlen(pattern), ':');
  if (!p) return false;
  p++;
  while (*p == ' ' || *p == '\t' || *p == '"') p++;
  if (*p == '\0') return false;
  outVal = atoi(p);
  return true;
}

static bool extractJsonString(const char* json, const char* key, char* outBuf, size_t outSize) {
  if (!json || !key || !outBuf || outSize == 0) return false;
  outBuf[0] = '\0';
  char pattern[32];
  snprintf(pattern, sizeof(pattern), "\"%s\"", key);
  const char* p = strstr(json, pattern);
  if (!p) return false;
  p = strchr(p + strlen(pattern), ':');
  if (!p) return false;
  p = strchr(p, '"');
  if (!p) return false;
  p++;
  size_t i = 0;
  while (p[i] != '\0' && p[i] != '"' && i + 1 < outSize) {
    outBuf[i] = p[i];
    i++;
  }
  outBuf[i] = '\0';
  return (i > 0);
}

void MqttBridge::handleMessage(const char* topic, const char* payload) {
  if (!topic || !payload) return;
  if (strcmp(topic, MQTT_TOPIC_CONTROL) != 0) return;

  LOG_PRINTF("[MQTT] Nhan lenh (%s): %s\n", topic, payload);

  int slot = 0;
  char cmd[24] = {0};

  if (strchr(payload, '{') != nullptr) {
    extractJsonInt(payload, "slot", slot);
    extractJsonString(payload, "cmd", cmd, sizeof(cmd));
  } else {
    const char* colon = strchr(payload, ':');
    if (colon != nullptr) {
      slot = atoi(payload);
      snprintf(cmd, sizeof(cmd), "%s", colon + 1);
    } else {
      snprintf(cmd, sizeof(cmd), "%s", payload);
    }
  }

  if (executeSlotCommand(_slots, slot, cmd)) {
    publishTelemetry();
  } else {
    LOG_PRINTF("[MQTT] Lenh khong hop le (slot=%d, cmd=%s)\n", slot, cmd);
  }
}

bool MqttBridge::tryConnect() {
  if (WiFi.status() != WL_CONNECTED) return false;

  bool ok = false;
  if (strlen(MQTT_USER) > 0) {
    ok = _client.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS,
                         MQTT_TOPIC_STATUS, 0, true, "offline");
  } else {
    ok = _client.connect(MQTT_CLIENT_ID,
                         MQTT_TOPIC_STATUS, 0, true, "offline");
  }

  if (ok) {
    LOG_PRINTLN("[MQTT] Ket noi Broker THANH CONG!");
    _client.publish(MQTT_TOPIC_STATUS, "online", true);
    _client.subscribe(MQTT_TOPIC_CONTROL);
    publishTelemetry();
  } else {
    LOG_PRINTF("[MQTT] Ket noi that bai (rc=%d), thu lai sau %lus.\n",
               _client.state(), MQTT_RECONNECT_MS / 1000UL);
  }
  return ok;
}

bool MqttBridge::publishTelemetry() {
#if MQTT_ENABLED
  if (!_client.connected()) return false;
  char json[1024];
  size_t len = buildTelemetryJson(json, sizeof(json), _slots, _solar, true);
  if (len == 0) return false;
  bool ok = _client.publish(MQTT_TOPIC_TELEMETRY, json, false);
  if (ok) {
    _lastPublishTime = millis();
  }
  return ok;
#else
  return false;
#endif
}

void MqttBridge::loop() {
#if MQTT_ENABLED
  if (WiFi.status() != WL_CONNECTED) return;

  unsigned long now = millis();
  if (!_client.connected()) {
    if (_lastReconnectAttempt == 0 || (now - _lastReconnectAttempt >= MQTT_RECONNECT_MS)) {
      _lastReconnectAttempt = now;
      tryConnect();
    }
    return;
  }

  _client.loop();

  if (now - _lastPublishTime >= MQTT_PUBLISH_MS) {
    publishTelemetry();
  }
#endif
}
