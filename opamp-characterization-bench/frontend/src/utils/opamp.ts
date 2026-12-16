export const circuits = {
  noninv: "Non-inverting",
  inv: "Inverting",
  buffer: "Voltage follower",
  open: "Open loop / comparator",
  schmitt: "Inverting Schmitt trigger",
  rect: "Precision half-wave",
};
export const waves = ["Sine", "Square", "Triangle", "Sawtooth", "DC"] as const;
export const defaults = {
  frequency: 1000,
  amplitude: 1,
  offset: 0,
  duty: 50,
  rin: 10,
  rf: 40,
  load: 10,
  source: 0,
  positive: 15,
  negative: -15,
  headroom: 1,
  current: 25,
  gain: 200000,
  gbw: 1,
  slew: 0.5,
  vos: 1,
  bias: 80,
  ios: 20,
  cmrr: 95,
  psrr: 96,
  reference: 0,
  cycles: 3,
  temp: 25,
  drift: 15,
  trim: 0,
  cin: 2,
  cf: 0.5,
  cl: 20,
  cc: 30,
};
export type Parameters = typeof defaults & {
  circuit: keyof typeof circuits;
  wave: (typeof waves)[number];
};
export const initial: Parameters = {
  ...defaults,
  circuit: "noninv",
  wave: "Sine",
};
export type Point = { x: number; y: number };
export type Series = { name: string; unit: string; points: Point[] };

function stimulus(p: Parameters, phase: number) {
  const u = phase % 1;
  let v = 0;
  switch (p.wave) {
    case "Sine":
      v = Math.sin(2 * Math.PI * u);
      break;
    case "Triangle":
      v = 1 - 4 * Math.abs(u - 0.5);
      break;
    case "Square":
      v = u < p.duty / 100 ? 1 : -1;
      break;
    case "Sawtooth":
      v = 2 * u - 1;
  }
  return p.offset + p.amplitude * v;
}

export function simulate(p: Parameters) {
  const inv = p.circuit === "inv",
    schmitt = p.circuit === "schmitt",
    rect = p.circuit === "rect";
  const open = p.circuit === "open";
  const ratio = p.rf / p.rin;
  // Write the differential error as drive * vin + error - beta * vout.
  const beta = schmitt
    ? -1 / (1 + ratio)
    : open
      ? 0
      : inv || p.circuit === "noninv"
        ? 1 / (1 + ratio)
        : 1;
  const drive = schmitt ? -1 : inv ? beta - 1 : 1;
  const ref = schmitt ? -beta * ratio : open ? -1 : inv ? 1 : beta - 1;
  // Resistances in kΩ, currents in nA. Rs is on the driven input or the + reference (inverting).
  const parallel = (p.rin * p.rf) / (p.rin + p.rf);
  const rp = schmitt ? parallel : p.source;
  const rn = schmitt ? p.source : beta > 0 && beta < 1 ? parallel : 0;
  const bias = ((p.bias - p.ios / 2) * rn - (p.bias + p.ios / 2) * rp) * 1e-6;
  const error =
    p.vos / 1000 + bias + (p.positive - p.negative - 30) * 10 ** (-p.psrr / 20);
  const common = 10 ** (-p.cmrr / 20);
  const slope = drive + (inv || schmitt ? 0 : common);
  const intercept = error + p.reference * (ref + (inv || schmitt ? common : 0));
  const hiRail = p.positive - p.headroom,
    loRail = p.negative + p.headroom;
  const limit = p.load * p.current;
  const hi = Math.min(hiRail, limit),
    lo = rect ? 0 : Math.max(loRail, -limit);
  const clamp = (v: number) => Math.max(lo, Math.min(hi, v));
  const denominator = 1 / p.gain + beta;
  const gain = schmitt ? 0 : slope / denominator;
  const bandwidth = schmitt ? 0 : p.gbw * 1e6 * denominator;
  const target = (vin: number, last: number) =>
    schmitt
      ? vin < intercept - beta * last
        ? hi
        : lo
      : (slope * vin + intercept) / denominator;

  const n = 1000,
    dt = 1 / (n * p.frequency);
  const alpha = schmitt ? 1 : -Math.expm1(-2 * Math.PI * bandwidth * dt);
  const maxDelta = p.slew * 1e6 * dt;
  let v = clamp(target(stimulus(p, 0), lo));
  let min = Infinity,
    max = -Infinity,
    sum = 0,
    square = 0,
    peakSlope = 0;
  let clipping = false,
    currentLimited = false,
    slewing = false;
  const input: Point[] = [],
    output: Point[] = [];
  // Warm up for at least 3 cycles, with bounded work at extreme f / bandwidth.
  const warmup = schmitt
    ? 3
    : Math.min(40, Math.max(3, Math.ceil((2 * p.frequency) / bandwidth)));
  for (let i = -warmup * n; i <= p.cycles * n; i++) {
    const vin = stimulus(p, (((i % n) + n) % n) / n);
    const requested = (target(vin, v) - v) * alpha;
    const raw = v + Math.min(maxDelta, Math.max(-maxDelta, requested));
    const next = clamp(raw);
    if (i >= 0) {
      const x = i * dt;
      input.push({ x, y: vin });
      output.push({ x, y: next });
      if (i < p.cycles * n) {
        min = Math.min(min, next);
        max = Math.max(max, next);
        sum += next;
        square += next * next;
        peakSlope = Math.max(peakSlope, Math.abs(next - v) / dt / 1e6);
        clipping ||=
          (next === hi && hi === hiRail) ||
          (!rect && next === lo && lo === loRail);
        currentLimited ||= Math.abs(next) === limit;
        slewing ||= Math.abs(requested) > maxDelta && next !== v;
      }
    }
    v = next;
  }
  const scope: Series[] = [
    { name: "Input", unit: "V", points: input },
    { name: "Output", unit: "V", points: output },
  ];
  const span = Math.max(
    1,
    p.amplitude + Math.abs(p.offset),
    Math.abs(p.reference) + 1,
    schmitt ? Math.abs(beta) * Math.max(hi, -lo) + Math.abs(intercept) + 1 : 0,
  );
  const dc: Series[] = [1, ...(schmitt ? [-1] : [])].map((dir) => {
    let last = dir === 1 ? hi : lo;
    const points = Array.from({ length: 1001 }, (_, i) => {
      const x = span * ((dir === 1 ? i : 1000 - i) / 500 - 1);
      last = clamp(target(x, last));
      return { x, y: last };
    });
    return {
      name: dir === 1 ? "Rising Vin" : "Falling Vin",
      unit: "V",
      points: points.sort((a, b) => a.x - b.x),
    };
  });
  const ac: Series[] = [];
  if (!schmitt && !rect) {
    const magnitude: Point[] = [],
      phase: Point[] = [];
    for (let i = 0; i <= 500; i++) {
      const x = 10 ** (-2 + i / 50),
        angle = Math.atan(x / bandwidth);
      magnitude.push({
        x,
        y: 20 * Math.log10(Math.abs(gain) / Math.hypot(1, x / bandwidth)),
      });
      phase.push({ x, y: (inv ? 180 : 0) - (angle * 180) / Math.PI });
    }
    ac.push(
      { name: "Magnitude", unit: "dB", points: magnitude },
      { name: "Phase", unit: "°", points: phase },
    );
  }
  const count = n * p.cycles;
  return {
    scope,
    dc,
    ac,
    hi,
    lo,
    gain,
    bandwidth,
    min,
    max,
    mean: sum / count,
    rms: Math.sqrt(square / count),
    peakSlope,
    clipping,
    currentLimited,
    slewing,
    lower: intercept - beta * lo,
    upper: intercept - beta * hi,
  };
}
