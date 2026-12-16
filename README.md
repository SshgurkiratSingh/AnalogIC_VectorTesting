# AnalogIC VectorTesting & LM741 Characterization Bench

[![C++11 / Arduino.h](https://img.shields.io/badge/Firmware-Pure%20Arduino.h%20%2F%20C%2B%2B11-00599c?style=for-the-badge&logo=arduino)](firmware/)
[![PlatformIO](https://img.shields.io/badge/Build-PlatformIO%20%2F%20Arduino%20IDE-orange?style=for-the-badge&logo=platformio)](https://platformio.org/)
[![Next.js 16](https://img.shields.io/badge/Frontend-Next.js%2016%20%2F%20React%2019-black?style=for-the-badge&logo=next.js)](opamp-characterization-bench/frontend/)
[![WebSerial](https://img.shields.io/badge/WebSerial-Zero--Driver%20Browser-4285f4?style=for-the-badge&logo=googlechrome)](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API)
[![Simulation Mode](https://img.shields.io/badge/Simulation-In--Browser%20DSP%20Simulator-purple?style=for-the-badge)](opamp-characterization-bench/frontend/)
[![Host Tests](https://img.shields.io/badge/Tests-18%2F18%20PASS%20(100%25%20Green)-brightgreen?style=for-the-badge)](firmware/test/)

An automated analog integrated circuit (IC) characterization bench, automated test equipment (ATE), and educational vector testing platform for the Texas Instruments LM741 operational amplifier. The system features a deterministic real-time safety controller written in pure standard `Arduino.h`, an ESP32 Wi-Fi / WebSocket bridge, and a modern Next.js 16 / React 19 web dashboard with native **WebSerial**, **WebSocket**, and an **In-Browser Hardware-Bypassed Simulation Mode**.

---

## Table of Contents
1. [Key Features](#1-key-features)
2. [Quickstart: In-Browser Simulation Mode (No Hardware Needed)](#2-quickstart-in-browser-simulation-mode-no-hardware-needed)
3. [Full Project Setup & Installation Guide](#3-full-project-setup--installation-guide)
   - [Prerequisites](#prerequisites)
   - [Repository Structure](#repository-structure)
   - [Step 1: Next.js Frontend Setup](#step-1-nextjs-frontend-setup)
   - [Step 2: Arduino Firmware Compilation & Flashing](#step-2-arduino-firmware-compilation--flashing)
   - [Step 3: ESP32 Wireless Bridge Setup (Optional)](#step-3-esp32-wireless-bridge-setup-optional)
   - [Step 4: Running Native Unit Tests](#step-4-running-native-unit-tests)
4. [Hardware Architecture & Electrical Safety](#4-hardware-architecture--electrical-safety)
   - [Block Diagram](#block-diagram)
   - [Multiplexer Matrix & Pin Allocation](#multiplexer-matrix--pin-allocation)
   - [Resistor Ladder Attenuation Network](#resistor-ladder-attenuation-network)
   - [Critical Hardware Safety Interlocks](#critical-hardware-safety-interlocks)
5. [Supported Circuit Topologies](#5-supported-circuit-topologies)
6. [JSON-RPC Telemetry & Protocol Specification](#6-json-rpc-telemetry--protocol-specification)
7. [Comprehensive Documentation Index](#7-comprehensive-documentation-index)

---

## 1. Key Features

- **Pure `Arduino.h` Deterministic Firmware:** Built strictly on standard `<Arduino.h>`, `<Wire.h>`, `<EEPROM.h>`, and `<avr/pgmspace.h>` with zero third-party framework dependencies, dynamic heap allocation, or external JSON libraries. Fully compatible with standard Arduino IDE and PlatformIO.
- **In-Browser Simulation Mode:** Completely bypasses physical hardware. Simulates LM741 internal open-loop gain ($A_{OL} \approx 200,000$), rail saturation ($\pm 13.5\text{ V}$), nodal KCL attenuation, settling time, and ADS1115 16-bit quantization noise in real-time.
- **Zero-Driver WebSerial Interface:** Direct USB CDC serial communication via W3C WebSerial API directly from Chromium browsers (Google Chrome, Microsoft Edge, Opera, Brave).
- **ESP32 Wi-Fi Bridge:** Standalone SoftAP (`OpAmp-Bench-Kit`) serving WebSocket RPC and live streaming.
- **Live In-Browser DSP & Plotting:** Interactive Chart.js DC transfer curves, real-time gain estimation ($\text{V/V}$ and $\text{dB}$), linear regression ($R^2$, slope, intercept), numerical slew rate calculation, and one-click CSV export.
- **Automated Parametric Extraction:** Automatic sequencing and extraction of input offset voltage ($V_{os}$), input bias current ($I_b$), open-loop gain ($A_{ol}$), CMRR, PSRR, and gain-bandwidth product ($f_T$).
- **Multi-Level Safety Protection:** Hardware 4.7 V Zener output clamping, open-loop AIN3 ADC tap isolation, 5-second hardware watchdog timer, CRC32 EEPROM calibration validation, and compile-time pin validation.
- **100% Green Host Unit Test Suite:** 18 comprehensive native C++11 host tests verifying nodal physics, safety validators, ADC drivers, EEPROM, and command parsers.

---

## 2. Quickstart: In-Browser Simulation Mode (No Hardware Needed)

You can run and evaluate the entire testbench immediately on your computer without any physical microcontroller, breadboard, or op-amp IC!

```bash
# 1. Clone the repository
git clone https://github.com/gurkirat001/AnalogIC_test.git
cd AnalogIC_test

# 2. Enter frontend directory and install dependencies
cd opamp-characterization-bench/frontend
npm install

# 3. Start local development server
npm run dev
```

1. Open **[http://localhost:3000](http://localhost:3000)** in Google Chrome, Microsoft Edge, or any modern browser.
2. Click **Live Simulator** or open [the live lab](http://localhost:3000/simulate). Change the waveform, topology, feedback, load, rails or device parameters to recalculate the triggered scope. Try **Slew limiting** and **Hysteresis**, inspect a sample, or export the selected view as CSV or JSON. DC transfer supports all circuits. Bode plots apply to the linearized amplifier and open-loop modes.
   - **Transistor SPICE** runs ngspice 46 locally in a WebAssembly worker. It uses 26 bipolar transistors based on the [classic 741 circuit](https://pallen.ece.gatech.edu/Academic/ECE_6412/Spring_2003/L220-ACAnalysisof741-2UP.pdf) with estimated device parameters and [TI LM741 typical values](https://www.ti.com/product/LM741) as targets. **Fast** retains the adjustable single-pole model. Neither mode reads hardware.
   - Try **Noise floor** to see output fluctuations in µV with the mean removed. **Single** generates another realization. The scope adds random-phase bands derived from ngspice output noise at the DC operating point, from 1 Hz to the lesser of Nyquist and 10 MHz. This approximation cannot predict noise during nonlinear switching. Schmitt and rectifier modes omit noise and AC. CSV exports the displayed samples. SPICE JSON includes the deck and noise seed.
   - Compare **Hot drift** at 25 and 85 °C. Added input offset drift is relative to 25 °C, on top of transistor temperature dependence. Junction temperature is specified directly. **Capacitive load** exercises output loading. Input, feedback and Miller capacitors are also adjustable. Actual process spread, package heating and board parasitics require hardware characterization.
   - Run `node --test tests/*.test.mjs` in the frontend directory using Node 22.18+. The SPICE tests run the same WASM solver as the browser.
   - To exercise the original bench commands instead, return to **Bench**, select **In-Browser Simulator (Mock)** and click **Connect**.
3. The dashboard status indicator turns purple: **`SIMULATION ACTIVE (Hardware Bypassed)`**.
4. **Try these simulation features:**
   - **DC Transfer Sweep:** Go to the *Sweep & Plot* tab, configure Start: `0.0 V`, Stop: `4.5 V`, Step: `0.05 V`, and click **Run DC Sweep**. Watch the simulated op-amp transfer curve plot in real time with automatic linear regression fit ($R^2 \approx 0.9999$).
   - **Topology Switching:** Click any topology pill (*Inverting*, *Non-Inverting*, *Follower*, *Schmitt Trigger*, *Precision Rectifier*) and observe live nodal voltages and schematic updates.
   - **Optimal Gain Search:** Switch to the *Gain Search* tab, enter a target gain (e.g. `10.0x`), and click **Search Optimal Gain**. The simulated engine calculates the lowest-error resistor ladder configuration.
   - **Export Data:** Click **Export CSV** to download raw characterization data directly to your machine.
   - **Exit Simulation:** Click **Exit Simulation** at any time to disconnect.

### DeepSeek assistant

Open **Live Simulator → DeepSeek**. Try `/read`, `/set circuit=inv rf=50 rin=10`, `/set view=Bode`, `/reset` or `/help`. Slash commands run locally, using the units shown beside each control. **Undo** restores the settings from before the most recent chat edit.

For natural-language requests, enter a [DeepSeek key](https://platform.deepseek.com/api_keys) in **Connection** on a trusted installation. The app keeps this key in tab memory and forwards it through the Next.js server. Clear the field or reload to forget it. Alternatively, for a private loopback installation, set `DEEPSEEK_API_KEY` in `opamp-characterization-bench/frontend/.env.local` and restart with `npm run dev -- --hostname 127.0.0.1`. Keep this file out of Git. Do not expose a server with a shared key publicly without authentication and usage limits.

Try “Set non-inverting gain to 10, open Bode, and measure phase at 1 kHz.” The [DeepSeek tool API](https://api-docs.deepseek.com/guides/tool_calls/) receives recent chat messages, simulated settings, readings and requested samples. Each prompt can trigger up to four billable requests including follow-ups. The assistant can edit the simulator, read measurements, probe the active plot and reset settings. It cannot access serial or Wi-Fi hardware. Replies support Markdown, tables, code and dollar-delimited math.

---

## 3. Full Project Setup & Installation Guide

### Prerequisites
- **Node.js:** v18.0.0 or later (v20+ recommended).
- **npm:** v9.0.0 or later.
- **Microcontroller Toolchain (Hardware Deployment):**
  - [Arduino IDE](https://www.arduino.cc/en/software) (v2.0+) OR [PlatformIO Core / IDE](https://platformio.org/).
- **Browser:** Google Chrome, Microsoft Edge, Brave, or Opera (required for WebSerial USB access; any browser works for Simulation Mode and Wi-Fi mode).
- **Host Compiler (Optional for native tests):** `g++` or `clang++` supporting C++11.

### Repository Structure
```text
AnalogIC_test/
├── docs/                                # In-depth university-grade reports & specs
│   ├── PROJECT_REPORT.md                # 900+ line comprehensive academic project report
│   ├── CIRCUIT_ANALYSIS.md              # Mathematical KCL nodal equations & error budget
│   ├── HARDWARE_ERRATA.md               # Hardware errata log (E1-E15) & firmware fixes
│   ├── PROTOCOL.md                      # JSON-RPC protocol specification & error codes
│   └── BRINGUP.md                       # Electrical bringup & hardware verification guide
├── firmware/                            # Arduino Mega 2560 safety controller firmware
│   ├── include/                         # Header files (pins.h, mux.h, ads.h, safety.h, proto.h)
│   ├── src/                             # Pure Arduino.h implementations
│   ├── test/                            # Native host unit tests (Phase 1, 2, 3)
│   └── platformio.ini                   # PlatformIO build configuration for ATmega2560
├── opamp-characterization-bench/
│   └── frontend/                        # Next.js 16 + React 19 interactive web bench
│       ├── src/app/                     # Dashboard UI, live controls, charts, schematics
│       ├── src/hooks/useWebSerial.ts    # Multi-transport driver + in-browser simulator engine
│       └── src/utils/dsp.ts             # Linear regression, slew rate, CSV export
├── bridge/                              # ESP32 Wi-Fi WebSocket bridge firmware
└── web/                                 # Zero-CDN standalone single-file fallback HTML5 bench
```

---

### Step 1: Next.js Frontend Setup
```bash
cd opamp-characterization-bench/frontend
npm install
npm run build    # Verify production compilation
npm run dev      # Start dev server on port 3000
```

---

### Step 2: Arduino Firmware Compilation & Flashing

The firmware is written in strict, portable C++11 and uses **only standard Arduino core headers** (`<Arduino.h>`, `<Wire.h>`, `<EEPROM.h>`).

#### Option A: Using PlatformIO (CLI or VS Code)
```bash
cd firmware
# Build the firmware
pio run -e mega

# Flash to connected Arduino Mega 2560
pio run -e mega -t upload
```

#### Option B: Using Arduino IDE
1. Open Arduino IDE.
2. Under **Tools > Board**, select **Arduino Mega or Mega 2560**.
3. Under **Tools > Processor**, select **ATmega2560 (Mega 2560)**.
4. Select the correct serial port under **Tools > Port**.
5. Open `firmware/src/main.cpp` (or load all files from `firmware/include` and `firmware/src` into a sketch folder).
6. Click **Upload** (Ctrl+U / Cmd+U).

---

### Step 3: ESP32 Wireless Bridge Setup (Optional)
If you wish to use wireless operation over Wi-Fi without a USB cable:
```bash
cd bridge
pio run -e esp32 -t upload       # Flash ESP32 bridge binary
pio run -e esp32 -t uploadfs     # Upload LittleFS web interface files
```
Once flashed, connect to the ESP32 Wi-Fi network:
- **SSID:** `OpAmp-Bench-Kit`
- **Password:** `analogic123`
- **IP Address:** `http://192.168.4.1` (or connect via frontend WebSocket to `ws://192.168.4.1/ws`).

---

### Step 4: Running Native Unit Tests
The test suite compiles with standard `g++` on your PC without needing physical hardware or an AVR cross-compiler:

```bash
# Run all 18 unit tests across Phase 1, Phase 2, and Phase 3:
./firmware/test/test_phase1 && ./firmware/test/test_phase2 && ./firmware/test/test_phase3
```

To recompile the unit tests from source:
```bash
# Phase 1: Pins validation, MUX safe state, KCL nodal models, Schmitt hysteresis
g++ -std=c++11 -Wall -Wextra -DHOST_TEST -I firmware/include -I firmware/src \
    firmware/test/unity.c firmware/src/model.cpp firmware/src/mux.cpp \
    firmware/test/test_phase1.cpp -o firmware/test/test_phase1

# Phase 2: ADS1115 driver, EEPROM CRC32, Safety validator, Watchdog, Self-test
g++ -std=c++11 -Wall -Wextra -DHOST_TEST -I firmware/include -I firmware/src \
    firmware/test/unity.c firmware/src/model.cpp firmware/src/mux.cpp \
    firmware/src/ads.cpp firmware/src/calib.cpp firmware/src/safety.cpp \
    firmware/test/test_phase2.cpp -o firmware/test/test_phase2

# Phase 3: Zero-allocation JSON-RPC parser, Mode transitions, Gain search, Sweep engine
g++ -std=c++11 -Wall -Wextra -DHOST_TEST -I firmware/include -I firmware/src \
    firmware/test/unity.c firmware/src/model.cpp firmware/src/mux.cpp \
    firmware/src/ads.cpp firmware/src/calib.cpp firmware/src/safety.cpp \
    firmware/src/modes.cpp firmware/src/proto.cpp \
    firmware/test/test_phase3.cpp -o firmware/test/test_phase3
```
**Expected Output:** `18 Tests 0 Failures (100% Green)`.

---

## 4. Hardware Architecture & Electrical Safety

### Block Diagram
```text
  Browser Station (Chrome / Edge)
   │
   ├──────► In-Browser Simulator (Hardware Bypassed: Math + KCL)
   │
   ├──────► Wi-Fi WebSocket (ws://192.168.4.1/ws) ──► ESP32 Bridge
   │                                                       │
   │                                                       │ UART 115200 (Level shifted)
   │                                                       ▼
   └──────► USB WebSerial API (115200 Baud) ────────► Arduino Mega 2560 Controller
                                                           │
        ┌───────────────────┬───────────────────┬──────────┴────────┬───────────────────┐
        ▼                   ▼                   ▼                   ▼                   ▼
   Gen Channel A       Gen Channel B      Feedback Matrix     Output Measurement     ADS1115 ADC
   U7 (Source A)       U4 (Source B)       U9 (Rf Resistor)    U2 (Output Atten)     (I2C 0x48)
   U8 (Level Tap)      U6 (Level Tap)      U10 (Route Mux)     D1 (4.7V Zener Clamp) AIN0: Vout
        │                   │                   │                   │                AIN1: +Vin
        ▼                   ▼                   ▼                   ▼                AIN2: -Vin
   +Vin (LM741 Pin 3)  -Vin (LM741 Pin 2)  Feedback Loop       Vout (LM741 Pin 6)    AIN3: Rf tap
```

### Multiplexer Matrix & Pin Allocation
All GPIO pins are verified at compile-time to prevent conflict with SPI bus lines (`D50..D53`):

| IC | Designator | Function | Address Pins ($S_0, S_1, S_2$) | $S_3$ State | Output Destination |
|:---|:---|:---|:---|:---|:---|
| CD74HC4067 | **U4** | Inverting Input Generator (-Vin) | `D11`, `D12`, `D13` | GND (Safe) | LM741 Pin 2 (-Vin) |
| CD74HC4067 | **U6** | Inverting Input Attenuator | `A2 (D56)`, `A3 (D57)`, `D16` | GND (Safe) | Voltage Divider Matrix |
| CD74HC4067 | **U7** | Non-Inverting Generator (+Vin) | `D18`, `D19`, `A0 (D54)` | GND (Safe) | LM741 Pin 3 (+Vin) |
| CD74HC4067 | **U8** | Non-Inverting Attenuator | `A1 (D55)`, `D22`, `D23` | GND (Safe) | Voltage Divider Matrix |
| CD74HC4067 | **U2** | Output Attenuation & Taps | `D24`, `D25`, `D26` | GND (Safe) | ADS1115 AIN0 Tap |
| CD74HC4067 | **U10** | Feedback Routing Topology | `D27`, `D28`, `D29` | GND (Safe) | Inverting/Non-inv/GND |
| CD74HC4067 | **U9** | Feedback Resistor Ladder ($R_f$) | `D30`, `D31`, `D32` | GND (Safe) | Feedback Resistance |
| ADS1115 | **U5** | 16-Bit I2C ADC (Address `0x48`) | `D20 (SDA)`, `D21 (SCL)` | — | Analog Telemetry |

### Resistor Ladder Attenuation Network
| Tap Index | Level B (U6, -Vin) | Level A (U8, +Vin) | Feedback (U9, $R_f$) | Output Tap (U2) |
|:---:|:---:|:---:|:---:|:---:|
| **$C_0$** | $100\text{ k}\Omega$ | $100\text{ k}\Omega$ | $100\text{ k}\Omega$ | $100\text{ k}\Omega$ |
| **$C_1$** | $330\text{ k}\Omega$ | $330\text{ k}\Omega$ | $330\text{ k}\Omega$ | $330\text{ k}\Omega$ |
| **$C_2$** | $1.0\text{ M}\Omega$ | $1.0\text{ M}\Omega$ | $1.0\text{ M}\Omega$ | $1.0\text{ M}\Omega$ |
| **$C_3$** | $220\text{ k}\Omega$ | $220\text{ k}\Omega$ | $220\text{ k}\Omega$ | $220\text{ k}\Omega$ |
| **$C_4$** | $3.3\text{ k}\Omega$ | $3.3\text{ k}\Omega$ | $3.3\text{ k}\Omega$ | $3.3\text{ k}\Omega$ |
| **$C_5$** | $470\text{ k}\Omega$ | $470\text{ k}\Omega$ | $470\text{ k}\Omega$ | $470\text{ k}\Omega$ |
| **$C_6$** | $10\text{ k}\Omega$ | $10\text{ k}\Omega$ | $10\text{ k}\Omega$ | $10\text{ k}\Omega$ |
| **$C_7$** | **$0\,\Omega$ (Direct)** | **$0\,\Omega$ (Direct)** | **$0\,\Omega$ (Direct)** | $1.0\text{ k}\Omega$ |

- **Ground Leg Resistors:** $R_{17}$ (Inverting bus), $R_{25}$ (Non-inverting bus), and $R_1$ (Output measurement bus) are precision $10.0\text{ k}\Omega \pm 1\%$.
- **Protection Clamping:** BZX79-C4V7 $4.7\text{ V}$ Zener diodes clamp ADC inputs against $\pm 15\text{ V}$ op-amp rail excursions.

### Critical Hardware Safety Interlocks
1. **Floating $S_3$ Hardware Lockout:** The physical PCB left pin $S_3$ unrouted on multiplexers. The firmware enforces 3-bit addressing ($S_0..S_2$), forcing bits $3..15$ to be electrically unreachable.
2. **Open-Loop AIN3 Suppression:** In open-loop and comparator modes, the feedback loop is physically severed. Sampling ADC channel AIN3 is hard-blocked to eliminate destructive high-voltage coupling.
3. **Hardware Watchdog:** The firmware enters `SAFE_STATE` if no heartbeat or command is received within $5.0\text{ s}$.
4. **$80\,\mu\text{s}$ Settling Delay ($7\tau$):** Every multiplexer switching event pauses execution for $\ge 80\,\mu\text{s}$ ($7\tau$) before triggering ADC acquisition to eliminate dynamic switching charge injection errors.

---

## 5. Supported Circuit Topologies

| Topology | U10 Route | U9 $R_f$ | LM741 Nodal Equation | Expected Gain |
|:---|:---:|:---:|:---|:---:|
| **`SAFE_STATE`** | Disconnect | High-Z | All inputs grounded, feedback opened | $0\text{ V}$ |
| **`INVERTING`** | 1 (-Vin) | Tap $0..7$ | $V_{out} = -V_{in} \cdot \frac{R_f + R_{on}}{R_{in} + R_{on}}$ | Negative Linear |
| **`NON_INVERTING`** | 1 (-Vin) | Tap $0..7$ | $V_{out} = V_{in} \cdot \left(1 + \frac{R_f + R_{on}}{R_g + R_{on}}\right)$ | Positive $\ge 1$ |
| **`FOLLOWER`** | 1 (-Vin) | 7 ($0\,\Omega$) | $V_{out} = V_{in}$ | $+1.000\text{ V/V}$ |
| **`OPEN_LOOP`** | 0 (NC) | High-Z | $V_{out} = \text{clamp}(A_{OL} \cdot (V_+ - V_-), \pm 13.5\text{ V})$ | Rail Saturation |
| **`COMPARATOR`** | 0 (NC) | High-Z | Binary decision: High ($+13.5\text{ V}$) or Low ($-13.5\text{ V}$) | Digital Switching |
| **`SCHMITT_INV`** | 2 (+Vin) | Tap $0..7$ | Positive feedback with upper/lower trip points ($V_{UTP}, V_{LTP}$) | Hysteresis Loop |
| **`PRECISION_RECT`**| 3 (Diode) | Tap $0..7$ | Half-wave rectification with internal diode drop compensation | $V_{out} \ge 0\text{ V}$ |
| **`MANUAL`** | Custom | Custom | Direct low-level multiplexer channel routing | Diagnostic |

---

## 6. JSON-RPC Telemetry & Protocol Specification

Commands and telemetry are framed in newline-delimited JSON RPC at 115200 baud:

### Standard Command Format
```json
{"cmd": "set_mode", "mode": "inverting"}
{"cmd": "start_sweep", "start_v": 0.0, "stop_v": 4.0, "step_v": 0.1}
{"cmd": "test_gain", "gain": 10.0}
{"cmd": "safe"}
{"cmd": "ping"}
```

### Telemetry Stream Format
```json
{"event": "frame", "vout": 2.485, "ain0": 1.242, "ain1": 0.250, "ain2": 0.001, "ain3": 1.242, "flags": 0}
{"event": "sweep_pt", "vin": 0.500, "vout": -5.012, "pred": -4.998, "sat": 0}
{"status": "ok", "actual": 9.994, "error_pct": 0.06, "lvl": 0, "fb": 2, "sat": false}
```

---

## 7. Comprehensive Documentation Index

For complete academic project documentation, schematics, and derivations, consult the files in `docs/`:
- [docs/PROJECT_REPORT.md](docs/PROJECT_REPORT.md) — Exhaustive university project report covering theoretical derivations, full errata matrix (E1..E15), settling physics, and verification results.
- [docs/CIRCUIT_ANALYSIS.md](docs/CIRCUIT_ANALYSIS.md) — Comprehensive KCL nodal analysis, resistor divider equations, and ADC quantization error budget.
- [docs/HARDWARE_ERRATA.md](docs/HARDWARE_ERRATA.md) — Engineering errata audit, root-cause analyses, and firmware safety interlocks.
- [docs/PROTOCOL.md](docs/PROTOCOL.md) — Detailed JSON-RPC command structure, streaming formats, and error codes.
- [docs/BRINGUP.md](docs/BRINGUP.md) — Step-by-step hardware bringup procedure with baseline multimeter test points.
- [docs/ASSUMPTIONS.md](docs/ASSUMPTIONS.md) — Mathematical assumptions, component tolerances, and boundary conditions.

---

## License
MIT License. Developed for Academic Analog Integrated Circuit Characterization & Vector Testing.
