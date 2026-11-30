// ─── System Modes ────────────────────────────────────────────────────────────
export type SystemMode =
  | 'IDLE'
  | 'AUTO'
  | 'MANUAL'
  | 'SWEEP'
  | 'CALIBRATION'
  | 'CUSTOM_GAIN'
  | 'INVERTING'
  | 'NON_INVERTING'
  | 'FOLLOWER'
  | 'OPEN_LOOP'
  | 'COMPARATOR'
  | 'SCHMITT_INV'
  | 'PRECISION_RECTIFIER'
  | 'SAFE_STATE';

// ─── Commands (Host → MCU) ───────────────────────────────────────────────────
export interface CommandPacket {
  cmd:
    | 'SET_MODE'
    | 'MANUAL_ROUTE'
    | 'START_SWEEP'
    | 'READ_ADC'
    | 'TEST_GAIN'
    | 'CALIBRATE'
    | 'PING'
    | 'set_mode'
    | 'set_source'
    | 'set_tap'
    | 'set_gain'
    | 'set_custom'
    | 'set_ads'
    | 'stream'
    | 'sweep'
    | 'safe'
    | 'calib'
    | 'ping'
    | 'hello'
    | 'get_status';
  mode?: string;
  mux?: string;
  ch?: number;
  channel?: string;
  source?: number;
  level?: number;
  gain?: number;
  pin?: string;
  value?: number;
  pga?: string;
  sps?: number;
  enabled?: boolean;
  rate_hz?: number;
  start_lvl?: number;
  end_lvl?: number;
  step_ms?: number;
  input_mux_ch?: number;
  feedback_mux_ch?: number;
  start_v?: number;
  stop_v?: number;
  step_v?: number;
  params?: Record<string, number>;
  action?: 'read' | 'save' | 'reset';
}

// ─── Telemetry Frames (MCU → Host) ───────────────────────────────────────────
export interface TelemetryFrame {
  event: 'frame';
  ts: number;
  ain0: number;
  ain1: number;
  ain2: number;
  ain3: number | null;
  vout: number;
  flags: number;
}

export interface SweepPoint {
  vin: number;
  vout: number;
  pred?: number;
  sat?: boolean;
  gain?: number;       // computed: vout/vin
  timestamp?: number;  // ms since sweep start
}

export interface ExtractedParameters {
  vos_mv?: number;
  ib_na?: number;
  aol_db?: number;
  slew_rate_v_us?: number;
  cmrr_db?: number;
  psrr_db?: number;
  bandwidth_khz?: number;
}

// ─── Status Bitmask Flags ───────────────────────────────────────────────────
export const FRAME_FLAGS = {
  SATURATED: 1 << 0,
  NEG_UNMEASURABLE: 1 << 1,
  CLIPPED_BY_CLAMP: 1 << 2,
  AIN3_SUPPRESSED: 1 << 3,
  VIRTUAL_GND_FAIL: 1 << 4,
  FAULT_ACTIVE: 1 << 5,
} as const;

// ─── Hardware Channel Maps (Audited KiCad Schematics) ─────────────────────────

export interface MuxChannel {
  ch: number;
  label: string;
  description: string;
  group: 'signal' | 'reference' | 'custom' | 'ground' | 'rail';
}

/** Source MUX A (U7) - Non-Inverting Side */
export const INPUT_MUX_CHANNELS_A: MuxChannel[] = [
  { ch: 0, label: 'CUSTOM_EXT_A', description: 'Custom External Input A', group: 'custom' },
  { ch: 1, label: 'NC_A', description: 'Intentionally No-Connect', group: 'reference' },
  { ch: 2, label: 'ARD_SIG_A', description: 'Arduino Custom Signal A (Pin D17)', group: 'custom' },
  { ch: 3, label: 'VCC_5V_A', description: '+5V Power Rail', group: 'rail' },
  { ch: 4, label: 'GND_A', description: 'Ground (0.0V)', group: 'ground' },
  { ch: 5, label: 'FUNC_GEN_A', description: 'External Function Generator A', group: 'signal' },
  { ch: 6, label: 'INTVOL_1_A', description: 'Intermediate Voltage 1 (3.3V Divider)', group: 'reference' },
  { ch: 7, label: 'INTVOL_2_A', description: 'Intermediate Voltage 2 (2.5V Divider)', group: 'reference' },
];

/** Source MUX B (U4) - Inverting Side */
export const INPUT_MUX_CHANNELS_B: MuxChannel[] = [
  { ch: 0, label: 'CUSTOM_EXT_B', description: 'Custom External Input B', group: 'custom' },
  { ch: 1, label: 'NC_B', description: 'Intentionally No-Connect', group: 'reference' },
  { ch: 2, label: 'ARD_SIG_B', description: 'Arduino Custom Signal B (Pin D10 PWM)', group: 'custom' },
  { ch: 3, label: 'VCC_5V_B', description: '+5V Power Rail', group: 'rail' },
  { ch: 4, label: 'GND_B', description: 'Ground (0.0V)', group: 'ground' },
  { ch: 5, label: 'FUNC_GEN_B', description: 'External Function Generator B', group: 'signal' },
  { ch: 6, label: 'INTVOL_1_B', description: 'Intermediate Voltage 1 (3.3V Divider)', group: 'reference' },
  { ch: 7, label: 'INTVOL_2_B', description: 'Intermediate Voltage 2 (2.5V Divider)', group: 'reference' },
];

/** Resistor Ladder Taps (U6 Level B, U8 Level A, U9 Feedback Rf) */
export interface ResistorTap {
  tap: number;
  ohms: number;
  label: string;
}

export const RESISTOR_LADDER_TAPS: ResistorTap[] = [
  { tap: 0, ohms: 100000, label: '100 kΩ (C0)' },
  { tap: 1, ohms: 330000, label: '330 kΩ (C1)' },
  { tap: 2, ohms: 1000000, label: '1.0 MΩ (C2)' },
  { tap: 3, ohms: 220000, label: '220 kΩ (C3)' },
  { tap: 4, ohms: 3300, label: '3.3 kΩ (C4)' },
  { tap: 5, ohms: 470000, label: '470 kΩ (C5)' },
  { tap: 6, ohms: 10000, label: '10 kΩ (C6)' },
  { tap: 7, ohms: 0, label: '0 Ω / Direct (C7)' },
];

/** Feedback Route MUX Channels (U10) */
export const FEEDBACK_ROUTE_CHANNELS = [
  { ch: 0, label: 'NC (Open Loop)', description: 'No-Connect (Open-Loop / Comparator / Hysteresis)' },
  { ch: 1, label: '-Vin (Inverting)', description: 'Negative Feedback to inverting op-amp input' },
  { ch: 2, label: '+Vin (Non-Inv)', description: 'Positive Feedback to non-inverting input (Schmitt)' },
  { ch: 3, label: 'Diode D4', description: 'Precision Rectifier path via D4' },
  { ch: 4, label: 'Diode D5', description: 'Precision Rectifier path via D5' },
];

/** Verified Pin Allocations on Arduino Mega 2560 (No SPI pins used!) */
export const MEGA_PIN_MAP = {
  U4_SRC_B: { s0: 11, s1: 12, s2: 13, note: 'Digital D11, D12, D13' },
  U6_LVL_B: { s0: 56, s1: 57, s2: 16, note: 'Analog A2 (D56), A3 (D57), Digital D16 (SPI D52/D53 freed)' },
  U7_SRC_A: { s0: 18, s1: 19, s2: 54, note: 'Digital D18, D19, Analog A0 (D54)' },
  U8_LVL_A: { s0: 55, s1: 22, s2: 23, note: 'Analog A1 (D55), Digital D22, D23' },
  U2_OUT_MEAS: { s0: 24, s1: 25, s2: 26, note: 'Digital D24, D25, D26' },
  U10_FB_ROUTE: { s0: 27, s1: 28, s2: 29, note: 'Digital D27, D28, D29' },
  U9_FB_RES: { s0: 30, s1: 31, s2: 32, note: 'Digital D30, D31, D32' },
  I2C_ADS1115: { sda: 20, scl: 21, addr: '0x48', note: 'Hardware I2C Fast-Mode' },
  SERIAL3_ESP32: { tx3: 14, rx3: 15, baud: 115200, note: 'ESP32 Wi-Fi bridge link' },
  CUSTOM_SIG_A: { pin: 17, mode: 'Digital only', note: 'No hardware PWM on D17' },
  CUSTOM_SIG_B: { pin: 10, mode: '8-bit Timer 2 PWM', note: 'Hardware PWM capable' },
};

// ─── Log Entries ──────────────────────────────────────────────────────────────
export interface LogEntry {
  id: number;
  ts: number;
  raw: string;
  parsed?: Record<string, unknown>;
  type: 'rx' | 'tx' | 'system' | 'error';
}
