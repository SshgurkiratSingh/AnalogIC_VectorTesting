# AnalogIC VectorTesting & LM741 Characterization Bench: Serial & WebSocket Protocol Specification

**Document Version:** 2.0.0  
**Transport Layer:** Serial UART (115200 Baud, 8-N-1) / WebSocket (`/ws` over Wi-Fi AP)  
**Message Format:** Newline-delimited JSON (JSON Lines, `\n`)  
**Line Length Limit:** Maximum 256 bytes per line  

---

## 1. Overview & Transport Independence

The communication protocol operates uniformly across all transport media:
1. **Host WebSerial API:** Direct USB CDC connection to Arduino Mega 2560 (`Serial0` on `/dev/ttyACM0` or `COMx`).
2. **ESP32 Wi-Fi Bridge:** WebSocket stream served at `ws://192.168.4.1/ws` relayed bidirectionally to Arduino Mega `Serial3` (TX3 D14, RX3 D15).
3. **Mock Simulation Mode:** In-browser pure JavaScript execution mimicking this exact protocol specification.

All commands sent to the Mega receive a single synchronous JSON response. Asynchronous telemetry events (`frame`, `sweep_pt`, `fault`) are interleaved over the same channel without disrupting command-response sequencing.

---

## 2. Command Reference

### 2.1 `hello`
Requests hardware identification, firmware version, ADS1115 I2C address, and safe-state status.

- **Request:**
  ```json
  {"cmd":"hello"}
  ```
- **Response:**
  ```json
  {"status":"ok","firmware":"2.0.0-mega","proto":1,"ads_addr":72,"safe":true}
  ```

---

### 2.2 `get_status`
Queries current operating mode, active multiplexer channel selections, ADC input node voltages, reconstructed op-amp $V_{out}$, and fault status.

- **Request:**
  ```json
  {"cmd":"get_status"}
  ```
- **Response (Negative Feedback - AIN3 Safe):**
  ```json
  {"status":"ok","mode":"INVERTING","safe":false,"fault":null,"codes":{"sA":4,"lA":7,"sB":2,"lB":6,"om":0,"fr":1,"frs":0},"v":{"a0":0.245,"a1":0.000,"a2":0.002,"a3":0.002,"vo":2.45}}
  ```
- **Response (Open Loop - AIN3 Suppressed for Safety):**
  ```json
  {"status":"ok","mode":"OPEN_LOOP","safe":false,"fault":null,"codes":{"sA":6,"lA":7,"sB":7,"lB":7,"om":0,"fr":0,"frs":0},"v":{"a0":1.250,"a1":3.300,"a2":2.500,"a3":null,"vo":12.50}}
  ```

---

### 2.3 `set_mode`
Safely configures the op-amp circuit topology. The firmware automatically transitions through the safe state (opening feedback paths and disconnecting inputs) before applying new multiplexer codes to prevent transient spikes.

- **Request:**
  ```json
  {"cmd":"set_mode","mode":"inverting"}
  ```
- **Supported Modes:** `open_loop`, `comparator`, `inverting`, `non_inverting`, `follower`, `schmitt_inv`, `precision_rectifier`, `manual`.
- **Response:**
  ```json
  {"status":"ok","mode":"INVERTING","safe":false}
  ```

---

### 2.4 `set_source`
Selects signal source generator tap and attenuation level resistor for Channel A (+Vin) or Channel B (-Vin).

- **Request:**
  ```json
  {"cmd":"set_source","channel":"A","source":2,"level":6}
  ```
  - `channel`: `"A"` (Non-inverting generator U7/U8) or `"B"` (Inverting generator U4/U6).
  - `source`: Channel code 0..7 (0: Custom Ext, 1: NC, 2: MCU Signal, 3: +5V, 4: GND, 5: FuncGen, 6: Inter1 3.3V, 7: Inter2 2.5V).
  - `level`: Resistor tap code 0..7 ($C_0: 100\text{k}, C_1: 330\text{k}, C_2: 1\text{M}, C_3: 220\text{k}, C_4: 3.3\text{k}, C_5: 470\text{k}, C_6: 10\text{k}, C_7: 0\Omega$).
- **Response:**
  ```json
  {"status":"ok","channel":"A","source":2,"level":6}
  ```

---

### 2.5 `set_tap` (Manual Override)
Directly sets an individual multiplexer address (0..7). Subject to runtime hardware safety validation; attempts to select floating $S_3 \ge 8$ or hazardous combinations are rejected.

- **Request:**
  ```json
  {"cmd":"set_tap","mux":"U6","channel":4}
  ```
  - `mux`: `"U4"` (srcB), `"U6"` (lvlB), `"U7"` (srcA), `"U8"` (lvlA), `"U2"` (outMeas), `"U10"` (fbRoute), `"U9"` (fbRes).
- **Response:**
  ```json
  {"status":"ok","mux":"U6","channel":4}
  ```

---

### 2.6 `set_gain`
Performs an automated resistor tap search over $(R_{in}, R_f)$ to achieve the closest possible gain to the requested target, and applies the taps to the multiplexers.

- **Request:**
  ```json
  {"cmd":"set_gain","gain":10.0}
  ```
- **Response:**
  ```json
  {"status":"ok","target":10.00,"actual":10.00,"error_pct":0.0,"lvl":6,"fb":0,"sat":false}
  ```
  - If requested gain causes predicted saturation based on current $V_{in}$, `sat` returns `true`.

---

### 2.7 `set_custom`
Controls the microcontroller programmable test signals Custom A (pin D17) and Custom B (pin D10).

- **Request (Custom B PWM):**
  ```json
  {"cmd":"set_custom","pin":"B","mode":"pwm","value":128}
  ```
- **Request (Custom A Digital):**
  ```json
  {"cmd":"set_custom","pin":"A","mode":"digital","value":1}
  ```
- **Response:**
  ```json
  {"status":"ok","pin":"B","mode":"pwm","val":128}
  ```
- **Error (Attempting PWM on Digital-Only Pin A):**
  ```json
  {"status":"error","code":"NO_PWM_ON_PIN","msg":"Custom A (D17) does not support PWM (digital only)"}
  ```

---

### 2.8 `set_ads`
Configures ADS1115 full-scale range (PGA) and conversion data rate (SPS).

- **Request:**
  ```json
  {"cmd":"set_ads","pga":"6.144V","sps":128}
  ```
- **Response:**
  ```json
  {"status":"ok","pga":"configured","sps":128}
  ```

---

### 2.9 `stream`
Enables or disables continuous real-time telemetry streaming at a specified rate (1 to 20 Hz).

- **Request:**
  ```json
  {"cmd":"stream","enabled":true,"rate_hz":10}
  ```
- **Response:**
  ```json
  {"status":"ok","streaming":true,"rate_hz":10}
  ```

---

### 2.10 `sweep`
Executes an automated DC transfer characterization sweep across attenuation level taps. Emits `sweep_pt` events for each step.

- **Request:**
  ```json
  {"cmd":"sweep","start_lvl":0,"end_lvl":7,"step_ms":50}
  ```
- **Response:**
  ```json
  {"status":"ok","points":8}
  ```

---

### 2.11 `safe`
Commands immediate hardware shutdown to the unpowered/isolated safe state.

- **Request:**
  ```json
  {"cmd":"safe"}
  ```
- **Response:**
  ```json
  {"status":"ok","safe":true}
  ```

---

### 2.12 `calib`
Reads, commits, or resets ADC gain and offset calibration constants in non-volatile EEPROM.

- **Request (Read):**
  ```json
  {"cmd":"calib","action":"read"}
  ```
- **Response:**
  ```json
  {"status":"ok","valid":true,"g0":1.0000,"g1":1.0000,"g2":1.0000,"g3":1.0000,"o0":0.0000,"o1":0.0000,"o2":0.0000,"o3":0.0000}
  ```

---

### 2.13 `ping`
Heartbeat signal to reset the 5.0-second safety watchdog timer.

- **Request:**
  ```json
  {"cmd":"ping"}
  ```
- **Response:**
  ```json
  {"status":"ok","pong":true}
  ```

---

## 3. Asynchronous Events

### 3.1 `frame`
Periodic telemetry frame containing timestamp, ADC channel voltages, calculated $V_{out}$, and bitmask status flags.

```json
{"event":"frame","ts":14250,"ain0":0.245,"ain1":0.000,"ain2":0.002,"ain3":0.002,"vout":2.45,"flags":0}
```
*Status Bitmask Flags (`flags`):*
- Bit 0 (`0x01`): Output Saturated ($\pm V_{sat}$)
- Bit 1 (`0x02`): Negative $V_{out}$ unmeasurable by single-ended ADC
- Bit 2 (`0x04`): Clipped by Zener D1
- Bit 3 (`0x08`): AIN3 Suppressed for Electrical Safety
- Bit 4 (`0x10`): Virtual Ground Drift Fault
- Bit 5 (`0x20`): Hardware Fault Active

---

### 3.2 `sweep_pt`
Emitted at each step of a DC transfer sweep.

```json
{"event":"sweep_pt","step":4,"vin":0.468,"vout":4.68,"pred":4.68,"sat":false}
```

---

### 3.3 `fault`
Emitted when a safety violation or watchdog timeout occurs.

```json
{"event":"fault","code":"WATCHDOG","msg":"Safety watchdog timeout (no heartbeat)"}
```

---

## 4. Error Codes

| Error Code | Description | Corrective Action |
|---|---|---|
| `BAD_JSON` | Malformed JSON syntax or missing opening brace `{`. | Verify JSON formatting and escaping. |
| `UNKNOWN_CMD` | Command name not recognized in firmware dispatcher. | Verify `cmd` field spelling. |
| `BAD_PARAM` | Parameter out of range or missing required field. | Check channel indices (0..7), gain values, and pins. |
| `UNSAFE_COMBO` | Mux combination rejected by firmware safety validator. | Switch to a predefined standard mode or verify safe routing. |
| `NO_PWM_ON_PIN` | Attempted hardware PWM on pin D17 (Custom A). | Use digital mode for Pin A or use Pin B (D10) for PWM. |
| `WATCHDOG` | 5000 ms elapsed without receiving a `ping` or command. | Maintain a 1 Hz heartbeat in UI or client software. |
| `ADS_MISSING` | ADS1115 ADC failed I2C detection on 0x48..0x4B. | Verify I2C wiring (SDA D20, SCL D21) and ADS1115 power. |
| `NOT_CALIBRATED`| EEPROM calibration record failed CRC32 validation. | Run calibration procedure and execute `{"cmd":"calib","action":"save"}`. |
