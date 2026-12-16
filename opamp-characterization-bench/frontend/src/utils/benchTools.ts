import { circuits, waves, initial, type Parameters } from "./opamp.ts";
import { physical, model, source, network, power } from "./controls.ts";

export type Bench = {
  p: Parameters;
  engine: "spice" | "fast";
  view: string;
  seed: number;
};
export type Call = {
  id: string;
  type: "function";
  function: { name: string; arguments: string };
};
const fields = [...source, ...network, ...power, ...model, ...physical];
const choices = {
  engine: ["fast", "spice"],
  view: ["Scope", "DC transfer", "Bode", "Noise"],
  wave: waves,
  circuit: Object.keys(circuits),
  noise: ["on", "off", "resample"],
};
const properties = {
  ...Object.fromEntries(
    Object.entries(choices).map(([key, values]) => [
      key,
      { type: "string", enum: values },
    ]),
  ),
  ...Object.fromEntries(
    fields.map(([key, label, unit, min, max, step]) => [
      key,
      {
        type: "number",
        minimum: min,
        maximum: max,
        description: `${label} in ${unit}, step ${step}`,
      },
    ]),
  ),
};
function tool(name: string, description: string, props: object = {}) {
  return {
    type: "function",
    function: {
      name,
      description,
      parameters: {
        type: "object",
        properties: props,
        additionalProperties: false,
      },
    },
  };
}
export const tools = [
  tool(
    "configure",
    "Change only requested simulated controls and run the new analysis. Combine related edits in one call. Use spice for temp, drift, trim, cin, cf, cl, cc and noise. Use fast for gain (open loop), gbw, slew, vos, bias, ios, cmrr, psrr, headroom, current. Set closed-loop gain via rf and rin.",
    properties,
  ),
  tool(
    "measure",
    "Read current measurements. Optional x probes nearest sample on selected view (Scope seconds, DC transfer volts, Bode or Noise Hz). Configure the view first.",
    { x: { type: "number", description: "Horizontal axis coordinate" } },
  ),
  tool(
    "reset",
    "Restore default transistor SPICE configuration when requested.",
  ),
];

export function execute(state: Bench, name: string, args: unknown): Bench {
  if (!args || typeof args !== "object" || Array.isArray(args))
    throw Error("Expected a settings object");
  const entries = Object.entries(args);
  if (
    name === "measure" &&
    (!entries.length ||
      (entries.length === 1 &&
        entries[0][0] === "x" &&
        Number.isFinite(entries[0][1])))
  )
    return state;
  if (name === "reset" && !entries.length)
    return { p: initial, view: "Scope", engine: "spice", seed: 1 };
  if (name !== "configure" || !entries.length)
    throw Error("Unsupported or empty action");
  const next = { ...state, p: { ...state.p } };
  for (const [key, value] of entries) {
    if (Object.hasOwn(choices, key)) {
      if (
        typeof value !== "string" ||
        !(choices[key as keyof typeof choices] as readonly string[]).includes(
          value,
        )
      )
        throw Error("Invalid " + key);
      if (key === "noise")
        next.seed =
          value === "off"
            ? 0
            : value === "resample"
              ? state.seed + 1
              : state.seed || 1;
      else if (key === "engine" || key === "view")
        Object.assign(next, { [key]: value });
      else Object.assign(next.p, { [key]: value });
      continue;
    }
    const field = fields.find((f) => f[0] === key);
    if (!field) throw Error("Unknown control: " + key);
    const [id, , unit, min, max, step] = field;
    if (
      typeof value !== "number" ||
      !Number.isFinite(value) ||
      value < min ||
      value > max ||
      Math.abs(value / step - Math.round(value / step)) > 1e-6
    )
      throw Error(`${key} must be ${min}–${max} ${unit} in steps of ${step}`);
    next.p[id] = value;
  }
  const inactive =
    next.engine === "fast" ? physical : [...power.slice(2), ...model];
  if (inactive.some(([k]) => Object.hasOwn(args, k)))
    throw Error("Control unavailable in " + next.engine + " mode.");
  const switching = ["schmitt", "rect"].includes(next.p.circuit);
  const noNoise = switching || next.engine === "fast";
  if (noNoise && Object.hasOwn(args, "noise"))
    throw Error("Noise needs a linear SPICE circuit.");
  if (
    (next.view === "Bode" && switching) ||
    (next.view === "Noise" && noNoise)
  ) {
    if (Object.hasOwn(args, "view"))
      throw Error("View unavailable for this circuit and engine.");
    next.view = "Scope";
  }
  return next;
}

export function probe(data: import("./opamp.ts").Series[], x: number) {
  const points = data[0].points;
  if (x < points[0].x || x > points[points.length - 1].x)
    return {
      error: "Outside trace",
      range: [points[0].x, points[points.length - 1].x],
    };
  return data.map(({ name, unit, points }) => ({
    name,
    unit,
    ...points.reduce((a, b) => (Math.abs(b.x - x) < Math.abs(a.x - x) ? b : a)),
  }));
}
