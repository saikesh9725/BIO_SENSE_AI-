# 🧪 BioSense AI — Real-Time IoT Liquid Quality & Adulteration Analyzer

**BioSense AI** is an ESP32-powered embedded telemetry and liquid quality screening system. It combines multi-sensor data acquisition (pH, Total Dissolved Solids, Temperature, and Infrared Turbidity) with an onboard Wi-Fi Access Point (`192.168.4.1`), a local `16x2` I2C LCD display, and an interactive web dashboard that evaluates liquid samples against **WHO**, **BIS**, **FSSAI**, and **Codex Alimentarius** standards in real time.

---

## 📋 Table of Contents
- [Key Features](#-key-features)
- [System Architecture & Workflow](#-system-architecture--workflow)
- [Hardware Pinout & Wiring](#-hardware-pinout--wiring)
- [Sensor Signal Processing & Calibration](#-sensor-signal-processing--calibration)
- [Supported Liquid Profiles & Standards](#-supported-liquid-profiles--standards)
- [Getting Started](#-getting-started)
- [Dashboard Usage Modes](#-dashboard-usage-modes)
- [Disclaimer](#-disclaimer)

---

## ✨ Key Features

* **Edge Telemetry & Zero-Internet Operation:** The ESP32 hosts a standalone Wi-Fi Access Point (`BioSense_AI_AP`) and serves the entire web application directly from Flash memory (`PROGMEM`), requiring zero external servers or internet access.
* **Dual-Display Output:**
  * **Hardware LCD (`16x2` I2C):** Displays clean, distraction-free calibrated sensor metrics (`pH`, `TDS`, `Temp`, `IR`) updated every `1.5 seconds`.
  * **Real-Time Web Dashboard:** Polls the ESP32 `/data` JSON endpoint every `1500 ms` with CORS support (`Access-Control-Allow-Origin: *`), allowing both `http://192.168.4.1` and local standalone HTML files to sync live.
* **Built-In Simulation Stream (`Sim Stream`):** Toggleable directly from the UI (`?sim=1`) to cycle through realistic reference profiles (Fresh Cow Milk, Detergent-Adulterated Milk, RO Water, and Bore Water) for hardware-free demonstrations and testing.
* **Standalone Manual Analyzer (`BioSense AI — Liquid Quality Analyzer.html`):** Includes a dedicated offline analysis interface with quick presets, manual sliders/inputs, session history (up to 20 snapshots), and one-click downloadable HTML diagnostic reports.

---

## 🔄 System Architecture & Workflow

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                         1. HARDWARE ACQUISITION                         │
│  [pH Probe: GPIO 34]   [TDS Probe: GPIO 35]   [IR Turbidity: GPIO 32]   │
│                        [DS18B20 Temp: GPIO 4]                           │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ (10-sample ADC averaging + Temp Comp)
                                     ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                      2. ESP32 EDGE PROCESSING CORE                      │
│  • Reads & calibrates sensors every 1500 ms                             │
│  • Updates 16x2 I2C LCD (0x27) with live numeric readings               │
│  • Runs WiFi SoftAP ("BioSense_AI_AP" @ 192.168.4.1) & WebServer (80)   │
└──────────────┬───────────────────────────────────────────┬──────────────┘
               │ Serves UI (PROGMEM)                       │ GET /data?sim=0|1
               ▼                                           ▼
┌──────────────────────────────┐            ┌─────────────────────────────┐
│    3. EMBEDDED LIVE UI       │            │    JSON TELEMETRY STREAM    │
│    (http://192.168.4.1)      │◄───────────┤  {"ph":6.71,"tds":4950,...} │
└──────────────┬───────────────┘            └─────────────────────────────┘
               │
               ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                   4. CLIENT-SIDE COMPLIANCE ENGINE                      │
│  • Evaluates readings against WHO / BIS / FSSAI / Codex thresholds      │
│  • Generates Verdict (EXCELLENT / SAFE / CAUTION / UNSAFE)              │
│  • Logs History & Exports Printable HTML Quality Reports                │
└─────────────────────────────────────────────────────────────────────────┘
```

### Step-by-Step Execution Flow
1. **Initialization (`setup`):** The ESP32 initializes the `16x2` I2C LCD (`0x27`), starts the DallasTemperature 1-Wire bus, configures ADC1 input pins, launches the SoftAP (`BioSense_AI_AP`), and starts the HTTP server on port `80`.
2. **Sampling Loop (`loop`):** Every `1500 ms`, `readSensors()` polls the DS18B20 temperature sensor and performs a **10-sample moving average** (with `5 ms` intervals) across the three analog channels (`PH_PIN`, `TDS_PIN`, `IR_PIN`) to suppress ADC noise.
3. **API & UI Delivery:**
   * `GET /` streams the compressed dashboard (`INDEX_HTML`) stored in `PROGMEM`.
   * `GET /data` returns real-time JSON telemetry and accepts `?sim=1` or `?sim=0` to dynamically switch between simulated datasets and physical GPIO readings.
4. **Client Evaluation (`analyze`):** The browser classifies each parameter into `Excellent`, `Good/Clear`, `Acceptable/Turbid`, or `Out of Range`, computes an overall safety verdict, and unlocks downloadable HTML reports.

---

## 🔌 Hardware Pinout & Wiring

| Component | Signal Type | ESP32 GPIO Pin | Notes |
| :--- | :--- | :--- | :--- |
| **pH Sensor Module** | Analog (`ADC1`) | `GPIO 34` | Input-only ADC1 pin (Wi-Fi safe) |
| **TDS Sensor Module** | Analog (`ADC1`) | `GPIO 35` | Input-only ADC1 pin (Wi-Fi safe) |
| **IR / Turbidity Sensor** | Analog (`ADC1`) | `GPIO 32` | Raw 12-bit ADC range (`0 – 4095`) |
| **DS18B20 Temp Probe** | Digital (`1-Wire`) | `GPIO 4` | Requires $4.7\text{ k}\Omega$ pull-up resistor to `3.3V` |
| **16x2 LCD (I2C)** | `SDA` / `SCL` | `GPIO 21` / `GPIO 22` | Default ESP32 I2C bus; I2C Address: `0x27` |

> **Note:** Analog sensors are intentionally mapped to **ADC1** (`GPIO 32, 34, 35`) because ESP32 **ADC2** pins conflict with the Wi-Fi driver when `WiFi.softAP()` is active.

---

## 📐 Sensor Signal Processing & Calibration

The firmware converts raw 12-bit ESP32 ADC readings (`0–4095` at $3.3\text{ V}$ reference) into physical units using the following equations:

1. **pH Calculation:**
   $$V_{\text{pH}} = \left(\frac{1}{10}\sum_{i=1}^{10} \text{ADC}_{\text{pH},i}\right) \times \frac{3.3}{4095.0}$$
   $$\text{pH} = \text{clamp}\left(7.0 + \frac{2.5 - V_{\text{pH}}}{0.18} + \text{PH\_OFFSET},\; 0.0,\; 14.0\right)$$

2. **Temperature-Compensated TDS (PPM):**
   $$V_{\text{comp}} = \frac{V_{\text{TDS}}}{1.0 + 0.02 \times (T_{\text{current}} - 25.0)}$$
   $$\text{TDS} = \left(133.42 V_{\text{comp}}^3 - 255.86 V_{\text{comp}}^2 + 857.39 V_{\text{comp}}\right) \times 0.5 \times \text{TDS\_CALIBRATION\_FACTOR}$$

### Probe Calibration Constants
Before deploying with physical probes, adjust these constants in `BIO_Sense_ESP32 Code.cpp`:
* `PH_OFFSET` (Default: `0.00`): Immerse the probe in a **pH 7.0** buffer solution and set `PH_OFFSET = 7.0 - Measured_pH`.
* `TDS_CALIBRATION_FACTOR` (Default: `1.00`): Immerse the probe in a known NaCl calibration standard (e.g., `342 PPM` or `1000 PPM`) and set `TDS_CALIBRATION_FACTOR = Known_PPM / Measured_PPM`.

---

## 📊 Supported Liquid Profiles & Standards

| Solution Profile | pH Range | Max / Target TDS | Max Temp | Max IR (Raw) | Reference Standard |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Drinking Water** | `6.5 – 8.5` | `0 – 1000 PPM` | $\le 25^\circ\text{C}$ | `< 300` | WHO Guidelines for Drinking-water Quality, 4th Ed. |
| **RO / Purified Water** | `6.5 – 7.5` | `0 – 150 PPM` | $\le 30^\circ\text{C}$ | `< 150` | WHO + BIS IS 10500:2012 |
| **Bore Water** | `6.5 – 8.5` | `0 – 1000 PPM` | $\le 30^\circ\text{C}$ | `< 600` | WHO Drinking Water Guidelines |
| **Fresh Cow Milk** | `6.4 – 6.8` | `4500 – 5500 PPM` | $\le 10^\circ\text{C}$ | `< 800` | FSSAI / FAO Codex Stan 206-1999 |
| **Milk Quality Check** | `6.4 – 6.9` | `4500 – 5300 PPM` | $\le 35^\circ\text{C}$ | `< 850` | FSSAI / PFA Act, BIS IS 1479 *(pH > 7.0 flags alkali/detergent)* |
| **Fruit Juice** | `3.0 – 4.5` | `0 – 3000 PPM` | $\le 10^\circ\text{C}$ | `< 1200` | Codex Stan 247-2005 (Fruit Juices) |

---

## 🚀 Getting Started

### 1. Required Arduino Libraries
Install the following libraries via the Arduino Library Manager before flashing `BIO_Sense_ESP32 Code.cpp`:
* `WiFi` & `WebServer` *(Built-in with ESP32 Board Package)*
* `LiquidCrystal_I2C` by Frank de Brabander
* `OneWire` by Paul Stoffregen
* `DallasTemperature` by Miles Burton

### 2. Flash the Firmware
1. Open `BIO_Sense_ESP32 Code.cpp` in Arduino IDE or PlatformIO.
2. Select your ESP32 board (e.g., **ESP32 Dev Module**) and COM port.
3. Upload the sketch. Once booted, the LCD will display `BioSense AI` and `192.168.4.1`.

### 3. Connect & Monitor
1. Connect your PC or smartphone to the Wi-Fi network:
   * **SSID:** `BioSense_AI_AP`
   * **Password:** `password123`
2. Navigate to **`http://192.168.4.1`** in any modern web browser.

---

## 🖥️ Dashboard Usage Modes

This repository includes two ways to interact with the analyzer:

1. **Live ESP32 Embedded Dashboard (`http://192.168.4.1`):**
   * Automatically syncs every `1.5s` when **Live: ON** is active.
   * Click **Physical Pins** to toggle **Sim Stream (Active)** and test live threshold transitions without submerged probes.
   * Adjusting any slider or quick preset automatically pauses live sync so you can inspect hypothetical values.
2. **Standalone Offline Analyzer (`BioSense AI — Liquid Quality Analyzer.html`):**
   * Open directly in any browser without an ESP32 connected.
   * Ideal for manual data entry from Serial Monitor logs, running built-in presets (*Fresh Milk*, *Adulterated Milk*, *RO Water*, *Bore Water*, *Safe Tap*, *Fruit Juice*), and exporting formatted `.html` lab screening reports.

---

## ⚠️ Disclaimer

This project is intended for **educational, prototyping, and preliminary screening purposes only**. Sensor accuracy depends on regular calibration with certified buffer solutions. For regulatory compliance, potable water certification, or health decisions, always verify samples with an accredited laboratory.