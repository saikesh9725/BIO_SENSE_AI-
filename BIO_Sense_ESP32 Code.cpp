#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// Wi-Fi Access Point Credentials
const char* ssid = "BioSense_AI_AP";
const char* password = "password123";

WebServer server(80);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Sensor GPIO Pins
const int PH_PIN = 34;       // Analog ADC1
const int TDS_PIN = 35;      // Analog ADC1
const int IR_PIN = 32;       // Analog ADC1
const int ONE_WIRE_BUS = 4;  // DS18B20 Digital 1-Wire

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// Calibration Constants (Adjust PH_OFFSET after testing in pH 7.0 buffer)
const float PH_OFFSET = 0.00;
const float TDS_CALIBRATION_FACTOR = 1.00;

// Latest Sensor Values
float currentPh = 7.0;
float currentTds = 300.0;
float currentTemp = 25.0;
int currentIr = 200;

bool simMode = false;
int simIndex = 0;
unsigned long lastReadTime = 0;

// Embed the Real-Time HTML Dashboard directly in ESP32 Flash (PROGMEM)
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, viewport-fit=cover">
<title>BioSense AI — Real-Time Liquid Quality Analyzer</title>
<style>
:root {
  --bg: #0d1117; --surface: #161b22; --surface2: #1e2530; --border: #2a3341;
  --text: #e6edf3; --muted: #8b949e; --accent: #2563eb; --accent-glow: rgba(37,99,235,0.15);
  --safe: #22c55e; --warn: #f59e0b; --danger: #ef4444; --excellent: #06b6d4;
  --mono: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  --sans: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
}
@media (prefers-color-scheme: light) {
  :root {
    --bg: #f0f4f8; --surface: #ffffff; --surface2: #f8fafc; --border: #e2e8f0;
    --text: #0f172a; --muted: #64748b; --accent-glow: rgba(37,99,235,0.08);
  }
}
*, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }
html, body { height: 100%; background: var(--bg); color: var(--text); font-family: var(--sans); font-size: 14px; line-height: 1.6; }
.shell { display: grid; grid-template-rows: auto 1fr; min-height: 100vh; }
header { padding: 14px 24px; border-bottom: 1px solid var(--border); background: var(--surface); display: flex; align-items: center; gap: 12px; flex-wrap: wrap; }
.logo { display: flex; align-items: center; gap: 10px; }
.logo-mark { width: 32px; height: 32px; background: var(--accent); border-radius: 8px; display: grid; place-items: center; }
.logo-mark svg { width: 18px; height: 18px; fill: none; stroke: white; stroke-width: 2; stroke-linecap: round; }
.logo-text { font-size: 15px; font-weight: 700; letter-spacing: -0.02em; }
.logo-text span { color: var(--accent); }
.conn-pill { font-size: 12px; font-weight: 600; padding: 4px 10px; border-radius: 20px; border: 1px solid var(--border); background: var(--surface2); display: flex; align-items: center; gap: 6px; }
.dot { width: 8px; height: 8px; border-radius: 50%; background: var(--warn); }
.dot.online { background: var(--safe); box-shadow: 0 0 8px var(--safe); }
header nav { margin-left: auto; display: flex; gap: 8px; }
.btn { padding: 7px 14px; border-radius: 7px; font-size: 13px; font-weight: 500; cursor: pointer; border: 1px solid var(--border); background: var(--surface2); color: var(--text); font-family: var(--sans); transition: 0.15s; }
.btn:hover { background: var(--border); }
.btn-primary { background: var(--accent); border-color: var(--accent); color: white; }
.btn-primary:hover { background: #1d4ed8; }
.btn-sm { padding: 5px 10px; font-size: 12px; }
.main { display: grid; grid-template-columns: 330px 1fr; height: calc(100vh - 57px); overflow: hidden; }
.panel-left { border-right: 1px solid var(--border); overflow-y: auto; background: var(--surface); padding: 20px; display: flex; flex-direction: column; gap: 18px; }
.panel-right { overflow-y: auto; padding: 20px; display: flex; flex-direction: column; gap: 16px; }
.section-label { font-size: 11px; font-weight: 600; color: var(--muted); text-transform: uppercase; letter-spacing: 0.08em; margin-bottom: 8px; }
.live-box { background: var(--surface2); border: 1px solid var(--border); border-radius: 8px; padding: 12px; display: flex; flex-direction: column; gap: 8px; }
.live-row { display: flex; justify-content: space-between; align-items: center; font-size: 12px; }
.solution-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; }
.sol-btn { padding: 8px 10px; border-radius: 7px; border: 1px solid var(--border); background: var(--surface2); color: var(--muted); font-size: 12px; font-weight: 500; cursor: pointer; text-align: center; transition: 0.15s; }
.sol-btn:hover { border-color: var(--accent); color: var(--text); }
.sol-btn.active { border-color: var(--accent); background: var(--accent-glow); color: var(--accent); font-weight: 600; }
.field { margin-bottom: 12px; }
.field label { display: block; font-size: 12px; color: var(--muted); margin-bottom: 4px; }
.field-row { display: flex; align-items: center; gap: 8px; }
.field input[type=range] { flex: 1; accent-color: var(--accent); }
.field-val { font-family: var(--mono); font-size: 13px; font-weight: 600; min-width: 60px; text-align: right; }
.field input[type=number] { width: 100%; padding: 6px 10px; border-radius: 6px; border: 1px solid var(--border); background: var(--surface2); color: var(--text); font-family: var(--mono); font-size: 13px; outline: none; margin-top: 4px; }
.result-grid { display: grid; grid-template-columns: repeat(2, 1fr); gap: 12px; }
.metric-card { background: var(--surface); border: 1px solid var(--border); border-radius: 10px; padding: 16px; }
.metric-top { display: flex; justify-content: space-between; align-items: flex-start; margin-bottom: 10px; }
.metric-name { font-size: 11px; color: var(--muted); font-weight: 500; }
.metric-badge { font-size: 10px; font-weight: 600; padding: 2px 7px; border-radius: 20px; }
.badge-safe { background: rgba(34,197,94,0.15); color: var(--safe); }
.badge-warn { background: rgba(245,158,11,0.15); color: var(--warn); }
.badge-danger { background: rgba(239,68,68,0.15); color: var(--danger); }
.badge-excellent { background: rgba(6,182,212,0.15); color: var(--excellent); }
.metric-val { font-family: var(--mono); font-size: 28px; font-weight: 600; line-height: 1; }
.metric-unit { font-size: 12px; color: var(--muted); margin-top: 2px; }
.metric-bar { margin-top: 10px; height: 4px; background: var(--border); border-radius: 2px; overflow: hidden; }
.metric-bar-fill { height: 100%; border-radius: 2px; transition: width 0.4s ease; }
.who-table { background: var(--surface); border: 1px solid var(--border); border-radius: 10px; overflow: hidden; }
.who-table table { width: 100%; border-collapse: collapse; }
.who-table th { background: var(--surface2); padding: 10px 14px; text-align: left; font-size: 11px; font-weight: 600; color: var(--muted); text-transform: uppercase; border-bottom: 1px solid var(--border); }
.who-table td { padding: 10px 14px; border-bottom: 1px solid var(--border); font-size: 13px; }
.who-table tr:last-child td { border-bottom: none; }
.param-measured { font-family: var(--mono); font-weight: 600; }
.status-dot { width: 8px; height: 8px; border-radius: 50%; display: inline-block; margin-right: 6px; }
.verdict-card { border-radius: 10px; padding: 18px 22px; display: flex; align-items: center; gap: 16px; }
.verdict-safe { background: rgba(34,197,94,0.1); border: 1px solid rgba(34,197,94,0.3); }
.verdict-warn { background: rgba(245,158,11,0.1); border: 1px solid rgba(245,158,11,0.3); }
.verdict-danger { background: rgba(239,68,68,0.1); border: 1px solid rgba(239,68,68,0.3); }
.verdict-icon { width: 42px; height: 42px; border-radius: 10px; display: grid; place-items: center; font-size: 22px; }
.verdict-title { font-size: 16px; font-weight: 700; }
.verdict-sub { font-size: 12px; color: var(--muted); margin-top: 2px; }
.modal-bg { position: fixed; inset: 0; background: rgba(0,0,0,0.6); z-index: 100; display: none; place-items: center; }
.modal-bg.open { display: grid; }
.modal { background: var(--surface); border: 1px solid var(--border); border-radius: 12px; width: 90%; max-width: 680px; max-height: 85vh; overflow: hidden; display: flex; flex-direction: column; }
.modal-header { padding: 16px 20px; border-bottom: 1px solid var(--border); display: flex; justify-content: space-between; align-items: center; }
.modal-body { overflow-y: auto; padding: 20px; flex: 1; }
.modal-footer { padding: 14px 20px; border-top: 1px solid var(--border); display: flex; justify-content: flex-end; gap: 8px; }
.report-row { display: flex; justify-content: space-between; padding: 7px 0; border-bottom: 1px solid var(--border); font-size: 13px; }
.divider { height: 1px; background: var(--border); }
@media (max-width: 760px) {
  .main { grid-template-columns: 1fr; height: auto; }
  .panel-left { border-right: none; border-bottom: 1px solid var(--border); }
}
</style>
</head>
<body>
<div class="shell">
<header>
  <div class="logo">
    <div class="logo-mark"><svg viewBox="0 0 18 18"><circle cx="9" cy="9" r="4"/><path d="M9 1v2M9 15v2M1 9h2M15 9h2"/></svg></div>
    <div class="logo-text">Bio<span>Sense</span> AI</div>
  </div>
  <div class="conn-pill">
    <span class="dot" id="conn-dot"></span>
    <span id="conn-text">Connecting to ESP32...</span>
  </div>
  <nav>
    <button class="btn btn-sm" onclick="showHistory()">History</button>
    <button class="btn btn-primary btn-sm" onclick="openReport()" id="report-btn" disabled>Download Report</button>
  </nav>
</header>

<div class="main">
  <div class="panel-left">
    <div class="live-box">
      <div class="live-row">
        <span style="font-weight:600;">ESP32 Real-Time Sync</span>
        <button class="btn btn-primary btn-sm" id="sync-btn" onclick="toggleSync()">Live: ON</button>
      </div>
      <div class="live-row">
        <span style="color:var(--muted);">ESP32 Feed Source:</span>
        <button class="btn btn-sm" id="sim-btn" onclick="toggleSim()">Physical Pins</button>
      </div>
    </div>

    <div>
      <div class="section-label">1. Select Solution Type</div>
      <div class="solution-grid" id="sol-grid">
        <button class="sol-btn active" data-sol="drinking_water">Drinking Water</button>
        <button class="sol-btn" data-sol="ro_water">RO / Purified</button>
        <button class="sol-btn" data-sol="bore_water">Bore Water</button>
        <button class="sol-btn" data-sol="fresh_milk">Fresh Milk</button>
        <button class="sol-btn" data-sol="adulterated_check">Milk Quality Check</button>
        <button class="sol-btn" data-sol="juice">Fruit Juice</button>
      </div>
    </div>

    <div class="divider"></div>

    <div>
      <div class="section-label">2. Live Sensor Telemetry</div>
      <div class="field">
        <label>pH Level</label>
        <div class="field-row">
          <input type="range" id="ph-range" min="0" max="14" step="0.1" value="7.0" oninput="manualOverride('ph', this.value)">
          <span class="field-val" id="ph-display">7.0</span>
        </div>
        <input type="number" id="ph-input" value="7.0" min="0" max="14" step="0.1" oninput="manualOverride('ph', this.value)">
      </div>

      <div class="field">
        <label>TDS — Total Dissolved Solids (PPM)</label>
        <div class="field-row">
          <input type="range" id="tds-range" min="0" max="7000" step="10" value="300" oninput="manualOverride('tds', this.value)">
          <span class="field-val" id="tds-display">300</span>
        </div>
        <input type="number" id="tds-input" value="300" min="0" max="7000" step="10" oninput="manualOverride('tds', this.value)">
      </div>

      <div class="field">
        <label>Temperature (°C)</label>
        <div class="field-row">
          <input type="range" id="temp-range" min="0" max="60" step="0.1" value="25.0" oninput="manualOverride('temp', this.value)">
          <span class="field-val" id="temp-display">25.0</span>
        </div>
        <input type="number" id="temp-input" value="25.0" min="0" max="60" step="0.1" oninput="manualOverride('temp', this.value)">
      </div>

      <div class="field">
        <label>IR / Turbidity (raw 0–4095)</label>
        <div class="field-row">
          <input type="range" id="ir-range" min="0" max="4095" step="1" value="200" oninput="manualOverride('ir', this.value)">
          <span class="field-val" id="ir-display">200</span>
        </div>
        <input type="number" id="ir-input" value="200" min="0" max="4095" step="1" oninput="manualOverride('ir', this.value)">
      </div>
    </div>

    <button class="btn btn-primary" onclick="analyze(true)" style="width:100%; padding:10px;">Save Snapshot to History</button>

    <div>
      <div class="section-label">Manual Quick Presets (Pauses Live Sync)</div>
      <div style="display:flex; flex-wrap:wrap; gap:6px;">
        <button class="btn btn-sm" onclick="preset(6.7,4950,26.5,200,'fresh_milk')">Fresh Milk</button>
        <button class="btn btn-sm" onclick="preset(8.4,5700,27.8,900,'adulterated_check')">Adulterated Milk</button>
        <button class="btn btn-sm" onclick="preset(7.1,48,25.3,80,'ro_water')">RO Water</button>
        <button class="btn btn-sm" onclick="preset(7.6,842,27.2,310,'bore_water')">Bore Water</button>
        <button class="btn btn-sm" onclick="preset(7.2,290,24.0,120,'drinking_water')">Safe Tap</button>
        <button class="btn btn-sm" onclick="preset(3.8,2100,22.0,450,'juice')">Fruit Juice</button>
      </div>
    </div>
  </div>

  <div class="panel-right">
    <div id="results" style="display:flex; flex-direction:column; gap:16px;"></div>
  </div>
</div>
</div>

<div class="modal-bg" id="modal">
  <div class="modal">
    <div class="modal-header">
      <span style="font-weight:600;">Test Report — BioSense AI</span>
      <button class="btn btn-sm" onclick="closeModal()">✕</button>
    </div>
    <div class="modal-body"><div id="report-content"></div></div>
    <div class="modal-footer">
      <button class="btn" onclick="closeModal()">Close</button>
      <button class="btn btn-primary" onclick="downloadReport()">Download HTML Report</button>
    </div>
  </div>
</div>

<script>
const ESP32_ENDPOINT = window.location.hostname === '192.168.4.1' ? '/data' : 'http://192.168.4.1/data';

const LIMITS = {
  drinking_water: {
    label: 'Drinking Water',
    ph: { min: 6.5, max: 8.5, excellent: [6.8, 7.5], unit: '', label: 'pH' },
    tds: { min: 0, max: 1000, excellent: [0, 300], good: [300, 600], warn: [600, 1000], unit: 'PPM', label: 'TDS' },
    temp: { min: 0, max: 25, unit: '°C', label: 'Temperature' },
    ir: { max: 300, unit: 'raw', label: 'Turbidity (IR)' },
    whoRef: 'WHO Guidelines for Drinking-water Quality, 4th Ed.'
  },
  ro_water: {
    label: 'RO / Purified Water',
    ph: { min: 6.5, max: 7.5, excellent: [6.8, 7.2], unit: '', label: 'pH' },
    tds: { min: 0, max: 150, excellent: [0, 50], good: [50, 100], warn: [100, 150], unit: 'PPM', label: 'TDS' },
    temp: { min: 0, max: 30, unit: '°C', label: 'Temperature' },
    ir: { max: 150, unit: 'raw', label: 'Turbidity (IR)' },
    whoRef: 'WHO + BIS IS 10500:2012'
  },
  bore_water: {
    label: 'Bore Water',
    ph: { min: 6.5, max: 8.5, excellent: [6.8, 7.8], unit: '', label: 'pH' },
    tds: { min: 0, max: 1000, excellent: [0, 500], good: [500, 750], warn: [750, 1000], unit: 'PPM', label: 'TDS' },
    temp: { min: 0, max: 30, unit: '°C', label: 'Temperature' },
    ir: { max: 600, unit: 'raw', label: 'Turbidity (IR)' },
    whoRef: 'WHO Drinking Water Guidelines'
  },
  fresh_milk: {
    label: 'Fresh Cow Milk',
    ph: { min: 6.4, max: 6.8, excellent: [6.5, 6.7], unit: '', label: 'pH', note: 'Spoiled if <6.0 or >6.9' },
    tds: { min: 4500, max: 5500, excellent: [4800, 5200], good: [4500, 4800], warn: [5200, 5500], unit: 'PPM', label: 'TDS / SNF' },
    temp: { min: 0, max: 10, unit: '°C', label: 'Storage Temp', note: 'Must be refrigerated <4°C' },
    ir: { max: 800, unit: 'raw', label: 'Optical (Fat/IR)' },
    whoRef: 'FSSAI / FAO Codex Stan 206-1999'
  },
  adulterated_check: {
    label: 'Milk Quality Check',
    ph: { min: 6.4, max: 6.9, excellent: [6.5, 6.7], unit: '', label: 'pH', note: 'pH >7.0 indicates detergent/alkali addition' },
    tds: { min: 4500, max: 5300, excellent: [4800, 5200], good: [4600, 4800], warn: [5200, 5500], unit: 'PPM', label: 'TDS' },
    temp: { min: 0, max: 35, unit: '°C', label: 'Temperature' },
    ir: { max: 850, unit: 'raw', label: 'Optical (IR)' },
    whoRef: 'FSSAI Standards / PFA Act, BIS IS 1479'
  },
  juice: {
    label: 'Fruit Juice',
    ph: { min: 3.0, max: 4.5, excellent: [3.2, 4.2], unit: '', label: 'pH' },
    tds: { min: 0, max: 3000, excellent: [800, 2000], good: [2000, 2500], warn: [2500, 3000], unit: 'PPM', label: 'TDS / Brix proxy' },
    temp: { min: 0, max: 10, unit: '°C', label: 'Temperature' },
    ir: { max: 1200, unit: 'raw', label: 'Optical (IR)' },
    whoRef: 'Codex Stan 247-2005 (Fruit Juices)'
  }
};

let currentSol = 'drinking_water';
let liveSync = true;
let espSim = false;
let lastResult = null;
let history = [];

document.querySelectorAll('.sol-btn').forEach(b => {
  b.addEventListener('click', () => {
    document.querySelectorAll('.sol-btn').forEach(x => x.classList.remove('active'));
    b.classList.add('active');
    currentSol = b.dataset.sol;
    analyze(false);
  });
});

function setFields(ph, tds, temp, ir) {
  const map = { ph, tds, temp, ir };
  for (const [k, v] of Object.entries(map)) {
    document.getElementById(k + '-range').value = v;
    document.getElementById(k + '-input').value = v;
    document.getElementById(k + '-display').textContent = v;
  }
}

function manualOverride(id, val) {
  if (liveSync) toggleSync(false);
  const v = parseFloat(val) || 0;
  document.getElementById(id + '-range').value = v;
  document.getElementById(id + '-input').value = v;
  document.getElementById(id + '-display').textContent = v;
  analyze(false);
}

function preset(ph, tds, temp, ir, sol) {
  if (liveSync) toggleSync(false);
  document.querySelectorAll('.sol-btn').forEach(x => {
    x.classList.remove('active');
    if (x.dataset.sol === sol) x.classList.add('active');
  });
  currentSol = sol;
  setFields(ph, tds, temp, ir);
  analyze(true);
}

function toggleSync(forceState) {
  liveSync = typeof forceState === 'boolean' ? forceState : !liveSync;
  const btn = document.getElementById('sync-btn');
  btn.textContent = liveSync ? 'Live: ON' : 'Live: PAUSED';
  btn.className = liveSync ? 'btn btn-primary btn-sm' : 'btn btn-sm';
}

function toggleSim() {
  espSim = !espSim;
  const btn = document.getElementById('sim-btn');
  btn.textContent = espSim ? 'Sim Stream (Active)' : 'Physical Pins';
  btn.className = espSim ? 'btn btn-primary btn-sm' : 'btn btn-sm';
  fetchESP32Data();
}

async function fetchESP32Data() {
  if (!liveSync) return;
  try {
    const url = `${ESP32_ENDPOINT}?sim=${espSim ? 1 : 0}&t=${Date.now()}`;
    const res = await fetch(url, { cache: 'no-store' });
    if (!res.ok) throw new Error('HTTP error');
    const data = await res.json();
    
    document.getElementById('conn-dot').classList.add('online');
    document.getElementById('conn-text').textContent = `ESP32 Live (${data.mode})`;
    
    setFields(
      Number(data.ph.toFixed(2)),
      Math.round(data.tds),
      Number(data.temp.toFixed(1)),
      Math.round(data.ir)
    );
    analyze(false);
  } catch (err) {
    document.getElementById('conn-dot').classList.remove('online');
    document.getElementById('conn-text').textContent = 'ESP32 Offline (Connect to BioSense_AI_AP)';
  }
}

function getStatus(val, limits, param) {
  const L = limits[param];
  if (param === 'ir') {
    const pct = Math.min(100, (val / (L.max * 1.5)) * 100);
    if (val <= L.max * 0.3) return { status:'excellent', label:'Excellent', pct, color:'#06b6d4' };
    if (val <= L.max * 0.7) return { status:'safe', label:'Clear', pct, color:'#22c55e' };
    if (val <= L.max) return { status:'warn', label:'Turbid', pct, color:'#f59e0b' };
    return { status:'danger', label:'High Turbidity', pct:95, color:'#ef4444' };
  }
  if (param === 'temp') {
    const pct = Math.min(100, (val / 60) * 100);
    if (val <= L.max) return { status:'safe', label:'Normal', pct, color:'#22c55e' };
    return { status:'warn', label:'Elevated', pct, color:'#f59e0b' };
  }
  const inRange = val >= L.min && val <= L.max;
  const isExcellent = L.excellent && val >= L.excellent[0] && val <= L.excellent[1];
  const isGood = L.good && val >= L.good[0] && val <= L.good[1];
  const isWarn = L.warn && val >= L.warn[0] && val <= L.warn[1];
  let pct = param === 'ph' ? (val / 14) * 100 : Math.min(100, (val / ((L.max || 1000) * 1.3)) * 100);
  if (!inRange) return { status:'danger', label:'Out of Range', pct, color:'#ef4444' };
  if (isExcellent) return { status:'excellent', label:'Excellent', pct, color:'#06b6d4' };
  if (isGood) return { status:'good', label:'Good', pct, color:'#22c55e' };
  if (isWarn) return { status:'warn', label:'Acceptable', pct, color:'#f59e0b' };
  return { status:'safe', label:'Within Limits', pct, color:'#22c55e' };
}

function analyze(saveToHistory) {
  const ph = parseFloat(document.getElementById('ph-input').value) || 0;
  const tds = parseFloat(document.getElementById('tds-input').value) || 0;
  const temp = parseFloat(document.getElementById('temp-input').value) || 0;
  const ir = parseFloat(document.getElementById('ir-input').value) || 0;
  const limits = LIMITS[currentSol];
  const ts = new Date();

  const phSt = getStatus(ph, limits, 'ph');
  const tdsSt = getStatus(tds, limits, 'tds');
  const tempSt = getStatus(temp, limits, 'temp');
  const irSt = getStatus(ir, limits, 'ir');

  const statuses = [phSt.status, tdsSt.status, tempSt.status, irSt.status];
  let verdict, verdictClass, verdictIcon;
  if (statuses.includes('danger')) {
    verdict = 'UNSAFE — Exceeds safety limits'; verdictClass = 'verdict-danger'; verdictIcon = '⚠️';
  } else if (statuses.includes('warn')) {
    verdict = 'CAUTION — Borderline parameters detected'; verdictClass = 'verdict-warn'; verdictIcon = '🔶';
  } else if (statuses.filter(s => s === 'excellent').length >= 2) {
    verdict = 'EXCELLENT — All parameters optimal'; verdictClass = 'verdict-safe'; verdictIcon = '✅';
  } else {
    verdict = 'SAFE — Within acceptable limits'; verdictClass = 'verdict-safe'; verdictIcon = '✅';
  }

  lastResult = { ph, tds, temp, ir, phSt, tdsSt, tempSt, irSt, verdict, limits, ts, sol: currentSol };
  if (saveToHistory) {
    history.unshift(lastResult);
    if (history.length > 20) history.pop();
  }

  const badgeMap = { excellent: 'badge-excellent', safe: 'badge-safe', good: 'badge-safe', warn: 'badge-warn', danger: 'badge-danger' };
  const metricCard = (name, val, unit, st) => `<div class="metric-card">
    <div class="metric-top"><span class="metric-name">${name}</span><span class="metric-badge ${badgeMap[st.status]||'badge-safe'}">${st.label}</span></div>
    <div class="metric-val">${Number.isInteger(val) ? val : val.toFixed(1)}</div>
    <div class="metric-unit">${unit}</div>
    <div class="metric-bar"><div class="metric-bar-fill" style="width:${st.pct}%;background:${st.color}"></div></div>
  </div>`;

  const whoRow = (param, val, st) => {
    const lim = limits[param];
    const range = (param === 'ph' || param === 'temp') ? `${lim.min} – ${lim.max}${lim.unit}` : (param === 'tds' ? `Max ${lim.max} ${lim.unit}` : `< ${lim.max} ${lim.unit}`);
    return `<tr><td><b>${lim.label}</b></td><td class="param-measured">${Number.isInteger(val) ? val : val.toFixed(2)} ${lim.unit}</td><td>${range}</td><td><span class="status-dot" style="background:${st.color}"></span>${st.label}</td></tr>`;
  };

  document.getElementById('results').innerHTML = `
    <div class="verdict-card ${verdictClass}">
      <div class="verdict-icon">${verdictIcon}</div>
      <div>
        <div class="verdict-title">${verdict}</div>
        <div class="verdict-sub">${limits.label} · Updated ${ts.toLocaleTimeString()} · Ref: ${limits.whoRef}</div>
      </div>
    </div>
    <div class="result-grid">
      ${metricCard('pH Level', ph, 'pH units (0–14)', phSt)}
      ${metricCard('TDS', tds, 'parts per million', tdsSt)}
      ${metricCard('Temperature', temp, 'degrees Celsius', tempSt)}
      ${metricCard('IR / Turbidity', ir, 'raw ADC value', irSt)}
    </div>
    <div class="who-table">
      <table>
        <thead><tr><th>Parameter</th><th>Measured</th><th>WHO / Standard Limit</th><th>Status</th></tr></thead>
        <tbody>${whoRow('ph', ph, phSt)}${whoRow('tds', tds, tdsSt)}${whoRow('temp', temp, tempSt)}${whoRow('ir', ir, irSt)}</tbody>
      </table>
    </div>
  `;
  document.getElementById('report-btn').disabled = false;
}

function openReport() {
  if (!lastResult) return;
  const r = lastResult, L = r.limits;
  document.getElementById('report-content').innerHTML = `
    <div style="text-align:center;margin-bottom:16px;"><h3>BioSense AI — Liquid Quality Report</h3><small>${r.ts.toLocaleString()}</small></div>
    <div class="report-row"><span>Solution Type</span><b>${L.label}</b></div>
    <div class="report-row"><span>Standard Reference</span><span>${L.whoRef}</span></div>
    <div class="report-row"><span>Overall Verdict</span><b>${r.verdict}</b></div>
    <div class="report-row"><span>pH Level</span><span>${r.ph.toFixed(2)} (${L.ph.min}–${L.ph.max}) → <b>${r.phSt.label}</b></span></div>
    <div class="report-row"><span>TDS</span><span>${r.tds} PPM (Max ${L.tds.max}) → <b>${r.tdsSt.label}</b></span></div>
    <div class="report-row"><span>Temperature</span><span>${r.temp.toFixed(1)} °C (Max ${L.temp.max}) → <b>${r.tempSt.label}</b></span></div>
    <div class="report-row"><span>IR / Turbidity</span><span>${r.ir} raw (Max ${L.ir.max}) → <b>${r.irSt.label}</b></span></div>
  `;
  document.getElementById('modal').classList.add('open');
}
function closeModal() { document.getElementById('modal').classList.remove('open'); }
function downloadReport() {
  if (!lastResult) return;
  const blob = new Blob([document.getElementById('report-content').innerHTML], { type: 'text/html' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = `BioSense_Report_${lastResult.ts.toISOString().slice(0,10)}.html`;
  a.click();
}
function showHistory() {
  if (!history.length) { alert('No snapshots saved yet. Click "Save Snapshot to History" to record a reading.'); return; }
  alert('Saved History:\n\n' + history.map((h, i) => `${i+1}. [${h.ts.toLocaleTimeString()}] ${LIMITS[h.sol].label} — ${h.verdict.split('—')[0].trim()} (pH:${h.ph.toFixed(1)}, TDS:${h.tds})`).join('\n'));
}

analyze(false);
setInterval(fetchESP32Data, 1500);
fetchESP32Data();
</script>
</body>
</html>
)rawliteral";

void readSensors() {
  if (simMode) {
    // Realistic cycling profiles matching your thesis dataset
    switch (simIndex) {
      case 0: currentPh = 6.71; currentTds = 4950; currentTemp = 26.5; currentIr = 210; break; // Fresh Cow Milk
      case 1: currentPh = 8.48; currentTds = 5700; currentTemp = 27.8; currentIr = 890; break; // Detergent Milk
      case 2: currentPh = 7.08; currentTds = 48;   currentTemp = 25.3; currentIr = 75;  break; // RO Water
      case 3: currentPh = 7.61; currentTds = 842;  currentTemp = 27.2; currentIr = 310; break; // Bore Water
    }
    simIndex = (simIndex + 1) % 4;
    return;
  }

  // 1. Read Temperature (DS18B20)
  sensors.requestTemperatures();
  float t = sensors.getTempCByIndex(0);
  currentTemp = (t == DEVICE_DISCONNECTED_C) ? 25.0 : t;

  // 2. Multi-sample averaging for ADC stability
  long phSum = 0, tdsSum = 0, irSum = 0;
  for (int i = 0; i < 10; i++) {
    phSum += analogRead(PH_PIN);
    tdsSum += analogRead(TDS_PIN);
    irSum += analogRead(IR_PIN);
    delay(5);
  }

  // 3. Convert Raw ADC to Calibrated Metrics
  float phVoltage = (phSum / 10.0) * (3.3 / 4095.0);
  currentPh = constrain(7.0 + ((2.5 - phVoltage) / 0.18) + PH_OFFSET, 0.0, 14.0);

  float tdsVoltage = (tdsSum / 10.0) * (3.3 / 4095.0);
  float compensationCoeff = 1.0 + 0.02 * (currentTemp - 25.0);
  float compVoltage = tdsVoltage / compensationCoeff;
  currentTds = (133.42 * pow(compVoltage, 3) - 255.86 * pow(compVoltage, 2) + 857.39 * compVoltage) * 0.5 * TDS_CALIBRATION_FACTOR;
  if (currentTds < 0) currentTds = 0;

  currentIr = irSum / 10;
}

void updateLCD() {
  // Display ONLY the calibrated sensor values on the 16x2 LCD (No decision text)
  lcd.setCursor(0, 0);
  lcd.print("pH:");
  lcd.print(currentPh, 1);
  lcd.print(" TDS:");
  lcd.print((int)currentTds);
  lcd.print("    ");

  lcd.setCursor(0, 1);
  lcd.print("T:");
  lcd.print(currentTemp, 1);
  lcd.print("C IR:");
  lcd.print(currentIr);
  lcd.print("    ");
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleData() {
  if (server.hasArg("sim")) {
    simMode = (server.arg("sim") == "1");
  }
  
  // Allow cross-origin requests so local HTML files on your PC can also fetch from 192.168.4.1
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");

  String json = "{";
  json += "\"ph\":" + String(currentPh, 2) + ",";
  json += "\"tds\":" + String(currentTds, 0) + ",";
  json += "\"temp\":" + String(currentTemp, 1) + ",";
  json += "\"ir\":" + String(currentIr) + ",";
  json += "\"mode\":\"" + String(simMode ? "Sim Stream" : "Physical Pins") + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("BioSense AI");
  lcd.setCursor(0, 1);
  lcd.print("192.168.4.1");

  sensors.begin();
  pinMode(PH_PIN, INPUT);
  pinMode(TDS_PIN, INPUT);
  pinMode(IR_PIN, INPUT);

  WiFi.softAP(ssid, password);
  Serial.print("AP Started. Open http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  delay(1500);
  lcd.clear();
}

void loop() {
  server.handleClient();

  if (millis() - lastReadTime >= 1500) {
    lastReadTime = millis();
    readSensors();
    updateLCD();
  }
}
```[cite: 36, 37, 42, 44]

---

## 3. Step 2: Run the Live Pipeline

1. **Power & Connect:** Once uploaded, open your laptop or phone Wi-Fi settings and connect to **`BioSense_AI_AP`** using the password **`password123`**.
2. **Launch the Dashboard:** Open Chrome/Edge and go to **`[http://192.168.4.1](http://192.168.4.1)`** (or double-click your local `.html` file—both connect to `192.168.4.1/data` automatically).
3. **Verify Real-Time Sync:**
   * The top status pill turns green (`ESP32 Live`).
   * The 16x2 LCD displays only `pH`, `TDS`, `T`, and `IR`[cite: 37].
   * Click **Physical Pins** in the left panel to toggle it to **Sim Stream (Active)**—you will immediately watch the ESP32 cycle through your thesis samples (Fresh Cow Milk, Detergent-Adulterated Milk, RO Water, Bore Water) on the physical 16x2 LCD while the webpage dynamically recalculates the WHO/FSSAI/Codex limits and flips the verdict card between **EXCELLENT**, **CAUTION**, and **UNSAFE** in real time[cite: 42, 44].

---

## 4. Step 3: Calibrating When You Connect Physical Probes

When you attach your physical probes to GPIO `34` (pH), `35` (TDS), `32` (IR), and `4` (DS18B20)[cite: 37]:
1. **pH Calibration:** Rinse the glass bulb with distilled water, place it in a **pH 7.0 buffer solution**, and look at the pH reading shown on the LCD/webpage[cite: 37]. Subtract that displayed value from `7.0` (for example, if it reads `6.65`, your offset is `+0.35`), update `const float PH_OFFSET = 0.35;` in the code, and re-upload.
2. **TDS Calibration:** Place the TDS probe in a standard calibration solution (e.g., `342 PPM` or `1000 PPM` NaCl) and adjust `TDS_CALIBRATION_FACTOR` proportionally (`Known PPM / Measured PPM`)[cite: 37].

Would you like a quick wiring pinout diagram for connecting the four sensor modules and 16x2 I2C LCD to your ESP32 Dev Module?