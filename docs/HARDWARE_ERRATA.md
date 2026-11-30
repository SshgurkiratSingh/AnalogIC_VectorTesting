# Hardware Errata and Design Anomalies: Op-Amp Characterization Bench

**Document Version:** 1.0.0  
**Status:** Phase 0 Milestone Deliverable  
**Source of Truth:** KiCad Schematic Project `OpAmpVectorTesting`  
**Date:** 2026-11-30  

---

## 1. Errata Summary Table

| ID | Issue Description | Severity | Netlist Confirmation | Why It Matters | Hardware Remediation | Firmware Mitigation |
| :---: | :--- | :---: | :---: | :--- | :--- | :--- |
| **E1** | Address pin S3 (pin 13) floating on all 7 multiplexers | **CRITICAL** | **CONFIRMED [F]** | CMOS floating input causes erratic channel switching to $I_8 \dots I_{15}$. | Solder jumper tying pin 13 to GND on all 7 muxes. | Assume $S_3=0$; block all codes $\ge 8$. |
| **E2** | Op-amp output $V_{out}$ ($\pm13\text{ V}$) connected directly to 5V mux COMs (U2, U9) | **CRITICAL** | **CONFIRMED [F]** | Exceeds mux absolute ratings ($-0.5\text{ V} \dots 5.5\text{ V}$); turns on ESD diodes, risks latch-up and destruction. | Add fixed resistive divider or current-limiting series resistor before mux COM. | Compute worst-case output; reject unsafe modes in `safety.cpp`. |
| **E3** | ADS1115 is single-ended; D1 clamps negative $V_{out}$ at $\approx -0.7\text{ V}$ | **HIGH** | **CONFIRMED [F]** | Negative $V_{out}$ violates ADS1115 $-0.3\text{ V}$ rating and cannot be converted. | Level-shift measurement node to mid-rail ($+2.5\text{ V}$) or use bipolar ADC. | Report flag `negative_unmeasurable`; never return a fabricated value. |
| **E4** | ADS1115 address pin ADDR (pin 1) left floating | **HIGH** | **CONFIRMED [F]** | I2C address is indeterminate and can fluctuate between `0x48` and `0x4B`. | Tie ADDR pin 1 directly to GND (`0x48`). | Auto-scan addresses `0x48 \dots 0x4B` at boot; report detected address. |
| **E5** | Series diodes D2 and D3 in generator signal paths | **MEDIUM** | **CONFIRMED [F]** | Causes $0.2\text{ V} \dots 0.4\text{ V}$ forward drop and half-wave rectifies AC inputs. | Document limitation; record forward drop in calibration EEPROM. | Model $V_{in} = \max(0, V_{src} - V_f)$; reject negative input requests. |
| **E6** | No external pull-up resistors on I2C bus (SDA/SCL) | **HIGH** | **CONFIRMED [F]** | Bus rise-times marginal at $400\text{ kHz}$; prone to I2C lockups with internal pullups. | Add dual $4.7\text{ k}\Omega$ pull-up resistors to $+5\text{ V}$. | Enable ATmega2560 internal pull-ups as weak fallback; fall back to $100\text{ kHz}$ if needed. |
| **E7** | Mega TX3 is $5\text{ V}$ logic into $3.3\text{ V}$ ESP32 RX line | **HIGH** | **CONFIRMED [F]** | Overvoltage on ESP32 GPIO causes gate-oxide breakdown and degradation. | Add $2:3$ resistor divider ($1\text{ k}\Omega / 2\text{ k}\Omega$) or level shifter on TX3. | Bridge and Mega pinouts strictly defined in `pins.h`. |
| **E8** | Node `VoutAtten1` (ADS1115 AIN3) has no divider or clamp | **CRITICAL** | **CONFIRMED [F]** | In open-loop / NC feedback, AIN3 receives up to $\pm13\text{ V}$ directly from U9 tap. | Add series resistor + clamp diode on AIN3, or pull-down resistor. | **Firmware Interlock:** Strictly forbid sampling AIN3 in open-loop / NC state. |
| **E9** | Mega D17 has no hardware PWM; D10 is 8-bit Timer 2 | **MEDIUM** | **CONFIRMED [F]** | Low DAC resolution ($19.5\text{ mV}$ steps) and lack of PWM on Channel A. | Move both custom signals to Timer 5 pins D44/D45 (16-bit PWM). | Provide `NO_PWM_ON_PIN` error until pin migration approved. |
| **E10**| Schematic typos and naming errors | **LOW** | **CONFIRMED [F]** | Sheet named `untitled.kicad_sch`, `InertingLayout`, `IntermediateVOl3`. | Rename sheet to `InvertingLayout.kicad_sch` and clean up net labels in KiCad. | Map files and typos explicitly in firmware comments and docs. |
| **E11**| Mux Pin 12 (GND) unconnected on U6, U8, U2, U9, U10 | **CRITICAL** | **CONFIRMED [F]** | 5 out of 7 multiplexers lack a ground power connection in schematic! | Add ground net connections to Pin 12 on U6, U8, U2, U9, U10. | Verify physical board continuity between pin 12 and ground before power-up. |
| **E12**| Inter-sheet connectivity missing in KiCad project | **CRITICAL** | **CONFIRMED [F]** | Sub-sheets use local labels (`label`); nets do not connect across sheets. | Replace local labels with hierarchical labels or global labels in KiCad. | Hardware bring-up checklist mandates verifying sheet jumpers. |
| **E13**| Stray unrouted multiplexer symbol U3 in `untitled.kicad_sch` | **LOW** | **CONFIRMED [F]** | Ghost component left over at coordinate (64.77, 55.88). | Delete symbol U3 and its stray `Vout` label from schematic. | Ignore U3 in firmware; do not allocate GPIO pins for it. |
| **E14**| Intermediate voltage dividers and external connectors missing | **HIGH** | **CONFIRMED [F]** | Labels `IntermediateVOl1/3` and `CustomInputExternal` float in mid-air. | Add schematic circuitry for the $3.3\text{ V}$ and $2.5\text{ V}$ divider chains and headers. | Set divider voltages to `null` in `hardware.json`; block dependent modes. |
| **E15**| LM741 offset-null pins 1 and 5 unconnected | **LOW** | **CONFIRMED [F]** | Cannot zero out $V_{os}$ ($1 \dots 5\text{ mV}$) in hardware. | Add $10\text{ k}\Omega$ trim potentiometer between pins 1 and 5 to $-15\text{ V}$. | Measure and compensate $V_{os}$ in software calibration routine. |

---

## 2. In-Depth Technical Analysis of Critical Errata

### E1: Floating Address Line S3 (Pin 13) on All Multiplexers
- **Schematic Inspection:** Every CD74HC4067 symbol (U2, U4, U6, U7, U8, U9, U10) has a blue `no_connect` cross flag placed directly on package pin 13 ($S_3$).
- **Failure Mechanism:** The CD74HC4067 is fabricated in high-speed silicon-gate CMOS. Floating CMOS inputs exhibit infinite DC input impedance and easily accumulate electrostatic charges or couple capacitively to adjacent switching traces. When the voltage on pin 13 drifts past the logic switching threshold ($\approx 2.5\text{ V}$), the internal multiplexer decoder randomly addresses channels $8 \dots 15$. Because channels $8 \dots 15$ are either unrouted or no-connect, the selected path will open-circuit or inject severe crosstalk.
- **Hardware Remedy:** Solder a wire jumper from pin 13 to pin 12 (GND) on all 7 ICs.
- **Firmware Strategy:** The firmware strictly generates 3-bit control words ($S_0, S_1, S_2$) and will reject any configuration requesting channel indices $> 7$.

---

### E2: High-Voltage Exposure on Multiplexer Inputs (U2, U9)
- **Schematic Inspection:** LM741 output pin 6 ($V_{out}$) connects directly to pin 1 (COM) of U2 (output measurement) and pin 1 (COM) of U9 (feedback resistor network).
- **Failure Mechanism:** The LM741 is powered by $\pm15\text{ V}$ rails. In saturation or during transients, $V_{out}$ swings to $\pm13.5\text{ V}$. The CD74HC4067 operates from $V_{CC} = 5.0\text{ V}$ and $\text{GND} = 0.0\text{ V}$. The absolute maximum rating on any input/output pin is $-0.5\text{ V}$ to $V_{CC} + 0.5\text{ V}$ ($+5.5\text{ V}$). When $V_{out} > +5.5\text{ V}$, the upper internal ESD diode conducts; when $V_{out} < -0.5\text{ V}$, the lower internal ESD diode conducts.
- **Risk:** The LM741 can deliver up to $25\text{ mA}$ of short-circuit current. Driving $25\text{ mA}$ through the internal ESD structures will trigger parasitic CMOS SCR latch-up, destroying the multiplexer and pulling down the $+5\text{ V}$ digital supply rail.
- **Firmware Mitigation:** In `safety.cpp`, the firmware implements an interlock table that calculates predicted $V_{out}$ using the ideal nodal model before switching any relay or multiplexer. Configurations that predict saturation beyond safe limits will be refused with `UNSAFE_COMBO`.

---

### E8: Unclamped High Voltage on ADS1115 AIN3 via Node `VoutAtten1`
- **Schematic Inspection:** Node `VoutAtten1` connects the output bus of U9 directly to ADS1115 Pin 7 (AIN3) and U10 Pin 1 (COM). Unlike U2 (which has a $10\text{ k}\Omega$ ground-leg resistor and Zener D1), node `VoutAtten1` has **neither a ground leg nor a clamping diode**.
- **Failure Mechanism:** When U10 is configured in Channel 0 (NC state, open-loop), no current flows into the op-amp inputs. If U9 selects any tap, node `VoutAtten1` charges directly to $V_{out}$ through the selected tap resistance. If U9 selects Tap 7 ($0\,\Omega$ direct short), AIN3 is shorted directly to the op-amp output ($V_{out} \approx \pm13\text{ V}$) through only the $\approx 70\,\Omega$ on-resistance of U9!
- **Consequence:** Destructive overvoltage on the MSOP-10 ADS1115 ADC.
- **Firmware Rule:** **AIN3 must NEVER be sampled when U10 is in channel 0 (NC), nor in any mode where the feedback loop is open or positive feedback is saturated.** The firmware ADC scan sequencer dynamically skips AIN3 unless closed-loop negative feedback is active and verified.

---

### E11: Missing Ground Power Connection (Pin 12) on Multiplexers U6, U8, U2, U9, U10
- **Schematic Inspection:** In `untitled.kicad_sch`, `NonInvertingLayout.kicad_sch`, and `OutputPinLayout.kicad_sch`, symbol pin 12 (labeled `"12 GND"`) on U6, U8, U2, U9, and U10 is left unconnected in mid-air. Only pin 15 ($\bar{E}$) has a ground symbol attached.
- **Consequence:** If a PCB is fabricated directly from this netlist, five multiplexers will have no connection to power ground. The ICs would attempt to ground themselves parasitically through input clamping diodes, causing severe signal distortion, thermal runaway, or complete failure to switch.
- **Remediation:** During bring-up, inspect the PCB layout and verify continuity between pin 12 of all 7 multiplexers and system ground. If unrouted, manual bodge wires must be soldered.

---

### E12: Missing Inter-Sheet Connectivity in KiCad Hierarchy
- **Schematic Inspection:** In all four sub-sheets, net connections across sheets (`+Vin`, `-Vin`, `Vout`, `VolGenAtt1`, `VolGenAtt2`, `VoutAtten1`) are placed as local labels (`(label ...)`). The root sheet `OpAmpVectorTesting.kicad_sch` contains four sheet boxes with no sheet pins.
- **Consequence:** In KiCad 6/7/8, local labels do not cross hierarchical sheet boundaries. Therefore, the KiCad ERC and netlist generator treat each sheet as an isolated circuit. Specifically:
  - Op-amp output $V_{out}$ on Sheet 3 does not electrically connect to U2 and U9 on Sheet 5.
  - Attenuated generator outputs `VolGenAtt1` (Sheet 4) and `VolGenAtt2` (Sheet 2) do not connect to op-amp inputs `+Vin` and `-Vin` on Sheet 3 or to ADC inputs AIN1 and AIN2 on Sheet 5.
- **Remediation:** For board fabrication, convert all inter-sheet local labels to Global Labels (`(global_label ...)`) or Hierarchical Pins. For bench firmware bring-up, document the exact physical jumper requirements.
