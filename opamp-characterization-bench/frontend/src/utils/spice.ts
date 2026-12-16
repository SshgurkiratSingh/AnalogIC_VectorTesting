import type { Parameters } from "./opamp.ts";

// Original named-node implementation of the classic 741 topology.
// Reference: P. E. Allen, ECE 6412, Lecture 220, pp. 14–16.
// Generic integrated vertical NPN, lateral PNP and substrate PNP models.
const core = `
.model vertical npn(is=1e-14 bf=95 vaf=125 br=3 rb=180 re=1 rc=40 tf=.4n tr=8n cje=1p cjc=.35p xtb=1.4 kf=3e-14)
.model lateral pnp(is=1e-14 bf=50 vaf=50 br=3 rb=300 re=3 rc=100 tf=20n tr=100n cje=.8p cjc=1p xtb=1.3)
.model substrate pnp(is=1e-14 bf=55 vaf=50 rb=130 re=2 rc=90 tf=15n cje=.6p cjc=.8p xtb=1.3)
* Widlar bias and split collector supply mirror
QrefP bp bp vp lateral
Rbias bp bn 39k
QrefN bn bn vm vertical
Qtail base bn tail vertical
Rtail tail vm 4.3k
Qdrive top bp vp lateral 0.29
Qvas vas bp vp lateral 0.7
* Differential input and common base level shift
Qplus sense plus ep vertical
Qminus sense minus em vertical
Qleft left base ep lateral
Qright gain base em lateral
Qsense sense sense vp lateral
Qtrack base sense vp lateral
* Active load with base-current correction
Qmirror left common el vertical
Qload gain common er vertical
Qcorrect vp left common vertical
Rl el vm 1k
Rr er vm 1k
Rcommon common vm 50k
* Darlington voltage amplifier
Qpre vp gain mid vertical
Qamp vas mid deg vertical
Rmid mid vm 50k
Rdeg deg vm 100
* Bias spreader and complementary emitter followers
Qdiode top top spread vertical
Qspread top spread bottom vertical
Rspread spread bottom 40k
Qpull vm vas bottom lateral
Qclamp vm vas gain lateral
Qsource vp top high vertical 3
Qsink vm bottom low substrate
Rhigh high pin 27
Rlow pin low 22
* Output protection
QlimP top high pin vertical
QlimN protect low pin lateral
Qshunt gain protect vm vertical
Qcopy protect protect vm vertical
Rprotect protect vm 50k`;

export function deck(p: Parameters) {
  const t = 1 / p.frequency,
    edge = t / 10000,
    w = (t * p.duty) / 100;
  const a = p.offset - p.amplitude,
    b = p.offset + p.amplitude;
  const waveform = {
    Sine: `SIN(${p.offset} ${p.amplitude} ${p.frequency})`,
    Square: `PULSE(${a} ${b} 0 ${edge} ${edge} ${w - edge} ${t})`,
    Triangle: `PULSE(${a} ${b} 0 ${(t - edge) / 2} ${(t - edge) / 2} ${edge} ${t})`,
    Sawtooth: `PULSE(${a} ${b} 0 ${t - 2 * edge} ${edge} ${edge} ${t})`,
    DC: "",
  }[p.wave];
  const { circuit: c } = p;
  const feedback = c === "schmitt" ? "pos" : "minus";
  const divider = ["schmitt", "inv", "noninv"].includes(c);
  const out = c === "rect" ? "out" : "pin";
  const span = Math.max(
    1,
    Math.abs(p.offset) + p.amplitude,
    Math.abs(p.reference) + 1,
    c === "schmitt"
      ? (Math.max(p.positive, -p.negative) * p.rin) / (p.rin + p.rf) +
          Math.abs(p.reference) +
          1
      : 0,
  );
  const ac = c !== "schmitt" && c !== "rect";
  return `741 transistor bench
.temp ${p.temp}
.options tnom=25 reltol=0.0001 itl4=100
Vcc vp 0 ${p.positive}
Vee vm 0 ${p.negative}
Vref ref 0 ${p.reference}
Vin in 0 DC ${p.offset} AC 1 ${waveform}
Rs ${c === "inv" ? "ref" : "in"} ${c === "schmitt" ? "minus" : "pos"} ${Math.max(0.001, p.source * 1000)}
Vtrim plus pos ${p.drift * (p.temp - 25) * 1e-6 + p.trim * 1e-3}
${
  divider
    ? `Rin ${c === "inv" ? "in" : "ref"} ${feedback} ${p.rin}k
Rf pin ${feedback} ${p.rf}k
Cf pin ${feedback} ${p.cf}p`
    : c === "open"
      ? "Rref ref minus .001"
      : `Rlink ${out} minus .001`
}
${c === "rect" ? ".model rectD d(is=3n n=1.8 rs=.5 cjo=2p)\nDrect pin out rectD" : ""}
Cin pos 0 ${p.cin}p
Cminus minus 0 ${p.cin}p
Cload ${out} 0 ${p.cl}p
Rload ${out} 0 ${p.load}k
Cc vas gain ${p.cc}p
${core}
.control
set wr_singlescale
set numdgt=12
${
  ac
    ? `ac dec 40 .01 100meg
wrdata /ac.dat db(v(${out})) ph(v(${out}))
noise v(${out}) Vin dec 20 1 10meg
setplot noise1
wrdata /noise.dat onoise_spectrum`
    : ""
}
dc Vin ${-span} ${span} ${span / 250}
wrdata /dc.dat v(${out})
${
  c === "schmitt"
    ? `dc Vin ${span} ${-span} ${-span / 250}
wrdata /fall.dat v(pin)`
    : ""
}
tran ${t / 500} ${(p.cycles + 2) * t} ${2 * t} ${t / 500}
linearize v(in) v(${out})
wrdata /trace.dat v(in) v(${out})
quit
.endc
.end
`;
}

export type Tables = Record<string, number[][]>;
// Synthesize a repeatable band-limited trace from output PSD. Logarithmic
// bins carry power density times bandwidth. Randomize phase and bin frequency.
export function acquisition(tables: Tables, p: Parameters, seed: number) {
  const { trace, dc, fall, ac = [], noise = [] } = tables;
  if (
    !trace ||
    trace.length < 500 * p.cycles ||
    !dc?.length ||
    Object.values(tables).some((rows) =>
      rows.some((row) => row.some((n) => !Number.isFinite(n))),
    )
  ) {
    throw Error(
      "Incomplete SPICE acquisition. Check drive and circuit settings.",
    );
  }
  const step = trace[1][0] - trace[0][0];
  const samples = new Float64Array(trace.length);
  let variance = 0,
    state = seed;
  const random = () =>
    (state = (Math.imul(1664525, state) + 1013904223) >>> 0) / 2 ** 32;
  for (let i = 1; i < noise.length; i++) {
    const [low, a] = noise[i - 1],
      [high, b] = noise[i];
    const width = Math.min(high, 0.5 / step) - low;
    if (width <= 0) break;
    const power = (width * (a * a + b * b)) / 2;
    variance += power;
    if (seed === 0) continue;
    const omega = 2 * Math.PI * (low + width * random()) * step,
      phase = 2 * Math.PI * random(),
      amp = Math.sqrt(2 * power);
    for (let j = 0; j < samples.length; j++)
      samples[j] += amp * Math.sin(omega * j + phase);
  }
  const series = (
    name: string,
    unit: string,
    rows: number[][],
    col = 1,
    scale = 1,
    start = 0,
  ) => ({
    name,
    unit,
    points: rows.map((r) => ({ x: r[0] - start, y: r[col] * scale })),
  });
  const scope = [
    series("CH1 · In", "V", trace, 1, 1, trace[0][0]),
    series("CH2 · Out", "V", trace, 2, 1, trace[0][0]),
  ];
  let peakSlope = 0;
  const values = scope[1].points.map((r, i) => {
    if (i)
      peakSlope = Math.max(
        peakSlope,
        Math.abs(r.y - trace[i - 1][2]) / step / 1e6,
      );
    r.y += samples[i];
    return r.y;
  });
  const min = Math.min(...values),
    max = Math.max(...values);
  const curves = [series("Rising Vin", "V", dc)];
  if (fall) curves.push(series("Falling Vin", "V", fall.slice().reverse()));
  const first = ac[0]?.[1];
  const cutoff = ac.findIndex((row) => row[1] <= first - 3.0103);
  let bandwidth = 0;
  if (cutoff > 0) {
    const [x, y] = ac[cutoff - 1],
      [x2, y2] = ac[cutoff];
    bandwidth = x * (x2 / x) ** ((first - 3.0103 - y) / (y2 - y));
  }
  const swing = max - min;
  let rise = 0;
  for (let i = 1; i < trace.length; i++) {
    if (
      trace[i - 1][2] < min + 0.1 * swing &&
      trace[i][2] >= min + 0.1 * swing
    ) {
      const end = trace.findIndex((r, j) => j > i && r[2] >= max - 0.1 * swing);
      if (end > i) {
        rise = ((0.8 * swing) / ((end - i) * step)) * 1e-6;
        break;
      }
    }
  }
  return {
    scope,
    dc: curves,
    ac: ac.length
      ? [
          series("Magnitude", "dB", ac),
          series("Phase", "°", ac, 2, 180 / Math.PI),
        ]
      : [],
    noise: noise.length ? [series("Output", "nV/√Hz", noise, 1, 1e9)] : [],
    noiseRms: Math.sqrt(variance) * 1e6,
    rise,
    min,
    max,
    peakSlope,
    mean: values.reduce((a, b) => a + b, 0) / values.length,
    rms: Math.sqrt(values.reduce((a, b) => a + b * b, 0) / values.length),
    gain: ac.length ? 10 ** (first / 20) * (p.circuit === "inv" ? -1 : 1) : 0,
    bandwidth,
  };
}
