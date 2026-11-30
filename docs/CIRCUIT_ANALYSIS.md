# Circuit Analysis: Analog IC Op-Amp Characterization Bench

**Document Version:** 1.0.0  
**Status:** Phase 0 Milestone Report  
**KiCad Project:** `OpAmpVectorTesting` (`opamp-characterization-bench/OpAmpVectorTesting/`)  
**Date:** 2026-11-30  

---

## 1. Executive Summary & Schematic Sheet Map

The Analog IC Op-Amp Characterization Bench is an automated test system designed to configure, exercise, and characterize an **LM741** operational amplifier in several canonical linear and non-linear operational topologies:
1. Open-Loop Stage
2. Voltage Comparator
3. Inverting Amplifier
4. Non-Inverting Amplifier
5. Voltage Follower (Buffer)
6. Schmitt Trigger (Inverting with Hysteresis)
7. Manual Routing Mode (Diagnostics with Safety Limits)

The KiCad project (`OpAmpVectorTesting.kicad_sch`) is structured as a hierarchical schematic containing four sub-sheets:

| Sheet Name (KiCad) | File on Disk | PDF Page | Primary Function | Active Integrated Circuits | Input / Output Nets |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Root Sheet** | `OpAmpVectorTesting.kicad_sch` | 1 | Hierarchy Container | None | Empty hierarchical sheet blocks |
| **InertingLayout** *(sic)* | `untitled.kicad_sch` | 2 | Generator Channel B (Inverting Side, $-V_{in}$) | U4 (Source B), U6 (Level B), U3 (stray unused symbol) | Inputs: Sources 0..7; Output: `VolGenAtt2` |
| **OpampPinMap** | `OpampPinMap.kicad_sch` | 3 | Core DUT (Device Under Test) | U1 (LM741 DIP-8) | $+V_{in}$, $-V_{in}$, $V_{out}$, $+15\text{ V}$, $-15\text{ V}$ |
| **NonInvertingLayout** | `NonInvertingLayout.kicad_sch` | 4 | Generator Channel A (Non-Inverting Side, $+V_{in}$) | U7 (Source A), U8 (Level A) | Inputs: Sources 0..7; Output: `VolGenAtt1` |
| **OutputPinLayout** | `OutputPinLayout.kicad_sch` | 5 | Output Measurement, Routing & ADC | U2 (Out Meas), U9 (Feedback Res), U10 (Feedback Route), U5 (ADS1115) | Inputs: $V_{out}$, `VolGenAtt1`, `VolGenAtt2`; Outputs: `VoutAtten1`, AIN0..3 |

---

## 2. Integrated Circuit & Component Mapping

### 2.1 LM741 Operational Amplifier (U1, DIP-8)

- **Power Rails:**
  - Pin 7 ($V+$): Tied to $+15\text{ V}$ global rail (`#PWR01`).
  - Pin 4 ($V-$): Tied to $-15\text{ V}$ global rail (`#PWR02`).
- **Inputs & Outputs:**
  - Pin 3 ($+$ Non-inverting input): Net `+Vin`.
  - Pin 2 ($-$ Inverting input): Net `-Vin`.
  - Pin 6 (Output): Net `Vout`.
- **Offset Null:**
  - Pins 1 and 5 are unconnected in the schematic (`[F]`). Input offset voltage $V_{os}$ typically ranges from $1\text{ mV}$ to $5\text{ mV}$ (up to $6\text{ mV}$ max).
- **Physical Output Saturation Limits:**
  - With $\pm15\text{ V}$ supplies, the LM741 typical output swing into a $10\text{ k}\Omega$ load is approximately $\pm12.5\text{ V}$ to $\pm13.5\text{ V}$. For modeling purposes, $V_{sat}^+ \approx +12.5\text{ V}$ and $V_{sat}^- \approx -12.5\text{ V}$ (exact values parameterized in `config/hardware.json`).
  - Output short-circuit current is internally limited to $\approx 25\text{ mA}$.
  - Slew rate is $\approx 0.5\text{ V}/\mu\text{s}$, and Gain-Bandwidth Product (GBW) is $1.0\text{ MHz}$.

---

### 2.2 CD74HC4067 16-Channel Analog Multiplexers (U2, U4, U6, U7, U8, U9, U10)

The bench employs seven active CD74HC4067 multiplexers (plus one abandoned symbol U3 in `untitled.kicad_sch`).

#### Package & Pinout Reference (SOIC-24W)
- **Signal Common (COM):** Pin 1
- **Digital Address Lines:** $S_0$ = Pin 10 (LSB), $S_1$ = Pin 11, $S_2$ = Pin 14, $S_3$ = Pin 13 (MSB)
- **Active-Low Enable ($\bar{E}$):** Pin 15
- **Power Pins:** $V_{CC}$ = Pin 24 ($+5\text{ V}$), $\text{GND}$ = Pin 12
- **Channel Inputs ($I_0 \dots I_{15}$):**
  - Lower 8 channels ($S_3=0$): $I_0$=Pin 9, $I_1$=Pin 8, $I_2$=Pin 7, $I_3$=Pin 6, $I_4$=Pin 5, $I_5$=Pin 4, $I_6$=Pin 3, $I_7$=Pin 2.
  - Upper 8 channels ($S_3=1$): $I_8$=Pin 23, $I_9$=Pin 22, $I_{10}$=Pin 21, $I_{11}$=Pin 20, $I_{12}$=Pin 19, $I_{13}$=Pin 18, $I_{14}$=Pin 17, $I_{15}$=Pin 16.

#### Electrical Limits & Operating Regime
- Powered strictly from $+5\text{ V}$ ($V_{CC} = 5.0\text{ V}$, $\text{GND} = 0.0\text{ V}$).
- Absolute maximum analog input range: $-0.5\text{ V}$ to $V_{CC} + 0.5\text{ V}$ ($+5.5\text{ V}$).
- Any applied voltage exceeding $V_{CC} + 0.5\text{ V}$ or below $-0.5\text{ V}$ forward-biases the internal ESD protection clamping diodes.
- Typical on-resistance ($R_{on}$): $\approx 70\,\Omega$ to $100\,\Omega$ at $V_{CC} = 4.5\text{ V}$.

#### Multiplexer Hardware Configuration Matrix
| Mux ID | Ref Des | Role | COM Connection | $\bar{E}$ (Pin 15) | S3 (Pin 13) | VCC (Pin 24) | GND (Pin 12) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **SRC_B** | **U4** | Source Selector B | Diode D2 Anode | GND (`#PWR013`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR05`) | GND (`#PWR012`) |
| **LVL_B** | **U6** | Level Attenuator B | Diode D2 Cathode | GND (`#PWR016`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR017`) | **UNCONNECTED in sch!** |
| **SRC_A** | **U7** | Source Selector A | Diode D3 Anode | GND (`#PWR023`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR022`) | GND (`#PWR021`) |
| **LVL_A** | **U8** | Level Attenuator A | Diode D3 Cathode | GND (`#PWR023`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR020`) | **UNCONNECTED in sch!** |
| **OUT_MEAS** | **U2** | Output Measurement Atten | $V_{out}$ (LM741 Pin 6) | GND (`#PWR09`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR03`) | **UNCONNECTED in sch!** |
| **FB_ROUTE** | **U10** | Feedback Routing Mux | `VoutAtten1` (U9 bus) | GND (`#PWR030`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR029`) | **UNCONNECTED in sch!** |
| **FB_RES** | **U9** | Feedback Resistor Tap | $V_{out}$ (LM741 Pin 6) | GND (`#PWR027`) | NC Flag (`[F]`) | $+5\text{ V}$ (`#PWR028`) | **UNCONNECTED in sch!** |

---

### 2.3 Detailed Mux Channel Connectivity

#### Source Multiplexers (U4 and U7)
Both source multiplexers are wired identically:

| Code ($S_2 S_1 S_0$) | Package Pin | Net Label / Connection | Description | Signal Characteristics |
| :---: | :---: | :--- | :--- | :--- |
| **0** (000) | 9 | `CustomInputExternal` | External bench terminal | Unbuffered external DC/AC input |
| **1** (001) | 8 | `IntentionallyNC` | No Connect | Safe isolation state |
| **2** (010) | 7 | `ArduinoCustomSignal` | Microcontroller DAC/PWM | Mega D17 (A) / D10 (B) filtered DC |
| **3** (011) | 6 | `+5V` | Internal $+5\text{ V}$ Logic Rail | Fixed $+5.00\text{ V}$ reference |
| **4** (100) | 5 | `GND` | System Ground ($0\text{ V}$) | Reference ground leg |
| **5** (101) | 4 | `FunctionGenerator` | External Signal Generator | External bench function generator |
| **6** (110) | 3 | `IntermediateVOl1` | Intermediate Voltage 1 | Voltage divider tap (see Sec 4) |
| **7** (111) | 2 | `IntermediateVOl3` | Intermediate Voltage 2 | Voltage divider tap (see Sec 4) |

#### Level Attenuator Multiplexers (U6 and U8)
- **Input:** Common pin COM connects to the cathode of series diode D2 (U6) or D3 (U8).
- **Taps:**
  - Taps $0 \dots 6$ connect through series resistors to a shared node (`VolGenAtt2` for U6, `VolGenAtt1` for U8).
  - Tap 7 connects **directly** to the shared node ($0\,\Omega$ trace).
  - Ground pull-down resistor: $10\text{ k}\Omega$ (R17 on U6, R25 on U8, 0805 SMD).

| Code | Package Pin | Level B Resistor (U6) | Level A Resistor (U8) | Footprint | Schematic Value | Status |
| :---: | :---: | :--- | :--- | :--- | :--- | :--- |
| **0** | 9 | R10 | R18 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **1** | 8 | R11 | R19 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **2** | 7 | R12 | R20 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **3** | 6 | R13 | R21 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **4** | 5 | R14 | R22 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **5** | 4 | R15 | R23 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **6** | 3 | R16 | R24 | 0402 SMD | `"R"` | `null` (`TODO(owner)`) |
| **7** | 2 | Direct ($0\,\Omega$) | Direct ($0\,\Omega$) | PCB Trace | Direct wire | $0\,\Omega$ |
| **GND Leg** | — | R17 ($10\text{ k}\Omega$) | R25 ($10\text{ k}\Omega$) | 0805 SMD | `"10K"` | $10,000\,\Omega$ |

#### Output Measurement Multiplexer (U2)
- **Input:** COM (Pin 1) connects directly to op-amp output $V_{out}$ (LM741 Pin 6).
- **Taps:** All 8 channels ($0 \dots 7$) connect through series resistors R2..R9 into a common measurement bus.
- **Divider & Protection:** The common measurement bus connects to:
  - Resistor R1 ($10\text{ k}\Omega$, 0805) to GND.
  - Diode D1 (`D_Zener`, 0805): Cathode on measurement bus, Anode on GND.
  - ADS1115 Pin 4 (AIN0).

| Channel | Pin | Series Resistor | Schematic Value | Footprint | Divider Ratio $k_{out} = \frac{10\text{k}}{R_{tap} + 10\text{k}}$ |
| :---: | :---: | :--- | :--- | :--- | :--- |
| **0** | 9 | R2 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **1** | 8 | R3 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **2** | 7 | R4 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **3** | 6 | R5 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **4** | 5 | R6 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **5** | 4 | R7 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **6** | 3 | R8 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **7** | 2 | R9 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |

#### Feedback Resistor Multiplexer (U9)
- **Input:** COM (Pin 1) connects directly to op-amp output $V_{out}$ (LM741 Pin 6).
- **Taps:** Channels $0 \dots 6$ connect through series resistors R26..R32 into bus `VoutAtten1`. Channel 7 is a direct connection ($0\,\Omega$).
- **Node `VoutAtten1`:** Connects directly to ADS1115 Pin 7 (AIN3) and U10 Pin 1 (COM).
- **CRITICAL FINDING:** There is **NO ground-leg resistor** and **NO clamping diode** on node `VoutAtten1`.

| Channel | Pin | Feedback Resistor $R_f$ | Schematic Value | Footprint | Nominal Value |
| :---: | :---: | :--- | :--- | :--- | :--- |
| **0** | 9 | R26 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **1** | 8 | R27 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **2** | 7 | R28 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **3** | 6 | R29 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **4** | 5 | R30 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **5** | 4 | R31 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **6** | 3 | R32 | `"R"` | 0402 SMD | `null` (`TODO(owner)`) |
| **7** | 2 | Direct ($0\,\Omega$) | Direct ($0\,\Omega$) | PCB Trace | $0\,\Omega$ |

#### Feedback Route Multiplexer (U10)
- **Input:** COM (Pin 1) connects to `VoutAtten1` (output of U9 feedback resistor network).
- **Channel Routing Matrix:**

| Code | Pin | Target Net | Intervening Component | Circuit Function |
| :---: | :---: | :--- | :--- | :--- |
| **0** | 9 | `NC` (No Connect flag) | Open circuit | **Open Loop / Comparator** (No feedback) |
| **1** | 8 | `-Vin` (Inverting Node) | Direct wire | **Negative Feedback** (Inverting, Non-Inverting, Follower) |
| **2** | 7 | `+Vin` (Non-Inverting Node)| Direct wire | **Positive Feedback** (Schmitt Trigger with hysteresis) |
| **3** | 6 | `-Vin` (Inverting Node) | Diode D4 (Anode on U10.6, Cathode on `-Vin`) | **Precision Half-Wave Rectifier / Peak Detector** |
| **4** | 5 | `+Vin` (Non-Inverting Node)| Diode D5 (Anode on U10.5, Cathode on `+Vin`) | **Unidirectional Positive Feedback** |
| **5** | 4 | Unconnected (Floating) | None | Unused (firmware interlock blocks selection) |
| **6** | 3 | Unconnected (Floating) | None | Unused (firmware interlock blocks selection) |
| **7** | 2 | Unconnected (Floating) | None | Unused (firmware interlock blocks selection) |
| **8..15**| 16..23 | Unconnected (Floating) | None | Unused (firmware interlock blocks selection) |

---

### 2.4 ADS1115 16-Bit ADC (U5, MSOP-10)

- **Power:** Pin 8 ($V_{DD}$) = $+5\text{ V}$, Pin 3 ($\text{GND}$) = $0\text{ V}$.
- **I2C Interface:** Pin 9 (SDA), Pin 10 (SCL). Pin 1 (ADDR) is floating in schematic (`[F]`, Errata E4).
- **Single-Ended Input Allocation:**

| ADC Channel | Package Pin | Connected Net | Conditioning Network | Full-Scale Safety Range |
| :---: | :---: | :--- | :--- | :--- |
| **AIN0** | 4 | Scaled $V_{out}$ | Divider $R_{tap}/R_1$ ($10\text{ k}\Omega$) + Zener D1 clamp | $0\text{ V}$ to $5.0\text{ V}$ (negative unmeasurable) |
| **AIN1** | 5 | `VolGenAtt1` ($+V_{in}$) | U8 bus with R25 ($10\text{ k}\Omega$) to GND | $0\text{ V}$ to $5.0\text{ V}$ |
| **AIN2** | 6 | `VolGenAtt2` ($-V_{in}$) | U6 bus with R17 ($10\text{ k}\Omega$) to GND | $0\text{ V}$ to $5.0\text{ V}$ |
| **AIN3** | 7 | `VoutAtten1` | Direct U9 tap bus; **UNPROTECTED** | **$0\text{ V}$ to $5.0\text{ V}$ (MUST NOT read in NC)** |

- **ADC Conversion Dynamics:**
  - Programmable Data Rates: $8, 16, 32, 64, 128, 250, 475, 860\text{ SPS}$.
  - At nominal $128\text{ SPS}$, conversion period $T_{conv} \approx 7.81\text{ ms}$.
  - Round-robin scan of 4 channels: $4 \times 7.81\text{ ms} + 4 \times 1.0\text{ ms (settle)} \approx 35.2\text{ ms}$ ($\approx 28.4\text{ Hz}$ frame rate).

---

## 3. Signal Flow & General Nodal Circuit Model

```
Source A [U7] -> Diode D3 -> Level A [U8: Rn_A] --+--> Node +Vin (LM741 Pin 3) <---+
                                                  |                               |
                                             Rg_A = 10k                      U10 Ch 2 (+Vin)
                                                  |                               |
                                                 GND                              |
                                                                             VoutAtten1 [AIN3]
                                                                                  |
Source B [U4] -> Diode D2 -> Level B [U6: Rn_B] --+--> Node -Vin (LM741 Pin 2) <--+
                                                  |                               |
                                             Rg_B = 10k                      U10 Ch 1 (-Vin)
                                                  |
                                                 GND

LM741 Pin 6 (Vout) ----+------------------------+
                       |                        |
                   U2 [COM]                 U9 [COM]
                       |                        |
                 R_tap (R2..R9)           R_tap (R26..R32)
                       |                        |
                 AIN0 Bus [AIN0]            VoutAtten1 Bus
                 +-- R1 = 10k -> GND
                 +-- D1 Zener -> GND
```

### 3.1 Generalized Nodal Model Formulation

Let:
- $V_{sA}, V_{sB}$: Open-circuit voltages at selected source channels of U7 and U4.
- $V_{D3}, V_{D2}$: Forward voltage drops of diodes D3 and D2 ($\approx 0.3\text{ V}$).
- Effective post-diode voltages:
  $$V_{in,A} = \max(0,\, V_{sA} - V_{D3})$$
  $$V_{in,B} = \max(0,\, V_{sB} - V_{D2})$$
- $R_{nA}, R_{nB}$: Selected series resistor tap on U8 and U6 (plus mux $R_{on}$).
  Conductance to source: $G_{sA} = \frac{1}{R_{nA}}$, $G_{sB} = \frac{1}{R_{nB}}$.
- Ground conductances: $G_{0A} = \frac{1}{R_{25}} = \frac{1}{10\text{ k}\Omega}$, $G_{0B} = \frac{1}{R_{17}} = \frac{1}{10\text{ k}\Omega}$.
- Feedback conductance (selected by U9): $G_f = \frac{1}{R_f}$ (where $R_f$ is selected U9 tap resistance plus U9 $R_{on}$).

---

### 3.2 Operational Modes & Ideal Transfer Functions

#### 1. Open-Loop Stage (`OPEN_LOOP`)
- **U10 Feedback Route:** Channel 0 (NC, $G_f = 0$ on both inputs).
- **Node Voltages:**
  $$V_+ = \frac{G_{sA} \cdot V_{in,A}}{G_{sA} + G_{0A}} = V_{in,A} \cdot \frac{10\text{ k}\Omega}{R_{nA} + 10\text{ k}\Omega}$$
  $$V_- = \frac{G_{sB} \cdot V_{in,B}}{G_{sB} + G_{0B}} = V_{in,B} \cdot \frac{10\text{ k}\Omega}{R_{nB} + 10\text{ k}\Omega}$$
- **Output:**
  $$V_{out} = \begin{cases} +V_{sat} & \text{if } V_+ > V_- \\ -V_{sat} & \text{if } V_+ < V_- \end{cases}$$
  Linear regime exists only for $|V_+ - V_-| \le \frac{V_{sat}}{A_{ol}} \approx \frac{12.5\text{ V}}{200,000} \approx 62.5\,\mu\text{V}$ (physically uncontrollable open-loop).

#### 2. Voltage Comparator (`COMPARATOR`)
- Identical to `OPEN_LOOP` with one input tied to a reference (Intermediate Voltage or Custom Signal) and the second connected to the test signal.
- With $V_- = V_{ref}$:
  $$V_{out} = \begin{cases} +V_{sat} & \text{if } V_+ > V_{ref} \\ -V_{sat} & \text{if } V_+ < V_{ref} \end{cases}$$

#### 3. Inverting Amplifier (`INVERTING`)
- **Source A (U7):** Channel 4 (`GND`) $\implies V_+ = 0\text{ V}$.
- **Source B (U4):** Input signal $V_{in,B}$.
- **Feedback Route (U10):** Channel 1 ($-Vin$).
- **Nodal Equation at $-Vin$:**
  $$G_{sB}(V_{in,B} - V_-) + G_f(V_{out} - V_-) = G_{0B} V_-$$
- Under negative feedback with high open-loop gain ($A_{ol} \to \infty$), the op-amp enforces virtual ground:
  $$V_- = V_+ = 0\text{ V}$$
  Substituting $V_- = 0\text{ V}$:
  $$G_{sB} V_{in,B} + G_f V_{out} = 0 \implies V_{out} = -\frac{G_{sB}}{G_f} V_{in,B} = -\left(\frac{R_f}{R_{nB}}\right) V_{in,B}$$
  *Notice that the $10\text{ k}\Omega$ ground leg $R_{17}$ carries zero current at virtual ground and drops completely out of the ideal gain equation!*
- **Saturation Check:**
  $$V_{out,\text{clamped}} = \max\left(-V_{sat},\, \min\left(+V_{sat},\, -\frac{R_f}{R_{nB}} V_{in,B}\right)\right)$$
  *(Note: Since $V_{in,B} \ge 0$, ideal $V_{out} \le 0\text{ V}$, which saturates negative or remains unmeasurable until Errata E3 is resolved).*

#### 4. Non-Inverting Amplifier (`NON_INVERTING`)
- **Source A (U7):** Input signal $V_{in,A}$.
- **Source B (U4):** Channel 4 (`GND`) $\implies V_{sB} = 0\text{ V}$.
- **Feedback Route (U10):** Channel 1 ($-Vin$).
- **Non-Inverting Node Voltage:**
  $$V_+ = V_{in,A} \cdot \left(\frac{10\text{ k}\Omega}{R_{nA} + 10\text{ k}\Omega}\right)$$
- **Inverting Node Ground Leg Resistance:**
  At node $-Vin$, Source B is grounded, placing $R_{nB}$ in parallel with ground leg $R_{17}$ ($10\text{ k}\Omega$):
  $$R_{in,-} = R_{nB} \parallel 10\text{ k}\Omega = \frac{R_{nB} \cdot 10\text{ k}\Omega}{R_{nB} + 10\text{ k}\Omega}$$
- **Transfer Function:**
  $$V_{out} = V_+ \cdot \left(1 + \frac{R_f}{R_{in,-}}\right) = \left[V_{in,A} \cdot \left(\frac{10\text{ k}\Omega}{R_{nA} + 10\text{ k}\Omega}\right)\right] \cdot \left[1 + \frac{R_f}{R_{nB} \parallel 10\text{ k}\Omega}\right]$$
  If Tap 7 ($0\,\Omega$) is selected on U8 ($R_{nA} = 0\,\Omega$), then $V_+ = V_{in,A}$ and:
  $$V_{out} = V_{in,A} \cdot \left(1 + \frac{R_f}{R_{nB} \parallel 10\text{ k}\Omega}\right)$$

#### 5. Voltage Follower / Buffer (`FOLLOWER`)
- **Source A (U7):** Input signal $V_{in,A}$, Level A tap 7 ($0\,\Omega$) $\implies V_+ = V_{in,A}$.
- **Source B (U4):** Code 1 (`IntentionallyNC`) or Code 4 (`GND`).
- **Feedback Resistor (U9):** Tap 7 ($0\,\Omega$ direct short) $\implies R_f = 0\,\Omega$.
- **Feedback Route (U10):** Channel 1 ($-Vin$).
- **Transfer Function:**
  $$V_{out} = V_+ = V_{in,A}$$
  $$V_- = V_+ = V_{in,A}$$

#### 6. Inverting Schmitt Trigger (`SCHMITT_INV`)
- **Source A (U7):** Reference voltage $V_{ref}$ (via Intermediate divider or Custom Signal).
- **Source B (U4):** Input signal $V_{in,B}$ applied to inverting input $-Vin$.
- **Feedback Route (U10):** Channel 2 ($+Vin$, positive feedback via $R_f$).
- **Non-Inverting Node Potential ($V_+$):**
  $$V_+ = \frac{G_{sA} V_{ref} + G_f V_{out}}{G_{sA} + G_{0A} + G_f}$$
  Where $G_{sA} = 1/R_{nA}$, $G_{0A} = 1/10\text{ k}\Omega$, $G_f = 1/R_f$.
- **Switching Thresholds:**
  - Upper Trigger Point ($V_{UTP}$, when $V_{out} = +V_{sat}$):
    $$V_{UTP} = \frac{\frac{V_{ref}}{R_{nA}} + \frac{+V_{sat}}{R_f}}{\frac{1}{R_{nA}} + \frac{1}{10\text{ k}\Omega} + \frac{1}{R_f}}$$
  - Lower Trigger Point ($V_{LTP}$, when $V_{out} = -V_{sat}$):
    $$V_{LTP} = \frac{\frac{V_{ref}}{R_{nA}} + \frac{-V_{sat}}{R_f}}{\frac{1}{R_{nA}} + \frac{1}{10\text{ k}\Omega} + \frac{1}{R_f}}$$
  - Hysteresis Width:
    $$V_H = V_{UTP} - V_{LTP} = \frac{\frac{2 \cdot V_{sat}}{R_f}}{\frac{1}{R_{nA}} + \frac{1}{10\text{ k}\Omega} + \frac{1}{R_f}}$$

---

## 4. Voltage Dividers & Internal References

The source multiplexers U4 and U7 feature channel selections labelled `IntermediateVOl1` (Pin 3, Code 6) and `IntermediateVOl3` (Pin 2, Code 7).

### Schematic Discovery vs Pin Notes
- In the KiCad schematics (`untitled.kicad_sch` and `NonInvertingLayout.kicad_sch`):
  - Pin 3 (Code 6) is connected to a local label `IntermediateVOl1`.
  - Pin 2 (Code 7) is connected to a local label `IntermediateVOl3`.
  - **There are NO resistor divider symbols or voltage references drawn in KiCad.** The labels terminate in mid-air.
- In the user's brief notes:
  - *"Intermediate voltage 1: pin 2, 3.3 V divider"*
  - *"Intermediate voltage 2: pin 3, 2.5 V divider"*
- **Contradiction Identified:** The pin notes invert the pin numbers relative to the schematic labels (pin 2 vs pin 3) and cite $3.3\text{ V}$ and $2.5\text{ V}$.
- **Resolution:** Until physical verification is confirmed by the owner, both divider values are recorded as `null` in `config/hardware.json`.

---

## 5. Diodes & Clamping Analysis

### Diodes D2 and D3 (Input Path)
- **Part:** Annotated as `"Low DropOut"` in schematic text; symbol value is generic `"D"`.
- **Polarity:** Anode connects to Source Mux COM; Cathode connects to Level Mux COM.
- **Circuit Impact:**
  - Prevents negative input voltages from reaching Level Mux or op-amp input nodes.
  - Imposes a temperature- and current-dependent forward drop $V_f \approx 0.25\text{ V} \dots 0.40\text{ V}$.
  - Any AC signal from `FunctionGenerator` undergoes half-wave rectification.

### Diodes D4 and D5 (Feedback Path)
- **Part:** Generic `"D"` in 0402/SOD footprint.
- **Polarity:**
  - D4: Anode on U10 Pin 6 (Channel 3); Cathode on net `-Vin`.
  - D5: Anode on U10 Pin 5 (Channel 4); Cathode on net `+Vin`.
- **Circuit Impact:**
  - Channel 3 enables half-wave rectified negative feedback (precision rectifier / logarithmic clamp).
  - Channel 4 provides unidirectional positive feedback.

### Zener Diode D1 (Output Measurement Clamp)
- **Part:** Generic `"D_Zener"` in 0805 SMD footprint.
- **Polarity:** Cathode on AIN0 measurement bus; Anode on GND.
- **Circuit Impact:**
  - Reverse breakdown clamps positive overvoltage spikes at $V_Z$ (intended for $4.7\text{ V}$ or $5.1\text{ V}$).
  - Forward bias clamps negative voltages at $\approx -0.7\text{ V}$.
  - **Critical Erratum:** ADS1115 absolute maximum input is $-0.3\text{ V}$. Clamping at $-0.7\text{ V}$ violates the ADC rating and fails to provide readable negative output.

---

## 6. Summary of Unknowns for Phase 0 Gate

As required by Rule 2, all component values missing from the KiCad schematic are tracked as `null` with `TODO(owner)`:
1. Resistor values for level attenuator taps: R10..R16 (U6) and R18..R24 (U8).
2. Resistor values for feedback resistor taps: R26..R32 (U9).
3. Resistor values for output measurement taps: R2..R9 (U2).
4. Zener diode D1 breakdown voltage $V_Z$ and forward drop $V_f$.
5. Low-dropout Schottky diode D2, D3 forward drops $V_f$.
6. Feedback diode D4, D5 part numbers and forward drops.
7. Exact divider resistances and output voltages for `IntermediateVOl1` and `IntermediateVOl3`.
8. Physical op-amp saturation limits under bench load ($V_{sat}^+, V_{sat}^-$).
