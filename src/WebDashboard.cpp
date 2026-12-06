#include "WebDashboard.h"

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Trạm Sạc Pin 18650 & NLMT</title>
  <style>
    body { font-family: system-ui, -apple-system, sans-serif; background: #0f172a; color: #f8fafc; margin: 0; padding: 16px; }
    h1 { text-align: center; font-size: 1.4rem; margin-bottom: 18px; color: #38bdf8; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(290px, 1fr)); gap: 16px; max-width: 1000px; margin: auto; }
    .card { background: #1e293b; border-radius: 12px; padding: 16px; border: 1px solid #334155; }
    .solar { border-color: #eab308; }
    .header { display: flex; justify-content: space-between; align-items: center; border-bottom: 1px solid #334155; padding-bottom: 10px; margin-bottom: 12px; }
    .title { font-weight: 700; font-size: 1.1rem; }
    .badge { padding: 4px 10px; border-radius: 999px; font-size: 0.8rem; font-weight: 600; background: #334155; }
    .row { display: flex; justify-content: space-between; margin: 8px 0; font-size: 0.95rem; }
    .val { font-weight: 700; font-variant-numeric: tabular-nums; color: #e2e8f0; }
    .actions { display: flex; gap: 8px; margin-top: 14px; }
    button { flex: 1; padding: 10px; border: none; border-radius: 8px; font-weight: 600; cursor: pointer; background: #0284c7; color: #fff; }
    button.warn { background: #dc2626; }
    button:active { opacity: 0.85; }
  </style>
</head>
<body>
  <h1>GIÁM SÁT TRẠM SẠC PIN & NĂNG LƯỢNG MẶT TRỜI</h1>
  <div class="grid">
    <div class="card">
      <div class="header"><span class="title">KHAY SẠC 1 (CH2)</span><span id="s1_st" class="badge">---</span></div>
      <div class="row"><span>Điện áp pin:</span><span id="s1_v" class="val">0.000 V</span></div>
      <div class="row"><span>Dòng sạc:</span><span id="s1_i" class="val">0 mA</span></div>
      <div class="row"><span>Công suất nạp:</span><span id="s1_p" class="val">0.00 W</span></div>
      <div class="row"><span>Nhiệt độ:</span><span id="s1_t" class="val">0.0 °C</span></div>
      <div class="row"><span>Trạng thái sạc:</span><span id="s1_r" class="val">OFF</span></div>
      <div class="actions">
        <button onclick="sendCmd(1,'toggle')">Bật / Tắt Sạc</button>
        <button class="warn" onclick="sendCmd(1,'reset')">Xóa Lỗi</button>
      </div>
    </div>

    <div class="card">
      <div class="header"><span class="title">KHAY SẠC 2 (CH3)</span><span id="s2_st" class="badge">---</span></div>
      <div class="row"><span>Điện áp pin:</span><span id="s2_v" class="val">0.000 V</span></div>
      <div class="row"><span>Dòng sạc:</span><span id="s2_i" class="val">0 mA</span></div>
      <div class="row"><span>Công suất nạp:</span><span id="s2_p" class="val">0.00 W</span></div>
      <div class="row"><span>Nhiệt độ:</span><span id="s2_t" class="val">0.0 °C</span></div>
      <div class="row"><span>Trạng thái sạc:</span><span id="s2_r" class="val">OFF</span></div>
      <div class="actions">
        <button onclick="sendCmd(2,'toggle')">Bật / Tắt Sạc</button>
        <button class="warn" onclick="sendCmd(2,'reset')">Xóa Lỗi</button>
      </div>
    </div>

    <div class="card solar">
      <div class="header"><span class="title" style="color:#facc15;">TẤM PIN MẶT TRỜI (CH1)</span><span id="sol_st" class="badge">---</span></div>
      <div class="row"><span>Điện áp phát:</span><span id="sol_v" class="val">0.000 V</span></div>
      <div class="row"><span>Dòng điện phát:</span><span id="sol_i" class="val">0 mA</span></div>
      <div class="row"><span>Công suất thu:</span><span id="sol_p" class="val" style="color:#facc15;">0.00 W</span></div>
    </div>
  </div>

  <script>
    function updateData() {
      fetch('/api/status').then(r => r.json()).then(d => {
        [d.s1, d.s2].forEach((s, idx) => {
          const p = 's' + (idx + 1);
          document.getElementById(p + '_st').innerText = s.st;
          document.getElementById(p + '_v').innerText = s.v.toFixed(3) + ' V';
          document.getElementById(p + '_i').innerText = Math.round(s.i * 1000) + ' mA';
          document.getElementById(p + '_p').innerText = (s.v * s.i).toFixed(2) + ' W';
          document.getElementById(p + '_t').innerText = s.t.toFixed(1) + ' °C';
          document.getElementById(p + '_r').innerText = s.r ? 'ON' : 'OFF';
        });
        document.getElementById('sol_st').innerText = d.solar.on ? 'ONLINE' : 'OFFLINE';
        document.getElementById('sol_v').innerText = d.solar.v.toFixed(3) + ' V';
        document.getElementById('sol_i').innerText = Math.round(d.solar.i * 1000) + ' mA';
        document.getElementById('sol_p').innerText = d.solar.p.toFixed(2) + ' W';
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

WebDashboard::WebDashboard(BatterySlot slots[NUM_SLOTS], SolarMonitor& solar)
  : _server(80), _slots(slots), _solar(solar) {}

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
  _server.on("/api/control", HTTP_GET, [this]() { handleControl(); });
  _server.begin();
}

void WebDashboard::handleClient() {
  _server.handleClient();
}

void WebDashboard::handleRoot() {
  _server.send_P(200, "text/html", INDEX_HTML);
}

void WebDashboard::handleStatus() {
  char json[420];
  snprintf(json, sizeof(json),
    "{\"s1\":{\"v\":%.3f,\"i\":%.3f,\"t\":%.1f,\"r\":%d,\"st\":\"%s\"},"
    "\"s2\":{\"v\":%.3f,\"i\":%.3f,\"t\":%.1f,\"r\":%d,\"st\":\"%s\"},"
    "\"solar\":{\"on\":%d,\"v\":%.3f,\"i\":%.3f,\"p\":%.2f}}",
    _slots[0].getVoltage(), _slots[0].getCurrent(), _slots[0].getTemperature(),
    _slots[0].isRelayActive() ? 1 : 0, _slots[0].getStatusText(),
    _slots[1].getVoltage(), _slots[1].getCurrent(), _slots[1].getTemperature(),
    _slots[1].isRelayActive() ? 1 : 0, _slots[1].getStatusText(),
    _solar.isOnline() ? 1 : 0, _solar.getVoltage(), _solar.getCurrent(), _solar.getPower()
  );
  _server.send(200, "application/json", json);
}

void WebDashboard::handleControl() {
  int slot = _server.arg("slot").toInt();
  String cmd = _server.arg("cmd");
  if (slot >= 1 && slot <= NUM_SLOTS) {
    int idx = slot - 1;
    if (cmd == "toggle") {
      _slots[idx].setRelay(!_slots[idx].isRelayActive(), true);
    } else if (cmd == "reset") {
      _slots[idx].resetFault();
    }
  }
  _server.send(200, "text/plain", "OK");
}