import type { defaults, Parameters } from "./opamp.ts";
export const physical: Field[] = [
  ["temp", "Junction temp", "°C", -55, 125, 1],
  ["drift", "Added drift", "µV/°C", -50, 50, 1],
  ["trim", "Offset trim", "mV", -15, 15, 0.01],
  ["cin", "Each input", "pF", 0, 500, 0.1],
  ["cf", "Across Rf", "pF", 0, 1000, 0.1],
  ["cl", "Output load", "pF", 0, 5000, 1],
  ["cc", "Miller comp.", "pF", 5, 100, 1],
];

type Key = keyof typeof defaults;
export type Field = [Key, string, string, number, number, number];
export const source: Field[] = [
  ["frequency", "Frequency", "Hz", 1, 1e6, 1],
  ["amplitude", "Amplitude", "V pk", 0, 20, 0.01],
  ["offset", "DC offset", "V", -20, 20, 0.01],
  ["duty", "Duty cycle", "%", 1, 99, 1],
  ["cycles", "Window", "cycles", 1, 8, 1],
];
export const network: Field[] = [
  ["rin", "Input / ground R", "kΩ", 0.1, 1000, 0.1],
  ["rf", "Feedback R", "kΩ", 0.1, 1000, 0.1],
  ["reference", "Reference", "V", -15, 15, 0.01],
  ["load", "Load R", "kΩ", 0.01, 1000, 0.01],
  ["source", "Source R", "kΩ", 0, 100, 0.01],
];
export const power: Field[] = [
  ["positive", "Positive rail", "V", 5, 22, 0.1],
  ["negative", "Negative rail", "V", -22, -5, 0.1],
  ["headroom", "Rail headroom", "V", 0, 4.9, 0.1],
  ["current", "Current limit", "mA", 1, 200, 0.1],
];
export const model: Field[] = [
  ["gain", "Open-loop gain", "V/V", 100, 1e7, 1],
  ["gbw", "Gain bandwidth", "MHz", 0.01, 100, 0.01],
  ["slew", "Slew rate", "V/µs", 0.01, 100, 0.01],
  ["vos", "Offset voltage", "mV", -20, 20, 0.01],
  ["bias", "Bias current", "nA", 0, 1000, 1],
  ["ios", "Offset current", "nA", -200, 200, 1],
  ["cmrr", "CMRR", "dB", 40, 140, 1],
  ["psrr", "PSRR", "dB", 40, 140, 1],
];
export const examples: Record<string, Partial<Parameters>> = {
  "Linear gain": {},
  "Noise floor": { wave: "DC", amplitude: 0, offset: 0, frequency: 2000 },
  "Hot drift": { wave: "DC", temp: 85, rf: 990 },
  "Capacitive load": {
    circuit: "buffer",
    wave: "Square",
    cl: 1000,
    frequency: 50000,
  },
  "Rail clipping": { amplitude: 4 },
  "Slew limiting": { frequency: 50000, amplitude: 2 },
  Hysteresis: { circuit: "schmitt", wave: "Triangle", amplitude: 5 },
  "Current limit": { load: 0.1 },
  "Offset error": { wave: "DC", rf: 990, amplitude: 0 },
};
