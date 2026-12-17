/**
 * Trình tạo Node-RED flows.json từ nodered/dashboard.html.
 * Chỉ sử dụng các node lõi mặc định của Node-RED (không cần cài thêm palette).
 * Chạy: node nodered/sync-flow.js
 */
'use strict';

const fs = require('fs');
const path = require('path');

const dir = __dirname;
const htmlPath = path.join(dir, 'dashboard.html');
const outPath = path.join(dir, 'flows.json');

const dashboardHtml = fs.readFileSync(htmlPath, 'utf8');

const SHARED_HELPER = `
function getStore() {
  let st = flow.get('station');
  if (!st) {
    st = {
      config: { mode: 'demo', espIp: '192.168.1.50', demoScenario: 'sunny' },
      health: { mqttOnline: false, httpOnline: false, lastRxMs: 0, stale: false, espLwt: 'unknown' },
      sim: {
        tick: 0,
        s1: { v: 3.74, i: 0.92, t: 31.4, r: 1, st: 'DANG SAC', code: 2, fault: 0, paused: 0, online: 1, mah: 420.5, wh: 1.572 },
        s2: { v: 3.92, i: 0.68, t: 30.8, r: 1, st: 'DANG SAC', code: 2, fault: 0, paused: 0, online: 1, mah: 690.2, wh: 2.615 }
      },
      latest: null,
      history: [],
      events: [],
      prevMode: null,
      prevS1Code: null,
      prevS2Code: null
    };
    flow.set('station', st);
  }
  return st;
}

function fmtTime() {
  return new Date().toLocaleTimeString('vi-VN', { hour12: false });
}

function pushEvent(st, level, message) {
  st.events.unshift({ time: fmtTime(), level: level || 'info', msg: message });
  if (st.events.length > 60) st.events.length = 60;
}

function normalizeTelemetry(raw) {
  if (!raw || !raw.s1 || !raw.s2) return null;
  const s1p = raw.s1.p != null ? Number(raw.s1.p) : +(Number(raw.s1.v || 0) * Number(raw.s1.i || 0)).toFixed(3);
  const s2p = raw.s2.p != null ? Number(raw.s2.p) : +(Number(raw.s2.v || 0) * Number(raw.s2.i || 0)).toFixed(3);
  const solar = raw.solar || { on: 0, v: 0, i: 0, p: 0 };
  const loadW = +(s1p + s2p).toFixed(2);
  let power = raw.power;
  if (!power) {
    const busEstW = loadW > 0.02 ? +(loadW / 0.85).toFixed(2) : 0;
    const dSolar = (solar.on && solar.i >= 0.015 && solar.v >= 4.3) ? 1 : 0;
    const effSolar = dSolar ? Math.min(solar.p || 0, busEstW) : 0;
    const gridEstW = busEstW > 0.02 ? Math.max(0, +(busEstW - effSolar).toFixed(2)) : 0;
    const dGrid = gridEstW >= 0.05 ? 1 : 0;
    const solarPct = busEstW > 0.02 ? Math.min(100, +((effSolar / busEstW) * 100).toFixed(1)) : (dSolar ? 100 : 0);
    let mode = 'STANDBY';
    if (busEstW <= 0.02) mode = dSolar ? 'SOLAR_IDLE' : 'STANDBY';
    else if (dSolar && !dGrid) mode = 'SOLAR';
    else if (dSolar && dGrid) mode = 'HYBRID';
    else mode = 'GRID';
    power = { mode, load_w: loadW, bus_est_w: busEstW, solar_w: solar.p || 0, grid_est_w: gridEstW, solar_pct: solarPct, grid_v_nom: 5.0, d_solar: dSolar, d_grid: dGrid };
  }
  raw.s1.p = s1p;
  raw.s2.p = s2p;
  raw.power = power;
  return raw;
}

function ingestTelemetry(st, raw) {
  const data = normalizeTelemetry(raw);
  if (!data) return false;

  const mode = data.power.mode;
  if (st.prevMode && st.prevMode !== mode) {
    const names = {
      SOLAR: '100% NLMT qua Diode D1',
      HYBRID: 'Kết hợp NLMT (D1) + Lưới 5V (D2)',
      GRID: 'Điện lưới 5V qua Diode D2',
      SOLAR_IDLE: 'NLMT sẵn sàng (Chờ tải)',
      STANDBY: 'Hệ thống chờ tải'
    };
    pushEvent(st, mode === 'GRID' ? 'warn' : 'info', 'Chuyển nguồn Diode: ' + (names[mode] || mode));
  }
  st.prevMode = mode;

  [
    { slot: 1, s: data.s1, prevKey: 'prevS1Code' },
    { slot: 2, s: data.s2, prevKey: 'prevS2Code' }
  ].forEach((item) => {
    const cur = item.s.code;
    const prev = st[item.prevKey];
    if (prev !== null && prev !== cur) {
      if (cur === 4) pushEvent(st, 'danger', 'Khay ' + item.slot + ' báo lỗi: ' + (item.s.st || 'FAULT'));
      else if (cur === 3) pushEvent(st, 'success', 'Khay ' + item.slot + ' đã SẠC ĐẦY PIN (' + item.s.v.toFixed(2) + 'V)');
      else if (cur === 2) pushEvent(st, 'info', 'Khay ' + item.slot + ' bắt đầu sạc (' + item.s.v.toFixed(2) + 'V)');
    }
    st[item.prevKey] = cur;
  });

  st.latest = data;
  st.history.push({
    t: fmtTime(),
    solarW: Number(data.solar.p || 0),
    gridW: Number(data.power.grid_est_w || 0),
    loadW: Number(data.power.load_w || 0),
    solarPct: Number(data.power.solar_pct || 0),
    s1V: Number(data.s1.v || 0),
    s2V: Number(data.s2.v || 0),
    s1Ma: Math.round(Number(data.s1.i || 0) * 1000),
    s2Ma: Math.round(Number(data.s2.i || 0) * 1000),
    s1T: Number(data.s1.t || 0),
    s2T: Number(data.s2.t || 0)
  });
  if (st.history.length > 180) st.history.shift();
  return true;
}
`;

const FN_SIM_HELPER = `
function buildDemoSample(st) {
  const sim = st.sim;
  sim.tick += 1;
  const sc = (st.config && st.config.demoScenario) ? st.config.demoScenario : 'sunny';
  const wave = Math.sin(sim.tick * 0.25) * 0.12;
  let solV = 5.45;
  let solI = 1.65;

  if (sc === 'cloudy') {
    solV = 5.05;
    solI = 0.52 + wave * 0.45;
  } else if (sc === 'night') {
    solV = 0.14;
    solI = 0.0;
  } else if (sc === 'fault_temp') {
    solV = 5.38;
    solI = 1.1;
    sim.s1.t = 51.4;
    sim.s1.r = 0;
    sim.s1.st = 'QUA NHIET!';
    sim.s1.code = 4;
    sim.s1.fault = 2;
  } else if (sc === 'fault_ov') {
    solV = 5.40;
    solI = 1.1;
    sim.s1.v = 4.29;
    sim.s1.r = 0;
    sim.s1.st = 'QUA AP!';
    sim.s1.code = 4;
    sim.s1.fault = 1;
  } else {
    if (sim.s1.fault === 0 && !sim.s1.paused && sim.s1.code !== 3) {
      sim.s1.r = 1;
      sim.s1.st = 'DANG SAC';
      sim.s1.code = 2;
      sim.s1.t = +(31.2 + Math.abs(wave) * 2.4).toFixed(1);
      if (sim.s1.i < 0.05) sim.s1.i = 0.92;
    }
    if (sim.s2.fault === 0 && !sim.s2.paused && sim.s2.code !== 3) {
      sim.s2.r = 1;
      sim.s2.st = 'DANG SAC';
      sim.s2.code = 2;
      sim.s2.t = +(30.6 + Math.abs(wave) * 1.8).toFixed(1);
      if (sim.s2.i < 0.05) sim.s2.i = 0.68;
    }
  }

  [sim.s1, sim.s2].forEach((s) => {
    if (s.r && s.fault === 0) {
      s.v = +Math.min(4.14, s.v + 0.0005).toFixed(3);
      s.p = +(s.v * s.i).toFixed(3);
      s.mah = +(s.mah + (s.i * 1000) / 3600).toFixed(1);
      s.wh = +(s.wh + s.p / 3600).toFixed(3);
    } else {
      s.i = 0;
      s.p = 0;
    }
  });

  const loadW = +(sim.s1.p + sim.s2.p).toFixed(2);
  const busEstW = loadW > 0.02 ? +(loadW / 0.85).toFixed(2) : 0;
  const solW = +(solV * Math.max(0, solI)).toFixed(2);
  const dSolar = (solI >= 0.015 && solV >= 4.3) ? 1 : 0;
  const effSolar = dSolar ? Math.min(solW, busEstW) : 0;
  const gridEstW = busEstW > 0.02 ? Math.max(0, +(busEstW - effSolar).toFixed(2)) : 0;
  const dGrid = gridEstW >= 0.05 ? 1 : 0;
  const solarPct = busEstW > 0.02 ? Math.min(100, +((effSolar / busEstW) * 100).toFixed(1)) : (dSolar ? 100 : 0);

  let mode = 'STANDBY';
  if (busEstW <= 0.02) mode = dSolar ? 'SOLAR_IDLE' : 'STANDBY';
  else if (dSolar && !dGrid) mode = 'SOLAR';
  else if (dSolar && dGrid) mode = 'HYBRID';
  else mode = 'GRID';

  return {
    ts: Date.now(),
    wifi: { ssid: 'NodeRED-Demo', rssi: -48, ip: st.config.espIp || '192.168.1.50' },
    mqtt: 0,
    s1: Object.assign({}, sim.s1),
    s2: Object.assign({}, sim.s2),
    solar: { on: 1, v: +solV.toFixed(3), i: +Math.max(0, solI).toFixed(3), p: solW },
    power: {
      mode,
      load_w: loadW,
      bus_est_w: busEstW,
      solar_w: solW,
      grid_est_w: gridEstW,
      solar_pct: solarPct,
      grid_v_nom: 5.0,
      d_solar: dSolar,
      d_grid: dGrid
    },
    limits: { max_v: 4.25, full_v: 4.15, full_i: 0.08, max_t: 50.0 }
  };
}
`;

const tabId = 'tab_solar_charger';

const flows = [
  {
    id: tabId,
    type: 'tab',
    label: 'Trạm Sạc NLMT',
    disabled: false,
    info: 'Giao diện Web & Điều khiển Trạm Sạc Pin 18650 Hybrid NLMT + Điện lưới 5V (Diode ghép nguồn).'
  },
  {
    id: 'cfg_mqtt_broker',
    type: 'mqtt-broker',
    name: 'Local MQTT Broker',
    broker: '127.0.0.1',
    port: '1883',
    clientid: '',
    autoConnect: true,
    usetls: false,
    protocolVersion: '4',
    keepalive: '60',
    cleansession: true,
    autoUnsubscribe: true,
    birthTopic: '',
    birthQos: '0',
    birthPayload: '',
    closeTopic: '',
    closeQos: '0',
    closePayload: '',
    willTopic: '',
    willQos: '0',
    willPayload: ''
  },
  {
    id: 'grp_ui',
    type: 'group',
    z: tabId,
    name: '1. Giao diện Web Dashboard (/charger)',
    style: { stroke: '#38bdf8', fill: 'none', label: true, 'label-position': 'nw', color: '#38bdf8' },
    nodes: ['http_in_ui', 'tpl_dashboard', 'http_out_ui'],
    x: 34, y: 39, w: 692, h: 102
  },
  {
    id: 'grp_ingest',
    type: 'group',
    z: tabId,
    name: '2. Thu thập dữ liệu (MQTT / HTTP / Demo 1s)',
    style: { stroke: '#f59e0b', fill: 'none', label: true, 'label-position': 'nw', color: '#f59e0b' },
    nodes: ['mqtt_in_tele', 'mqtt_in_lwt', 'fn_mqtt_ingest', 'inj_tick', 'fn_poller', 'http_req_esp', 'fn_http_ingest'],
    x: 34, y: 179, w: 872, h: 182
  },
  {
    id: 'grp_api',
    type: 'group',
    z: tabId,
    name: '3. REST API cho Web (/charger/api/*)',
    style: { stroke: '#22c55e', fill: 'none', label: true, 'label-position': 'nw', color: '#22c55e' },
    nodes: [
      'http_in_state', 'fn_get_state', 'http_out_state',
      'http_in_ctrl', 'fn_ctrl_router', 'mqtt_out_ctrl', 'http_req_ctrl', 'http_out_ctrl',
      'http_in_cfg', 'fn_set_cfg', 'http_out_cfg',
      'http_in_csv', 'fn_export_csv', 'http_out_csv'
    ],
    x: 34, y: 399, w: 872, h: 322
  },

  // 1. UI ENDPOINT
  {
    id: 'http_in_ui',
    type: 'http in',
    z: tabId,
    g: 'grp_ui',
    name: 'GET /charger',
    url: '/charger',
    method: 'get',
    upload: false,
    swaggerDoc: '',
    x: 130, y: 90,
    wires: [['tpl_dashboard']]
  },
  {
    id: 'tpl_dashboard',
    type: 'template',
    z: tabId,
    g: 'grp_ui',
    name: 'Dashboard HTML (UI/UX Pro Max)',
    field: 'payload',
    fieldType: 'msg',
    format: 'html',
    syntax: 'plain',
    template: dashboardHtml,
    output: 'str',
    x: 390, y: 90,
    wires: [['http_out_ui']]
  },
  {
    id: 'http_out_ui',
    type: 'http response',
    z: tabId,
    g: 'grp_ui',
    name: 'HTTP 200 HTML',
    statusCode: '200',
    headers: { 'Content-Type': 'text/html; charset=utf-8' },
    x: 630, y: 90,
    wires: []
  },

  // 2. DATA INGESTION
  {
    id: 'mqtt_in_tele',
    type: 'mqtt in',
    z: tabId,
    g: 'grp_ingest',
    name: 'MQTT Telemetry',
    topic: 'charger/station/telemetry',
    qos: '0',
    datatype: 'utf8',
    broker: 'cfg_mqtt_broker',
    nl: false,
    rap: true,
    rh: 0,
    inputs: 0,
    x: 140, y: 225,
    wires: [['fn_mqtt_ingest']]
  },
  {
    id: 'mqtt_in_lwt',
    type: 'mqtt in',
    z: tabId,
    g: 'grp_ingest',
    name: 'MQTT LWT Status',
    topic: 'charger/station/lwt',
    qos: '0',
    datatype: 'utf8',
    broker: 'cfg_mqtt_broker',
    nl: false,
    rap: true,
    rh: 0,
    inputs: 0,
    x: 140, y: 275,
    wires: [['fn_mqtt_ingest']]
  },
  {
    id: 'fn_mqtt_ingest',
    type: 'function',
    z: tabId,
    g: 'grp_ingest',
    name: 'Xử lý gói MQTT ESP32',
    func: SHARED_HELPER + `
const st = getStore();
if (msg.topic === 'charger/station/lwt') {
  const status = String(msg.payload || '').trim();
  st.health.espLwt = status;
  if (status === 'offline') {
    st.health.mqttOnline = false;
    st.health.stale = true;
    pushEvent(st, 'danger', 'ESP32 đã ngắt kết nối MQTT (LWT offline).');
  } else if (status === 'online') {
    st.health.mqttOnline = true;
    st.health.stale = false;
    pushEvent(st, 'success', 'ESP32 đã kết nối lại MQTT Broker.');
  }
  flow.set('station', st);
  return null;
}

try {
  const raw = (typeof msg.payload === 'string') ? JSON.parse(msg.payload) : msg.payload;
  if (ingestTelemetry(st, raw)) {
    if (st.config.mode !== 'http') {
      st.config.mode = 'mqtt';
    }
    st.health.mqttOnline = true;
    st.health.lastRxMs = Date.now();
    st.health.stale = false;
    flow.set('station', st);
  }
} catch (e) {
  node.warn('Lỗi parse MQTT telemetry: ' + e.message);
}
return null;
`,
    outputs: 0,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 410, y: 250,
    wires: []
  },
  {
    id: 'inj_tick',
    type: 'inject',
    z: tabId,
    g: 'grp_ingest',
    name: 'Chu kỳ 1 giây',
    props: [{ p: 'payload' }],
    repeat: '1',
    crontab: '',
    once: true,
    onceDelay: '0.3',
    topic: '',
    payload: '',
    payloadType: 'date',
    x: 130, y: 325,
    wires: [['fn_poller']]
  },
  {
    id: 'fn_poller',
    type: 'function',
    z: tabId,
    g: 'grp_ingest',
    name: 'Poller / Demo Simulator',
    func: SHARED_HELPER + FN_SIM_HELPER + `
const st = getStore();
const mode = st.config.mode || 'demo';

if (mode === 'demo') {
  const sample = buildDemoSample(st);
  ingestTelemetry(st, sample);
  st.health.lastRxMs = Date.now();
  st.health.stale = false;
  flow.set('station', st);
  return null;
}

if (mode === 'http') {
  if (st.health.lastRxMs > 0 && (Date.now() - st.health.lastRxMs > 5000)) {
    st.health.stale = true;
    st.health.httpOnline = false;
    flow.set('station', st);
  }
  const ip = (st.config.espIp || '192.168.1.50').replace(/[^0-9a-zA-Z.:-]/g, '');
  msg.url = 'http://' + ip + '/api/status';
  msg.method = 'GET';
  msg.requestTimeout = 1500;
  return msg;
}

// mode === 'mqtt'
if (st.health.lastRxMs > 0 && (Date.now() - st.health.lastRxMs > 5000)) {
  st.health.stale = true;
  st.health.mqttOnline = false;
  flow.set('station', st);
}
return null;
`,
    outputs: 1,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 370, y: 325,
    wires: [['http_req_esp']]
  },
  {
    id: 'http_req_esp',
    type: 'http request',
    z: tabId,
    g: 'grp_ingest',
    name: 'GET ESP32 /api/status',
    method: 'use',
    ret: 'obj',
    paytoqs: 'ignore',
    url: '',
    tls: '',
    persist: false,
    proxy: '',
    insecureHTTPParser: false,
    authType: '',
    senderr: false,
    headers: [],
    x: 600, y: 325,
    wires: [['fn_http_ingest']]
  },
  {
    id: 'fn_http_ingest',
    type: 'function',
    z: tabId,
    g: 'grp_ingest',
    name: 'Lưu HTTP Telemetry',
    func: SHARED_HELPER + `
const st = getStore();
if (msg.statusCode === 200 && msg.payload && typeof msg.payload === 'object') {
  if (ingestTelemetry(st, msg.payload)) {
    st.health.httpOnline = true;
    st.health.lastRxMs = Date.now();
    st.health.stale = false;
    flow.set('station', st);
  }
}
return null;
`,
    outputs: 0,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 810, y: 325,
    wires: []
  },

  // 3. REST APIs
  {
    id: 'http_in_state',
    type: 'http in',
    z: tabId,
    g: 'grp_api',
    name: 'GET /charger/api/state',
    url: '/charger/api/state',
    method: 'get',
    upload: false,
    swaggerDoc: '',
    x: 160, y: 445,
    wires: [['fn_get_state']]
  },
  {
    id: 'fn_get_state',
    type: 'function',
    z: tabId,
    g: 'grp_api',
    name: 'Trả JSON trạng thái',
    func: SHARED_HELPER + FN_SIM_HELPER + `
const st = getStore();
if (!st.latest && st.config.mode === 'demo') {
  ingestTelemetry(st, buildDemoSample(st));
  flow.set('station', st);
}
msg.payload = {
  ok: true,
  config: st.config,
  health: st.health,
  latest: st.latest,
  history: st.history,
  events: st.events
};
return msg;
`,
    outputs: 1,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 430, y: 445,
    wires: [['http_out_state']]
  },
  {
    id: 'http_out_state',
    type: 'http response',
    z: tabId,
    g: 'grp_api',
    name: 'JSON State',
    statusCode: '200',
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
    x: 780, y: 445,
    wires: []
  },

  // Control Router
  {
    id: 'http_in_ctrl',
    type: 'http in',
    z: tabId,
    g: 'grp_api',
    name: 'POST /charger/api/control',
    url: '/charger/api/control',
    method: 'post',
    upload: false,
    swaggerDoc: '',
    x: 165, y: 525,
    wires: [['fn_ctrl_router']]
  },
  {
    id: 'fn_ctrl_router',
    type: 'function',
    z: tabId,
    g: 'grp_api',
    name: 'Điều phối lệnh (MQTT/HTTP/Demo)',
    func: SHARED_HELPER + FN_SIM_HELPER + `
const st = getStore();
const body = (typeof msg.payload === 'string') ? JSON.parse(msg.payload) : (msg.payload || {});
const slot = Number(body.slot || 0);
const cmd = String(body.cmd || '').trim();
const allowed = ['toggle', 'on', 'off', 'reset', 'stop_all', 'reset_all'];

if (!allowed.includes(cmd)) {
  const errMsg = RED.util.cloneMessage(msg);
  errMsg.statusCode = 400;
  errMsg.payload = { ok: false, error: 'Lệnh không hợp lệ' };
  return [null, errMsg, null];
}

const mode = st.config.mode || 'demo';
const label = cmd === 'stop_all' ? 'NGẮT KHẨN CẤP toàn trạm' : ('Khay ' + slot + ' -> ' + cmd);

if (mode === 'demo') {
  if (cmd === 'stop_all') {
    [st.sim.s1, st.sim.s2].forEach((s) => {
      s.r = 0; s.paused = 1; s.i = 0; s.p = 0; s.code = 1; s.st = 'TAM DUNG';
    });
    pushEvent(st, 'danger', 'Demo: Đã thực thi NGẮT KHẨN CẤP toàn trạm.');
  } else if (slot === 1 || slot === 2) {
    const s = slot === 1 ? st.sim.s1 : st.sim.s2;
    if (cmd === 'reset') {
      s.fault = 0; s.t = 31.5; s.v = Math.min(s.v, 3.85); s.code = 1; s.st = 'CHO SAC';
      if (st.config.demoScenario === 'fault_temp' || st.config.demoScenario === 'fault_ov') {
        st.config.demoScenario = 'sunny';
      }
      pushEvent(st, 'info', 'Demo: Đã xóa lỗi Khay ' + slot);
    } else if (cmd === 'toggle' || cmd === 'on' || cmd === 'off') {
      const turnOn = (cmd === 'on') ? true : (cmd === 'off' ? false : !s.r);
      if (turnOn && s.fault === 0) {
        s.r = 1; s.paused = 0; s.code = 2; s.st = 'DANG SAC'; s.i = (slot === 1 ? 0.92 : 0.68);
        pushEvent(st, 'info', 'Demo: Bật sạc Khay ' + slot);
      } else {
        s.r = 0; s.paused = 1; s.code = 1; s.st = 'TAM DUNG'; s.i = 0; s.p = 0;
        pushEvent(st, 'warn', 'Demo: Tạm dừng Khay ' + slot);
      }
    }
  }
  ingestTelemetry(st, buildDemoSample(st));
  flow.set('station', st);
  const okMsg = RED.util.cloneMessage(msg);
  okMsg.payload = { ok: true, mode: 'demo', slot, cmd };
  return [null, okMsg, null];
}

if (mode === 'mqtt') {
  pushEvent(st, cmd === 'stop_all' ? 'danger' : 'info', 'Gửi lệnh MQTT: ' + label);
  flow.set('station', st);
  const mqttMsg = { topic: 'charger/station/control', payload: JSON.stringify({ slot, cmd }) };
  const okMsg = RED.util.cloneMessage(msg);
  okMsg.payload = { ok: true, mode: 'mqtt', slot, cmd };
  return [mqttMsg, okMsg, null];
}

// mode === 'http'
pushEvent(st, cmd === 'stop_all' ? 'danger' : 'info', 'Gửi lệnh HTTP: ' + label);
flow.set('station', st);
const ip = (st.config.espIp || '192.168.1.50').replace(/[^0-9a-zA-Z.:-]/g, '');
const espMsg = { url: 'http://' + ip + '/api/control?slot=' + slot + '&cmd=' + encodeURIComponent(cmd), method: 'GET', requestTimeout: 1500 };
const okMsg = RED.util.cloneMessage(msg);
okMsg.payload = { ok: true, mode: 'http', slot, cmd };
return [null, okMsg, espMsg];
`,
    outputs: 3,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 445, y: 525,
    wires: [['mqtt_out_ctrl'], ['http_out_ctrl'], ['http_req_ctrl']]
  },
  {
    id: 'mqtt_out_ctrl',
    type: 'mqtt out',
    z: tabId,
    g: 'grp_api',
    name: 'MQTT Control Out',
    topic: 'charger/station/control',
    qos: '0',
    retain: 'false',
    respTopic: '',
    contentType: '',
    userProps: '',
    correl: '',
    expiry: '',
    broker: 'cfg_mqtt_broker',
    x: 770, y: 490,
    wires: []
  },
  {
    id: 'http_out_ctrl',
    type: 'http response',
    z: tabId,
    g: 'grp_api',
    name: 'JSON Control Ack',
    statusCode: '',
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
    x: 780, y: 530,
    wires: []
  },
  {
    id: 'http_req_ctrl',
    type: 'http request',
    z: tabId,
    g: 'grp_api',
    name: 'Gửi HTTP tới ESP32',
    method: 'use',
    ret: 'txt',
    paytoqs: 'ignore',
    url: '',
    tls: '',
    persist: false,
    proxy: '',
    insecureHTTPParser: false,
    authType: '',
    senderr: false,
    headers: [],
    x: 775, y: 570,
    wires: [[]]
  },

  // Config endpoint
  {
    id: 'http_in_cfg',
    type: 'http in',
    z: tabId,
    g: 'grp_api',
    name: 'POST /charger/api/config',
    url: '/charger/api/config',
    method: 'post',
    upload: false,
    swaggerDoc: '',
    x: 165, y: 615,
    wires: [['fn_set_cfg']]
  },
  {
    id: 'fn_set_cfg',
    type: 'function',
    z: tabId,
    g: 'grp_api',
    name: 'Cập nhật cấu hình & hành động',
    func: SHARED_HELPER + FN_SIM_HELPER + `
const st = getStore();
const body = (typeof msg.payload === 'string') ? JSON.parse(msg.payload) : (msg.payload || {});

if (body.action === 'clear_events') {
  st.events = [];
}
if (body.action === 'clear_history') {
  st.history = [];
}
if (body.mode && ['mqtt', 'http', 'demo'].includes(body.mode)) {
  if (st.config.mode !== body.mode) {
    st.config.mode = body.mode;
    st.health.stale = false;
    pushEvent(st, 'info', 'Chuyển chế độ nguồn dữ liệu sang: ' + body.mode.toUpperCase());
  }
}
if (typeof body.espIp === 'string' && body.espIp.trim()) {
  st.config.espIp = body.espIp.trim();
}
if (typeof body.demoScenario === 'string' && body.demoScenario.trim()) {
  st.config.demoScenario = body.demoScenario.trim();
  if (st.config.demoScenario === 'sunny' || st.config.demoScenario === 'cloudy' || st.config.demoScenario === 'night') {
    st.sim.s1.fault = 0;
    st.sim.s1.t = 31.4;
    if (st.sim.s1.v > 4.2) st.sim.s1.v = 3.74;
    if (!st.sim.s1.paused) { st.sim.s1.r = 1; st.sim.s1.code = 2; st.sim.s1.st = 'DANG SAC'; st.sim.s1.i = 0.92; }
  }
  pushEvent(st, 'info', 'Đổi kịch bản Demo: ' + st.config.demoScenario);
}
if (st.config.mode === 'demo') {
  ingestTelemetry(st, buildDemoSample(st));
}
flow.set('station', st);
msg.payload = { ok: true, config: st.config };
return msg;
`,
    outputs: 1,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 445, y: 615,
    wires: [['http_out_cfg']]
  },
  {
    id: 'http_out_cfg',
    type: 'http response',
    z: tabId,
    g: 'grp_api',
    name: 'JSON Config',
    statusCode: '200',
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
    x: 780, y: 615,
    wires: []
  },

  // CSV Export endpoint
  {
    id: 'http_in_csv',
    type: 'http in',
    z: tabId,
    g: 'grp_api',
    name: 'GET /charger/api/export.csv',
    url: '/charger/api/export.csv',
    method: 'get',
    upload: false,
    swaggerDoc: '',
    x: 175, y: 675,
    wires: [['fn_export_csv']]
  },
  {
    id: 'fn_export_csv',
    type: 'function',
    z: tabId,
    g: 'grp_api',
    name: 'Xuất lịch sử CSV',
    func: SHARED_HELPER + `
const st = getStore();
const header = '\\uFEFFThoi gian,NLMT (W),Luoi 5V uoc tinh (W),Tong tai sac (W),% NLMT,Khay 1 (V),Khay 1 (mA),Khay 1 (C),Khay 2 (V),Khay 2 (mA),Khay 2 (C)\\n';
const rows = st.history.map((r) => [
  r.t, r.solarW.toFixed(2), r.gridW.toFixed(2), r.loadW.toFixed(2),
  r.solarPct.toFixed(1), r.s1V.toFixed(3), r.s1Ma, r.s1T.toFixed(1),
  r.s2V.toFixed(3), r.s2Ma, r.s2T.toFixed(1)
].join(',')).join('\\n');
msg.payload = header + rows;
msg.headers = {
  'Content-Type': 'text/csv; charset=utf-8',
  'Content-Disposition': 'attachment; filename="tram-sac-nlmt-history.csv"'
};
return msg;
`,
    outputs: 1,
    timeout: 0,
    noerr: 0,
    initialize: '',
    finalize: '',
    libs: [],
    x: 430, y: 675,
    wires: [['http_out_csv']]
  },
  {
    id: 'http_out_csv',
    type: 'http response',
    z: tabId,
    g: 'grp_api',
    name: 'CSV Response',
    statusCode: '200',
    headers: {},
    x: 780, y: 675,
    wires: []
  }
];

fs.writeFileSync(outPath, JSON.stringify(flows, null, 2), 'utf8');
console.log('Generated ' + outPath + ' (' + flows.length + ' nodes, dashboard HTML ' + dashboardHtml.length + ' bytes)');
