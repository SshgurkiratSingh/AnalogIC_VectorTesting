# AnalogIC VectorTesting & LM741 Characterization Bench: Hardware Bring-Up Checklist

**Document Version:** 2.0.0  
**Target Hardware:** Texas Instruments LM741 Op-Amp, 7x CD74HC4067 Analog Muxes, ADS1115 16-Bit ADC, Arduino Mega 2560, ESP32 Bridge  
**Applicable Schematics:** `OpAmpVectorTesting.kicad_sch`, `OutputPinLayout.kicad_sch`, `untitled.kicad_sch`, `NonInvertingLayout.kicad_sch`, `OpampPinMap.kicad_sch`  

---

## Safety Warning & Mandatory Rules

> [!CAUTION]
> This characterization bench places $\pm 15\text{ V}$ bipolar op-amp power rails in close physical proximity to $5\text{ V}$ CMOS multiplexers (CD74HC4067) and the $5\text{ V}$ ADS1115 ADC. An accidental short or unmitigated transient exceeding $-0.5\text{ V}$ or $+5.5\text{ V}$ on any CMOS input will cause parasitic SCR latch-up and permanent component destruction.
> 
> **Never power up the $\pm 15\text{ V}$ analog supply until Steps 0, 1, and 2 are fully verified!**

---

## Phase 0: Cold Unpowered Board Inspection & DMM Continuity

Perform with all power supplies disconnected.

### Check 0.1: Multiplexer GND Verification (Errata E11)
- [ ] Measure resistance between **Pin 12 (GND)** of every CD74HC4067 (U4, U6, U7, U8, U2, U9, U10) and system ground (Arduino Mega GND pin).
  - **Expected:** $< 0.5\,\Omega$.
  - **Action if Open Circuit:** Solder a jumper wire connecting Pin 12 to the ground plane on affected multiplexers before applying power.

### Check 0.2: Multiplexer Floating S3 Input Grounding (Errata E1)
- [ ] Measure resistance between **Pin 13 (S3)** of all 7 multiplexers and GND.
  - **Expected:** $< 1\,\Omega$ (if hardware pull-down / GND jumper is installed) or open circuit.
  - **Action:** If floating, solder a $10\text{ k}\Omega$ pull-down resistor or direct wire from Pin 13 to Pin 12 (GND) on all 7 ICs to prevent CMOS input floating.

### Check 0.3: ADS1115 I2C Address Pin (Errata E4)
- [ ] Measure resistance between **Pin 1 (ADDR)** of U5 (ADS1115) and GND.
  - **Expected:** $< 1\,\Omega$ (configured for default address `0x48`).
  - **Action:** If open circuit, bridge Pin 1 to Pin 3 (GND).

### Check 0.4: Protection Diodes & Zener Clamp Orientation (Errata E5, E6)
- [ ] Check diode D1 (BZX79-C4V7 Zener):
  - Cathode (banded end) must connect to node `VoutAtten_scaled` (ADS1115 AIN0).
  - Anode must connect to GND.
  - DMM Diode Check: Forward voltage $\approx 0.65\text{ V}$ (anode to cathode); Reverse voltage = Over-range / Open (cathode to anode).
- [ ] Check Schottky diodes D2 and D3:
  - Anodes connect to source multiplexer COM (U4 pin 1, U7 pin 1).
  - Cathodes (banded end) connect to level multiplexer COM (U6 pin 1, U8 pin 1).
  - DMM Diode Check: Forward drop between $0.25\text{ V}$ and $0.35\text{ V}$.

### Check 0.5: Resistor Ladder Values Verification
Verify DC resistance with DMM between level multiplexer pins and the common bus:
- [ ] Channel 0 ($C_0$): $100\text{ k}\Omega \pm 1\%$
- [ ] Channel 1 ($C_1$): $330\text{ k}\Omega \pm 1\%$
- [ ] Channel 2 ($C_2$): $1.0\text{ M}\Omega \pm 1\%$
- [ ] Channel 3 ($C_3$): $220\text{ k}\Omega \pm 1\%$
- [ ] Channel 4 ($C_4$): $3.3\text{ k}\Omega \pm 1\%$
- [ ] Channel 5 ($C_5$): $470\text{ k}\Omega \pm 1\%$
- [ ] Channel 6 ($C_6$): $10\text{ k}\Omega \pm 1\%$
- [ ] Channel 7 ($C_7$): $0\,\Omega$ ($< 0.2\,\Omega$ direct copper trace on U6, U8, U9; $1.0\text{ k}\Omega$ on U2)
- [ ] Ground leg resistors R17 (Channel B), R25 (Channel A), R1 (Output Meas): $10.0\text{ k}\Omega \pm 1\%$.

---

## Phase 1: Digital Power-On & Microcontroller Interface

Disconnect op-amp power ($\pm 15\text{ V}$ supply OFF). Connect Arduino Mega USB cable to PC.

### Step 1.1: Digital Supply Rails
- [ ] Measure voltage on CD74HC4067 Pin 24 ($V_{CC}$): Expect $+4.90\text{ V}$ to $+5.10\text{ V}$.
- [ ] Measure voltage on ADS1115 Pin 8 ($V_{DD}$): Expect $+4.90\text{ V}$ to $+5.10\text{ V}$.

### Step 1.2: Microcontroller Safe-State Assertion
- [ ] Flash the Mega firmware:
  ```bash
  pio run -e mega -t upload
  ```
- [ ] Open serial terminal at 115200 baud (`pio device monitor` or WebSerial GUI).
- [ ] Verify startup response:
  ```json
  {"status":"ok","firmware":"2.0.0-mega","proto":1,"ads_addr":72,"safe":true}
  ```
- [ ] Verify that multiplexer U10 Pin 1 (COM) is connected to Channel 0 (NC, Pin 9), confirming feedback is isolated.

### Step 1.3: I2C Bus Detection
- [ ] Run command `{"cmd":"hello"}` and inspect `"ads_addr"`.
  - **Pass Criteria:** Address returns `72` (`0x48`).
  - **Troubleshooting:** If `"ads_addr": 0`, verify SDA (D20) and SCL (D21) pull-up resistors and continuity to ADS1115 pins 9 and 10.

---

## Phase 2: Signal Generator Calibration

Still with op-amp $\pm 15\text{ V}$ OFF.

### Step 2.1: Intermediate Voltage Divider Channels
- [ ] Test Channel A Intermediate 1 (3.3V divider):
  - Send: `{"cmd":"set_source","channel":"A","source":6,"level":7}`
  - Measure voltage at node `VolGenAtt1` (ADS1115 AIN1): Expect $\approx 3.00\text{ V}$ ($3.3\text{ V} - 0.30\text{ V}$ diode drop).
  - Verify with command `{"cmd":"get_status"}`: `v.a1` reports $2.95\text{ V}$ to $3.05\text{ V}$.
- [ ] Test Channel A Intermediate 2 (2.5V divider):
  - Send: `{"cmd":"set_source","channel":"A","source":7,"level":7}`
  - Verify `v.a1` reports $2.15\text{ V}$ to $2.25\text{ V}$ ($2.5\text{ V} - 0.30\text{ V}$ drop).
- [ ] Test Channel B Ground Baseline:
  - Send: `{"cmd":"set_source","channel":"B","source":4,"level":7}`
  - Verify `v.a2` reports $0.000\text{ V} \pm 0.005\text{ V}$.

### Step 2.2: Custom Signal Verification
- [ ] Test Custom A (Pin D17 Digital):
  - Send: `{"cmd":"set_custom","pin":"A","mode":"digital","value":1}` -> D17 goes to $+5\text{ V}$.
  - Send: `{"cmd":"set_custom","pin":"A","mode":"digital","value":0}` -> D17 goes to $0\text{ V}$.
  - Send: `{"cmd":"set_custom","pin":"A","mode":"pwm","value":128}` -> Must return error `NO_PWM_ON_PIN`.
- [ ] Test Custom B (Pin D10 PWM):
  - Send: `{"cmd":"set_custom","pin":"B","mode":"pwm","value":128}`
  - Measure D10 on oscilloscope: 490 Hz square wave, 50% duty cycle, filtered DC average $\approx 2.50\text{ V}$.

---

## Phase 3: Op-Amp Power Bring-Up & Safe-State Verification

> [!IMPORTANT]
> Set current limits on bench power supply: $+15\text{ V}$ limit $\le 50\text{ mA}$; $-15\text{ V}$ limit $\le 50\text{ mA}$.

### Step 3.1: Power Supply Activation
- [ ] Power on $\pm 15\text{ V}$ supply.
- [ ] Observe supply current: LM741 quiescent current should be between $1.5\text{ mA}$ and $3.0\text{ mA}$.
- [ ] Measure Pin 7 of LM741: $+14.9\text{ V}$ to $+15.1\text{ V}$.
- [ ] Measure Pin 4 of LM741: $-14.9\text{ V}$ to $-15.1\text{ V}$.
- [ ] Touch the LM741 package: Should remain completely cool at room temperature.

### Step 3.2: Safe State Verification Under Power
- [ ] Send command `{"cmd":"safe"}`.
- [ ] Verify node voltages with DMM:
  - LM741 Pin 2 (-Vin): $\approx 0\text{ V}$.
  - LM741 Pin 3 (+Vin): $\approx 0\text{ V}$.
  - ADS1115 AIN0: $< 0.1\text{ V}$.
  - ADS1115 AIN3: $< 0.1\text{ V}$.

---

## Phase 4: Closed-Loop Amplifier Operational Verification

### Step 4.1: Voltage Follower Mode (Unity Gain)
- [ ] Configure Follower mode:
  ```json
  {"cmd":"set_mode","mode":"follower"}
  ```
- [ ] Set Channel A input to Intermediate 2 ($2.5\text{ V}$):
  ```json
  {"cmd":"set_source","channel":"A","source":7,"level":7}
  ```
- [ ] Measure LM741 Pin 6 (Vout) with DMM:
  - Input voltage at Pin 3 (+Vin): $\approx 2.20\text{ V}$ ($2.5\text{ V} - 0.30\text{ V}$ diode).
  - Output voltage at Pin 6 (Vout): $\approx 2.20\text{ V} \pm 2\text{ mV}$.
- [ ] Query telemetry:
  ```json
  {"cmd":"get_status"}
  ```
  - Verify `v.a1` $\approx 2.20\text{ V}$, `v.vo` $\approx 2.20\text{ V}$, `status` = `"ok"`.

### Step 4.2: Inverting Amplifier Mode (Gain = -10.0x)
- [ ] Configure Inverting mode with gain 10.0:
  ```json
  {"cmd":"set_mode","mode":"inverting"}
  {"cmd":"set_gain","gain":10.0}
  ```
- [ ] Apply small DC input via Custom B PWM (value = 25, $\approx 0.49\text{ V}$ raw, $\approx 0.19\text{ V}$ after diode):
  ```json
  {"cmd":"set_custom","pin":"B","mode":"pwm","value":25}
  ```
- [ ] Measure LM741 Pin 6 with DMM:
  - Output should be negative: $V_{out} = -10.0 \times 0.19\text{ V} \approx -1.90\text{ V}$.
- [ ] Verify Telemetry & Single-Ended ADC Safety:
  - ADS1115 AIN0 will clamp near $-0.7\text{ V}$ via Zener forward drop.
  - Telemetry `v.vo` reports `negative_unmeasurable` or clamped indicator, protecting user from erroneous positive readings.

### Step 4.3: Non-Inverting Amplifier Mode (Gain = +11.0x)
- [ ] Configure Non-Inverting mode:
  ```json
  {"cmd":"set_mode","mode":"non_inverting"}
  {"cmd":"set_gain","gain":11.0}
  ```
- [ ] Apply input voltage ($V_{in} \approx 0.50\text{ V}$):
  - Output should be positive: $V_{out} = 11.0 \times 0.50\text{ V} \approx +5.50\text{ V}$.
- [ ] Output Measurement Tap Verification:
  - Output divider ($100\text{ k}\Omega$ tap + $10\text{ k}\Omega$ to GND) scales $5.50\text{ V}$ down by factor of 11:
  - $V_{AIN0} = 5.50\text{ V} \times \frac{10\text{ k}\Omega}{100\text{ k}\Omega + 10\text{ k}\Omega} = 0.50\text{ V}$.
  - Firmware reconstructs $V_{out} = 0.50\text{ V} \times 11 = 5.50\text{ V}$.
  - Verify `v.vo` in `get_status` reports $5.50\text{ V} \pm 0.15\text{ V}$.

---

## Phase 5: ESP32 Wi-Fi & Web Interface Bring-Up

### Step 5.1: Flash ESP32 Bridge Firmware & Web UI
- [ ] Upload ESP32 firmware:
  ```bash
  cd bridge
  pio run -e esp32 -t upload
  pio run -e esp32 -t uploadfs
  ```
- [ ] Open serial monitor at 115200 baud. Verify output:
  ```text
  [ESP32] SoftAP SSID: OpAmp-Bench-Kit | IP: 192.168.4.1
  [ESP32] HTTP and WebSocket server running on port 80
  ```

### Step 5.2: Wireless Connection & Browser UI
- [ ] Connect host PC / laptop / tablet Wi-Fi to network:
  - **SSID:** `OpAmp-Bench-Kit`
  - **Password:** `analogic123`
- [ ] Open web browser (Chrome, Edge, Firefox) to `http://192.168.4.1`.
- [ ] Verify UI loads instantly with zero CDN dependencies:
  - Connection pill turns green: `ESP32 WS CONNECTED`.
  - Mode selector buttons light up.
  - Interactive SVG schematic displays live voltages.
  - Oscilloscope strip-chart streams at 10 Hz.
- [ ] Test mode switching: Click "Follower", "Inverting", "Non-Inverting" and observe schematic and oscilloscope updating in real time.
- [ ] Click "Run DC Sweep": Verify points plot smoothly along the theoretical curve on the sweep canvas.
- [ ] Click red "EMERGENCY SAFE" button: Verify bench immediately drops to safe state.

---

## Bring-Up Sign-Off Matrix

| Test Phase | Verification Item | Status | Verified By | Date |
|---|---|---|---|---|
| Phase 0 | Mux Pin 12 GND Continuity (E11) | [ ] PASS | | |
| Phase 0 | Mux Pin 13 S3 Grounding (E1) | [ ] PASS | | |
| Phase 0 | ADS1115 ADDR Pin 1 to GND (E4) | [ ] PASS | | |
| Phase 0 | D1 Zener & D2/D3 Diodes (E5, E6) | [ ] PASS | | |
| Phase 0 | Resistor Ladder Ratios ($C_0..C_7$) | [ ] PASS | | |
| Phase 1 | Digital 5V Rails & Boot Status | [ ] PASS | | |
| Phase 1 | I2C ADS1115 Auto-Detection (0x48)| [ ] PASS | | |
| Phase 2 | Intermediate Voltage Dividers | [ ] PASS | | |
| Phase 2 | Custom A & B Signal Pins | [ ] PASS | | |
| Phase 3 | $\pm 15\text{ V}$ Analog Supply Quiescent | [ ] PASS | | |
| Phase 3 | Safe-State Isolation Under Power | [ ] PASS | | |
| Phase 4 | Voltage Follower (Unity Gain) | [ ] PASS | | |
| Phase 4 | Inverting Mode & Clamp Check | [ ] PASS | | |
| Phase 4 | Non-Inverting Mode & Tap Search | [ ] PASS | | |
| Phase 5 | ESP32 Wi-Fi AP & LittleFS UI | [ ] PASS | | |
| Phase 5 | WebSocket Real-Time Telemetry | [ ] PASS | | |
