# Engineering Assumptions Log: Op-Amp Characterization Bench

**Document Version:** 1.0.0  
**Phase:** Phase 0 (Discovery & Circuit Analysis)  
**Date:** 2026-11-30  

In accordance with Rule 6 of the Working Agreement, this document records all assumptions made during analysis and implementation. Every assumption must be verified against physical hardware and approved by the owner before passing through phase gates.

---

## 1. Architectural & Hierarchy Assumptions

- **A1 (Sheet Identification):** The schematic file `untitled.kicad_sch` (referenced as `InertingLayout` on root page 1) is assumed to represent Generator Channel B (Inverting Side, $-V_{in}$).
- **A2 (Generator Allocation):** Generator Channel A (`NonInvertingLayout.kicad_sch`, output `VolGenAtt1`) is assumed to feed the non-inverting op-amp input ($+V_{in}$, LM741 Pin 3). Generator Channel B (`untitled.kicad_sch`, output `VolGenAtt2`) is assumed to feed the inverting op-amp input ($-V_{in}$, LM741 Pin 2).
- **A3 (Inter-Sheet Net Jumpers):** In the KiCad schematic files, local labels `(label ...)` are used for `+Vin`, `-Vin`, `Vout`, `VolGenAtt1`, `VolGenAtt2`, and `VoutAtten1`, which in KiCad prevents electrical connection across hierarchical sheets. It is assumed that physical hardware incorporates external jumpers, breadboard wiring, or PCB copper connecting:
  - `VolGenAtt1` $\longleftrightarrow$ `+Vin` $\longleftrightarrow$ LM741 Pin 3
  - `VolGenAtt2` $\longleftrightarrow$ `-Vin` $\longleftrightarrow$ LM741 Pin 2
  - `Vout` $\longleftrightarrow$ LM741 Pin 6 $\longleftrightarrow$ U2 COM $\longleftrightarrow$ U9 COM
- **A4 (Page 5 Multiplexer Roles):** The handwritten annotations "L", "M", "R" on page 5 correspond to:
  - **L (Left):** U2 (Output Measurement Multiplexer, COM = $V_{out}$)
  - **M (Middle):** U10 (Feedback Route Multiplexer, COM = `VoutAtten1`)
  - **R (Right):** U9 (Feedback Resistor Multiplexer, COM = $V_{out}$)
- **A5 (Stray Symbol U3):** Symbol U3 (CD74HC4067M at coordinate 64.77, 55.88 in `untitled.kicad_sch`) is assumed to be an abandoned schematic artifact and is excluded from firmware pin allocation and control.

---

## 2. Electrical & Silicon Assumptions

- **A6 (Floating S3 Address Line):** All seven CD74HC4067 multiplexers have address pin $S_3$ (pin 13) marked as no-connect (`[F]`). It is assumed that hardware will tie pin 13 to GND, but firmware assumes 3-bit addressing ($S_0, S_1, S_2$) and strictly forbids selecting channel codes $\ge 8$.
- **A7 (Multiplexer Ground Pins):** Symbol pin 12 (GND) is drawn unconnected on multiplexers U6, U8, U2, U9, and U10 in the KiCad schematic (`[F]`). It is assumed that physical hardware provides a continuous ground plane or bodge jumpers to pin 12 of all seven multiplexers.
- **A8 (Diode Polarities):**
  - D2 and D3 are oriented with Anode on Source Mux COM and Cathode on Level Mux COM (`[F]`), blocking all negative voltages and half-wave rectifying AC.
  - D4 is oriented with Anode on U10 Channel 3 and Cathode on $-V_{in}$ (`[F]`).
  - D5 is oriented with Anode on U10 Channel 4 and Cathode on $+V_{in}$ (`[F]`).
  - D1 is a Zener diode with Cathode on the AIN0 measurement node and Anode on GND (`[F]`).
- **A9 (Negative Output Measurement Infeasibility):** Because the ADS1115 is single-ended (cannot measure voltages below GND) and D1 clamps negative voltages at $\approx -0.7\text{ V}$ (which additionally violates the ADS1115 $-0.3\text{ V}$ absolute maximum rating), negative op-amp output is assumed completely unmeasurable on the current revision of hardware. Firmware will flag `negative_unmeasurable` and refuse to output estimated or fabricated numbers.
- **A10 (ADS1115 AIN3 Overvoltage Hazard):** Node `VoutAtten1` has no ground leg resistor and no clamping diode. When U10 is in Channel 0 (NC), AIN3 connects directly to $V_{out}$ through U9. It is assumed that sampling AIN3 in open-loop or non-inverting saturation modes will destroy the ADC. Firmware will enforce a hard interlock skipping AIN3 in unsafe states.

---

## 3. Microcontroller Pinout & Peripheral Assumptions

- **A11 (Arduino Mega Pin Configuration):** The pin mapping defined in Section 4 is assumed to be the active configuration:
  - U4: D11, D12, D13
  - U6: D53, D52, D16
  - U7: D18, D19, D54 (A0)
  - U8: D55 (A1), D22, D23
  - U2: D24, D25, D26
  - U10: D27, D28, D29
  - U9: D30, D31, D32
  - I2C: D20 (SDA), D21 (SCL)
  - Serial3: D14 (TX3), D15 (RX3)
  - Custom Signal B: D10 (Timer 2, 8-bit PWM)
  - Custom Signal A: D17 (Digital GPIO only; no hardware PWM)
- **A12 (UART Availability):** Utilizing D16..D19 for GPIO disables hardware Serial1 and Serial2 on the Mega 2560.
- **A13 (SPI Availability):** Utilizing D52 and D53 for U6 control disables SPI peripheral hardware on the Mega 2560.
- **A14 (Component Unknowns as Null):** In accordance with Rule 2, all unverified resistor values (R2..R9, R10..R16, R18..R24, R26..R32), diode part numbers/drops, Zener voltages, and divider ratios are assumed unknown and set to `null` in `config/hardware.json`. Firmware will refuse to execute any mode that depends on a `null` value.

---

## 4. Phase 1 Confirmed Architecture Decisions

- **A15 (SPI Pin Prohibition Confirmed):** Per owner instruction ("no use of spi pins"), Mega hardware SPI pins D50 (MISO), D51 (MOSI), D52 (SCK), and D53 (SS) are strictly forbidden from multiplexer GPIO control. Multiplexer U6 select lines are routed to:
  - U6 S0: Pin 56 (Analog Pin A2)
  - U6 S1: Pin 57 (Analog Pin A3)
  - U6 S2: Pin 16 (Digital Pin D16)
  Validated via `static_assert(no_spi_pins_used())` in `pins.h`.
- **A16 (Resistor Ladder Confirmation):** Resistor ladder values C0 through C7 are confirmed by owner:
  - C0: $100\text{ k}\Omega$
  - C1: $330\text{ k}\Omega$
  - C2: $1\text{ M}\Omega$
  - C3: $220\text{ k}\Omega$
  - C4: $3.3\text{ k}\Omega$
  - C5: $470\text{ k}\Omega$
  - C6: $10\text{ k}\Omega$
  - C7: $1\text{ k}\Omega$
  (On multiplexers U6, U8, and U9, channel 7 connects directly via copper PCB trace, representing $0\,\Omega$).
- **A17 (Custom Signal PWM Allocation):** Per owner direction, Custom Signal A remains on D17 (digital-only GPIO, returning `NO_PWM_ON_PIN` error on DAC/PWM calls); Custom Signal B remains on D10 (Timer 2, 8-bit PWM).
- **A18 (Negative Vout Policy):** Owner confirmed that negative $V_{out}$ is unmeasurable with single-ended ADS1115 and D1 clamp; firmware reports `negative_unmeasurable` flag without outputting fabricated values.
- **A19 (AIN3 Electrical Protection):** Owner approved firmware interlock rule: ADS1115 AIN3 (`VoutAtten1`) is strictly skipped and not converted whenever U10 is in channel 0 (NC) or open loop.


---

## 5. Phase 2 to 5 Confirmed Engineering & Firmware Decisions

- **A20 (Watchdog Heartbeat Timing):** The safety watchdog enforces a strict $5000\text{ ms}$ timeout. Host UI and ESP32 bridge maintain a $1000\text{ ms}$ ($1\text{ Hz}$) `{"cmd":"ping"}` heartbeat. If no communication is received within 5 seconds, firmware unconditionally drops all multiplexers to the isolated safe state.
- **A21 (ADS1115 Auto-Detect Range):** Firmware scans I2C bus addresses `0x48` through `0x4B` at boot. If missing or unresponsive, firmware latches `ERR_ADS_MISSING` and disables high-voltage op-amp operations.
- **A22 (EEPROM Calibration Integrity):** Non-volatile calibration record employs an IEEE 802.3 CRC32 checksum with magic word `0x41475931`. Corrupted or uninitialized EEPROM automatically reverts to nominal defaults without crashing.
- **A23 (Zero-Allocation JSON-RPC Protocol):** All serial and WebSocket commands are parsed using a zero-dynamic-allocation micro-JSON parser, ensuring zero heap fragmentation across long-duration bench sessions on the 8 KB RAM ATmega2560.
- **A24 (ESP32 Bridge Relaying):** The ESP32 bridge operates as a transparent bidirectional serial-to-WebSocket relay on port 80 (`/ws`) at 115200 baud, serving the single-file UI from LittleFS with SoftAP `OpAmp-Bench-Kit`.
- **A25 (Single-File Web UI & In-Browser Simulation):** The web UI is completely self-contained in a single HTML file with zero external CDN dependencies, embedding an in-browser mathematical solver (`?mock=1`) that accurately computes nodal voltages and saturation characteristics when disconnected from physical hardware.
