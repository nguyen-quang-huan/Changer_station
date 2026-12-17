#include "WebDashboard.h"
#include "MqttBridge.h"
#include "Telemetry.h"

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Trạm Sạc Pin 18650 &amp; NLMT (ESP32)</title>
  <style>
    body { font-family: system-ui, -apple-system, sans-serif; background: #0f172a; color: #f8fafc; margin: 0; padding: 16px; }
    .top { max-width: 1020px; margin: 0 auto 16px; display: flex; flex-wrap: wrap; justify-content: space-between; align-items: center; gap: 10px; }
    h1 { font-size: 1.25rem; margin: 0; color: #38bdf8; }
    .pill { padding: 5px 12px; border-radius: 999px; font-size: 0.8rem; font-weight: 700; background: #1e293b; border: 1px solid #475569; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(290px, 1fr)); gap: 16px; max-width: 1020px; margin: auto; }
    .card { background: #1b2336; border-radius: 12px; padding: 16px; border: 1px solid #334155; }
    .solar { border-color: #f59e0b; }
    .header { display: flex; justify-content: space-between; align-items: center; border-bottom: 1px solid #334155; padding-bottom: 10px; margin-bottom: 12px; }
    .title { font-weight: 700; font-size: 1.05rem; }
    .badge { padding: 4px 10px; border-radius: 999px; font-size: 0.78rem; font-weight: 700; background: #334155; }
    .row { display: flex; justify-content: space-between; margin: 8px 0; font-size: 0.92rem; color: #cbd5e1; }
    .val { font-weight: 700; font-variant-numeric: tabular-nums; color: #f8fafc; }
    .actions { display: flex; gap: 8px; margin-top: 14px; }
    button { flex: 1; min-height: 44px; padding: 10px; border: none; border-radius: 8px; font-weight: 600; cursor: pointer; background: #0284c7; color: #fff; }
    button.warn { background: #dc2626; }
    button.estop { flex: 0 0 auto; padding: 10px 14px; background: #dc2626; }
    button:active { opacity: 0.85; }
  </style>
</head>
<body>
  <div class="top">
    <div>
      <h1>TRẠM SẠC PIN 18650 HYBRID NLMT + LƯỚI 5V</h1>
      <div style="font-size:0.82rem;color:#94a3b8;margin-top:4px;">Giao diện dự phòng trên ESP32 &bull; Diode ghép nguồn</div>
    </div>
    <div style="display:flex;gap:8px;align-items:center;">
      <span id="pwr_mode" class="pill">CHỜ TẢI</span>
      <button class="estop" onclick="sendCmd(0,'stop_all')">NGẮT KHẨN CẤP</button>
    </div>
  </div>

  <div class="grid">
    <div class="card">
      <div class="header"><span class="title">KHAY SẠC 1 (CH2)</span><span id="s1_st" class="badge">---</span></div>
      <div class="row"><span>Điện áp pin:</span><span id="s1_v" class="val">0.000 V</span></div>
      <div class="row"><span>Dòng sạc:</span><span id="s1_i" class="val">0 mA</span></div>
      <div class="row"><span>Công suất / Phiên:</span><span id="s1_p" class="val">0.00 W</span></div>
      <div class="row"><span>Nhiệt độ:</span><span id="s1_t" class="val">0.0 &deg;C</span></div>
      <div class="row"><span>Relay R1:</span><span id="s1_r" class="val">OFF</span></div>
      <div class="actions">
        <button onclick="sendCmd(1,'toggle')">Bật / Tắt Sạc</button>
        <button class="warn" onclick="sendCmd(1,'reset')">Xóa Lỗi</button>
      </div>
    </div>

    <div class="card">
      <div class="header"><span class="title">KHAY SẠC 2 (CH3)</span><span id="s2_st" class="badge">---</span></div>
      <div class="row"><span>Điện áp pin:</span><span id="s2_v" class="val">0.000 V</span></div>
      <div class="row"><span>Dòng sạc:</span><span id="s2_i" class="val">0 mA</span></div>
      <div class="row"><span>Công suất / Phiên:</span><span id="s2_p" class="val">0.00 W</span></div>
      <div class="row"><span>Nhiệt độ:</span><span id="s2_t" class="val">0.0 &deg;C</span></div>
      <div class="row"><span>Relay R2:</span><span id="s2_r" class="val">OFF</span></div>
      <div class="actions">
        <button onclick="sendCmd(2,'toggle')">Bật / Tắt Sạc</button>
        <button class="warn" onclick="sendCmd(2,'reset')">Xóa Lỗi</button>
      </div>
    </div>

    <div class="card solar">
      <div class="header"><span class="title" style="color:#fbbf24;">NGUỒN GHÉP DIODE (CH1 + 5V)</span><span id="sol_st" class="badge">---</span></div>
      <div class="row"><span>Áp tấm NLMT (D1):</span><span id="sol_v" class="val">0.000 V</span></div>
      <div class="row"><span>Dòng tấm NLMT:</span><span id="sol_i" class="val">0 mA</span></div>
      <div class="row"><span>Công suất NLMT:</span><span id="sol_p" class="val" style="color:#fbbf24;">0.00 W</span></div>
      <div class="row"><span>Lưới 5V (D2 ước tính):</span><span id="grid_p" class="val" style="color:#38bdf8;">0.00 W</span></div>
      <div class="row"><span>Tỷ lệ NLMT / MQTT:</span><span id="sol_pct" class="val">0%</span></div>
    </div>
  </div>

  <script>
    const MODE_TEXT = {
      SOLAR: '100% NLMT (D1)',
      HYBRID: 'KẾT HỢP D1 + D2',
      GRID: 'ĐIỆN LƯỚI 5V (D2)',
      SOLAR_IDLE: 'NLMT SẴN SÀNG',
      STANDBY: 'CHỜ TẢI'
    };
    function updateData() {
      fetch('/api/status').then(r => r.json()).then(d => {
        [d.s1, d.s2].forEach((s, idx) => {
          const p = 's' + (idx + 1);
          document.getElementById(p + '_st').innerText = s.st;
          document.getElementById(p + '_v').innerText = s.v.toFixed(3) + ' V';
          document.getElementById(p + '_i').innerText = Math.round(s.i * 1000) + ' mA';
          document.getElementById(p + '_p').innerText = s.p.toFixed(2) + ' W (' + Math.round(s.mah) + ' mAh)';
          document.getElementById(p + '_t').innerText = s.t.toFixed(1) + ' °C';
          document.getElementById(p + '_r').innerText = s.r ? 'ON' : 'OFF';
        });
        document.getElementById('sol_st').innerText = d.solar.on ? 'ONLINE' : 'OFFLINE';
        document.getElementById('sol_v').innerText = d.solar.v.toFixed(3) + ' V';
        document.getElementById('sol_i').innerText = Math.round(d.solar.i * 1000) + ' mA';
        document.getElementById('sol_p').innerText = d.solar.p.toFixed(2) + ' W';
        document.getElementById('grid_p').innerText = d.power.grid_est_w.toFixed(2) + ' W';
        document.getElementById('sol_pct').innerText = Math.round(d.power.solar_pct) + '% | ' + (d.mqtt ? 'MQTT OK' : 'HTTP');
        document.getElementById('pwr_mode').innerText = MODE_TEXT[d.power.mode] || d.power.mode;
      }).catch(() => {});
    }
    function sendCmd(slot, cmd) {
      fetch(`/api/control?slot=${slot}&cmd=${cmd}`).then(() => updateData());
    }
    setInterval(updateData, 1000);
    updateData();
  </script>
</body>
</html>
)rawliteral";

WebDashboard::WebDashboard(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar, MqttBridge* mqtt)
  : _server(80), _slots(slots), _solar(solar), _mqtt(mqtt) {}

void WebDashboard::sendCorsHeaders() {
  _server.sendHeader("Access-Control-Allow-Origin", "*");
  _server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  _server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void WebDashboard::handleOptions() {
  sendCorsHeaders();
  _server.send(204);
}

void WebDashboard::begin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  LOG_PRINTF("[WIFI] Dang ket noi toi %s", WIFI_SSID);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000UL) {
    delay(300);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    LOG_PRINTF("[WIFI] DA KET NOI! Truy cap Web tai: http://%s\n", WiFi.localIP().toString().c_str());
  } else {
    LOG_PRINTLN("[WIFI] Ket noi that bai! He thong van chay doc lap offline.");
  }

  _server.on("/", HTTP_GET, [this]() { handleRoot(); });
  _server.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
  _server.on("/api/status", HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.on("/api/control", HTTP_GET, [this]() { handleControl(); });
  _server.on("/api/control", HTTP_POST, [this]() { handleControl(); });
  _server.on("/api/control", HTTP_OPTIONS, [this]() { handleOptions(); });
  _server.begin();
}

void WebDashboard::handleClient() {
  _server.handleClient();
}

void WebDashboard::handleRoot() {
  _server.send_P(200, "text/html", INDEX_HTML);
}

void WebDashboard::handleStatus() {
  sendCorsHeaders();
  char json[1024];
  bool mqttOk = (_mqtt != nullptr) && _mqtt->isConnected();
  size_t len = buildTelemetryJson(json, sizeof(json), _slots, _solar, mqttOk);
  if (len == 0) {
    _server.send(500, "application/json", "{\"ok\":false,\"error\":\"json_overflow\"}");
    return;
  }
  _server.send(200, "application/json", json);
}

void WebDashboard::handleControl() {
  sendCorsHeaders();
  int slot = _server.arg("slot").toInt();
  String cmd = _server.arg("cmd");
  bool ok = executeSlotCommand(_slots, slot, cmd.c_str());
  if (ok && _mqtt != nullptr) {
    _mqtt->publishTelemetry();
  }
  char resp[96];
  snprintf(resp, sizeof(resp), "{\"ok\":%s,\"slot\":%d,\"cmd\":\"%s\"}",
           ok ? "true" : "false", slot, cmd.c_str());
  _server.send(ok ? 200 : 400, "application/json", resp);
}
