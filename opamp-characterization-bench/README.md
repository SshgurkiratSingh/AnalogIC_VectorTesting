# Op-Amp Characterization Bench: Next.js Frontend & In-Browser Simulator

[![Next.js 16](https://img.shields.io/badge/Frontend-Next.js%2016%20%2F%20React%2019-black?style=for-the-badge&logo=next.js)](.)
[![Tailwind CSS](https://img.shields.io/badge/UI-Tailwind%20CSS-38bdf8?style=for-the-badge&logo=tailwindcss)](.)
[![Chart.js](https://img.shields.io/badge/Plotting-Chart.js-ff6384?style=for-the-badge&logo=chartdotjs)](.)
[![WebSerial API](https://img.shields.io/badge/Hardware-WebSerial%20USB-4285f4?style=for-the-badge&logo=googlechrome)](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API)
[![Simulation Mode](https://img.shields.io/badge/Simulation-In--Browser%20DSP-purple?style=for-the-badge)](.)

An interactive web dashboard and vector testing workstation for the LM741 operational amplifier characterization bench. Features zero-driver WebSerial USB connectivity, WebSocket connectivity for the ESP32 wireless bridge, and an **In-Browser Circuit Simulator** that mathematically models the hardware and op-amp transfer curves without requiring physical hardware.

---

## 🚀 Quickstart: Launching the Bench

### Prerequisites
- [Node.js](https://nodejs.org/) v18.0.0 or later (v20+ recommended).
- [npm](https://www.npmjs.com/) v9.0.0 or later.
- A modern browser supporting WebSerial (Chrome, Edge, Brave, Opera).

### Installation & Local Server
```bash
# From repository root or within this directory:
cd opamp-characterization-bench/frontend

# Install dependencies
npm install

# Run the local development server
npm run dev
```

Navigate to **[http://localhost:3000](http://localhost:3000)** in your browser.

---

## 🧪 In-Browser Simulation Mode (Driverless & Hardware-Bypassed)

Simulation Mode enables complete evaluation, debugging, and demonstration of the characterization bench directly inside your browser without connecting an Arduino, breadboard, or power supply.

### How to Activate
1. Open the application at [http://localhost:3000](http://localhost:3000).
2. Click the purple **`[🧪 Run Simulation Mode]`** button in the top right of the navigation header.
3. The connection pill will illuminate purple: **`SIMULATION ACTIVE (Hardware Bypassed)`**.
4. A purple banner will confirm the in-browser LM741 simulation engine is actively synthesizing live frames.

### What is Simulated?
- **LM741 Internal Physics:** Large-signal transfer characteristic with finite open-loop differential gain ($A_{OL} = 200,000 \text{ V/V}$ / $106\text{ dB}$), input offset voltage ($V_{os} \approx 1.2\text{ mV}$), input bias currents ($I_b \approx 94\text{ nA}$), and supply rail clipping at $\pm 13.5\text{ V}$.
- **Resistor Ladder & On-Resistance:** Precise voltage division considering CD74HC4067 internal multiplexer switch resistance ($R_{on} = 70\,\Omega$).
- **ADS1115 ADC Emulation:** 16-bit analog-to-digital conversion with programmable gain amplifier (PGA) scaling, noise, and clipping.
- **Topologies:**
  - `INVERTING`: $V_{out} = -V_{in} \cdot \frac{R_f + R_{on}}{R_{in} + R_{on}}$
  - `NON_INVERTING`: $V_{out} = V_{in} \cdot \left(1 + \frac{R_f + R_{on}}{R_g + R_{on}}\right)$
  - `FOLLOWER`: Unity gain buffer ($A_v = 1.0$)
  - `OPEN_LOOP` / `COMPARATOR`: Rail-to-rail saturation with hard-blocked AIN3 channel for safety.
  - `SCHMITT_INV`: Hysteresis loop with upper and lower threshold trip points ($V_{UTP}, V_{LTP}$).
  - `PRECISION_RECT`: Half-wave diode rectification with virtual ground compensation.
- **Parametric Characterization:** Generates realistic $V_{os}$, $I_b$, $A_{ol}$, CMRR, and PSRR telemetry.
- **DC Transfer Sweeps & DSP:** Real-time Chart.js scatter plots, ordinary least squares linear regression ($R^2$, slope, intercept), numerical slew rate, and CSV data export.

To exit simulation, simply click **`Exit Simulation`**.

---

## ⚡ Connecting to Physical Hardware

### Mode 1: USB WebSerial Connection (Direct Cable)
1. Flash the Arduino Mega 2560 firmware from `../../firmware/` using PlatformIO or Arduino IDE.
2. Connect your Arduino Mega to your computer via USB.
3. Select **WebSerial USB (Serial0)** in the transport dropdown.
4. Click **Connect** and select the Arduino Mega serial port in the browser prompt.
5. The status pill will display **CONNECTED** with active byte counters.

### Mode 2: ESP32 Wi-Fi WebSocket Connection (Wireless)
1. Power on the bench with the ESP32 wireless bridge module attached.
2. Connect your computer to the Wi-Fi access point:
   - **SSID:** `OpAmp-Bench-Kit`
   - **Password:** `analogic123`
3. Select **ESP32 Wi-Fi (WebSocket)** in the transport dropdown.
4. Verify the WebSocket URL (default: `ws://192.168.4.1/ws`).
5. Click **Connect**.

---

## 📊 Features & Tabs Overview

- **Sweep & Plot:** Configure DC voltage sweep parameters (start, stop, step) and trigger real-time sweeps. Displays raw scatter data, linear regression fit line, and point-by-point gain.
- **Gain Search:** Enter a desired target closed-loop gain (e.g. `10.0x`). The engine evaluates all resistor ladder combinations and programs the tap pair yielding minimum percentage error.
- **Live Schematic:** Dynamic SVG schematic showing active multiplexer routing, live nodal voltages, and op-amp terminal potentials.
- **Manual Matrix:** Direct bit-level diagnostic control over all seven CD74HC4067 multiplexers (`U4`, `U6`, `U7`, `U8`, `U2`, `U9`, `U10`).
- **Calibration:** Interactive 2-point ADC gain/offset calibration wizard stored persistently in ATmega2560 EEPROM with CRC32 verification.
- **Pin Map:** Complete cross-reference of ATmega2560 GPIO assignments and safety rules.
- **Protocol:** Live JSON-RPC terminal inspector showing raw TX/RX frames and event messages.

---

## 🛠️ Production Build

To build an optimized production bundle:
```bash
npm run build
npm run start
```
The application will be served statically on port 3000.
