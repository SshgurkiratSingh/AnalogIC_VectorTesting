"use client";
import { useMemo, useState } from "react";
import Link from "next/link";
import {
  simulate,
  initial,
  circuits,
  waves,
  defaults,
  type Parameters,
} from "@/utils/opamp";
import Plot, { fmt } from "./Plot";
import "./lab.css";
import { useSpice } from "./useSpice";
import { deck } from "@/utils/spice";
const physical: Field[] = [
  ["temp", "Junction temp", "°C", -55, 125, 1],
  ["drift", "Added drift", "µV/°C", -50, 50, 1],
  ["trim", "Offset trim", "mV", -15, 15, 0.01],
  ["cin", "Each input", "pF", 0, 500, 0.1],
  ["cf", "Across Rf", "pF", 0, 1000, 0.1],
  ["cl", "Output load", "pF", 0, 5000, 1],
  ["cc", "Miller comp.", "pF", 5, 100, 1],
];

type Key = keyof typeof defaults;
type Field = [Key, string, string, number, number, number];
const source: Field[] = [
  ["frequency", "Frequency", "Hz", 1, 1e6, 1],
  ["amplitude", "Amplitude", "V pk", 0, 20, 0.01],
  ["offset", "DC offset", "V", -20, 20, 0.01],
  ["duty", "Duty cycle", "%", 1, 99, 1],
  ["cycles", "Window", "cycles", 1, 8, 1],
];
const network: Field[] = [
  ["rin", "Input / ground R", "kΩ", 0.1, 1000, 0.1],
  ["rf", "Feedback R", "kΩ", 0.1, 1000, 0.1],
  ["reference", "Reference", "V", -15, 15, 0.01],
  ["load", "Load R", "kΩ", 0.01, 1000, 0.01],
  ["source", "Source R", "kΩ", 0, 100, 0.01],
];
const power: Field[] = [
  ["positive", "Positive rail", "V", 5, 22, 0.1],
  ["negative", "Negative rail", "V", -22, -5, 0.1],
  ["headroom", "Rail headroom", "V", 0, 4.9, 0.1],
  ["current", "Current limit", "mA", 1, 200, 0.1],
];
const model: Field[] = [
  ["gain", "Open-loop gain", "V/V", 100, 1e7, 1],
  ["gbw", "Gain bandwidth", "MHz", 0.01, 100, 0.01],
  ["slew", "Slew rate", "V/µs", 0.01, 100, 0.01],
  ["vos", "Offset voltage", "mV", -20, 20, 0.01],
  ["bias", "Bias current", "nA", 0, 1000, 1],
  ["ios", "Offset current", "nA", -200, 200, 1],
  ["cmrr", "CMRR", "dB", 40, 140, 1],
  ["psrr", "PSRR", "dB", 40, 140, 1],
];
const examples: Record<string, Partial<Parameters>> = {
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
function Control({
  field,
  value,
  update,
}: {
  field: Field;
  value: number;
  update: (v: number) => void;
}) {
  const [key, label, unit, min, max, step] = field;
  const [draft, setDraft] = useState<string | null>(null);
  const log = min > 0 && max / min >= 1000;
  const round = (v: number) => Number((Math.round(v / step) * step).toFixed(4));
  return (
    <div className="control">
      <label htmlFor={key}>{label}</label>
      <input
        id={key}
        type="number"
        min={min}
        max={max}
        step={step}
        value={draft ?? value}
        onChange={(e) => {
          const v = e.target.valueAsNumber;
          setDraft(e.target.value);
          if (v >= min && v <= max) update(round(v));
        }}
        onBlur={(e) => {
          const v = e.target.valueAsNumber;
          if (Number.isFinite(v))
            update(round(Math.max(min, Math.min(max, v))));
          setDraft(null);
        }}
        onKeyDown={(e) => {
          if (e.key === "Enter") e.currentTarget.blur();
        }}
      />
      <small>{unit}</small>
      <input
        aria-label={label + " slider"}
        type="range"
        min={log ? Math.log10(min) : min}
        max={log ? Math.log10(max) : max}
        step={log ? "any" : step}
        value={log ? Math.log10(value) : value}
        onChange={(e) =>
          update(
            round(log ? 10 ** e.target.valueAsNumber : e.target.valueAsNumber),
          )
        }
      />
    </div>
  );
}
export default function Lab() {
  const [p, set] = useState(initial);
  const [tab, select] = useState("Scope");
  const [spice, enable] = useState(true);
  const [seed, reseed] = useState(1);
  const { capture, error } = useSpice(p, spice, seed);
  const fast = useMemo(() => simulate(p), [p]);
  const result = capture ?? fast;
  const pending = spice && !capture;
  const view = tab === "Bode" && !result.ac.length ? "Scope" : tab;
  const [removeMean, center] = useState(true);
  const residual = spice && p.wave === "DC" && removeMean;
  const scope = useMemo(
    () =>
      residual
        ? [
            {
              name: "CH2 · Out − mean",
              unit: "µV",
              points: result.scope[1].points.map(({ x, y }) => ({
                x,
                y: (y - result.mean) * 1e6,
              })),
            },
          ]
        : result.scope,
    [residual, result],
  );
  const data =
    view === "Noise" && capture?.noise.length
      ? capture.noise
      : view === "Scope"
        ? scope
        : view === "Bode"
          ? result.ac
          : result.dc;
  const schmitt = p.circuit === "schmitt";
  const fields = (list: Field[]) =>
    list.map((f) => (
      <Control
        key={f[0]}
        field={
          p.wave === "DC" && f[0] === "frequency"
            ? [f[0], "Timebase", "Hz", 1, 1000000, 1]
            : f
        }
        value={p[f[0]]}
        update={(v) => set({ ...p, [f[0]]: v })}
      />
    ));
  function download(csv: boolean) {
    const rows = [
      [
        view === "Scope"
          ? "time_s"
          : view === "Bode" || view === "Noise"
            ? "frequency_Hz"
            : "input_V",
        ...data.map((d) => d.name + "_" + d.unit),
      ],
      ...data[0].points.map(({ x }, i) => [
        x,
        ...data.map((d) => d.points[i].y),
      ]),
    ];
    const blob = new Blob(
      [
        csv
          ? rows.map((r) => r.join(",")).join("\n")
          : JSON.stringify(
              {
                engine: spice ? "ngspice-46" : "behavioral",
                seed,
                parameters: p,
                view,
                data,
                netlist: spice ? deck(p) : undefined,
              },
              null,
              2,
            ),
      ],
      { type: csv ? "text/csv" : "application/json" },
    );
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download =
      "LM741-" + (spice ? "spice-" : "fast-") + view + (csv ? ".csv" : ".json");
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  }
  const metrics = [
    ["Peak to peak", result.max - result.min, "V"],
    ["Output RMS", result.rms, "V"],
    ["DC mean", result.mean, "V"],
    ["Peak slope", result.peakSlope, "V/µs"],
    ["Minimum", result.min, "V"],
    ["Maximum", result.max, "V"],
    ...(capture
      ? [
          ...(capture.ac.length
            ? [
                ["DC gain", capture.gain, "V/V"],
                ...(capture.bandwidth
                  ? [["−3 dB", capture.bandwidth / 1000, "kHz"]]
                  : []),
              ]
            : []),
          ...(capture.noise.length
            ? [["Noise RMS", capture.noiseRms, "µV"]]
            : []),
          ...(p.wave === "Square" && capture.rise
            ? [["Rise 10–90%", capture.rise, "V/µs"]]
            : []),
        ]
      : schmitt
        ? [
            ["Low trip", fast.lower, "V"],
            ["High trip", fast.upper, "V"],
          ]
        : [
            ["DC gain", result.gain, "V/V"],
            ["−3 dB", result.bandwidth / 1000, "kHz"],
          ]),
  ] as [string, number, string][];
  return (
    <main className="lab">
      <header>
        <Link href="/">← Bench</Link>
        <h1>
          LM741 <small> / ANALOG WORKSTATION</small>
        </h1>
        <span>● SIMULATED</span>
        <button
          aria-pressed={spice}
          onClick={() => {
            enable(true);
            select("Scope");
          }}
        >
          Transistor SPICE
        </button>
        <button
          aria-pressed={!spice}
          onClick={() => {
            enable(false);
            select("Scope");
          }}
        >
          Fast
        </button>
        <button
          onClick={() => {
            set(initial);
            center(true);
            reseed(1);
            select("Scope");
          }}
        >
          Reset
        </button>
      </header>
      <div className="examples">
        <small>Examples</small>
        {Object.entries(examples).map(([name, values]) => (
          <button
            key={name}
            onClick={() => {
              if (
                ["Noise floor", "Hot drift", "Capacitive load"].includes(name)
              ) {
                enable(true);
                reseed(1);
              }
              set({ ...initial, ...values });
              select("Scope");
            }}
          >
            {name}
          </button>
        ))}
      </div>
      <div className="workspace">
        <aside>
          <section>
            <h2>Signal generator</h2>
            <select
              aria-label="Waveform"
              value={p.wave}
              onChange={(e) =>
                set({ ...p, wave: e.target.value as Parameters["wave"] })
              }
            >
              {waves.map((w) => (
                <option key={w}>{w}</option>
              ))}
            </select>
            {fields(
              source.filter(([k]) =>
                p.wave === "DC"
                  ? k === "offset" ||
                    (spice && ["cycles", "frequency"].includes(k))
                  : k !== "duty" || p.wave === "Square",
              ),
            )}
          </section>
          <section>
            <h2>Feedback & load</h2>
            <select
              aria-label="Circuit"
              value={p.circuit}
              onChange={(e) => {
                set({ ...p, circuit: e.target.value as Parameters["circuit"] });
                select("Scope");
              }}
            >
              {Object.entries(circuits).map(([k, v]) => (
                <option key={k} value={k}>
                  {v}
                </option>
              ))}
            </select>
            {fields(
              network.filter(
                ([k]) =>
                  k === "load" ||
                  k === "source" ||
                  (!["buffer", "rect"].includes(p.circuit) &&
                    (k === "reference" || p.circuit !== "open")),
              ),
            )}
          </section>
        </aside>
        <article>
          {pending ? (
            <section role="status">
              <h2>NGSPICE / 46</h2>
              {error ?? "Acquiring trace…"}
            </section>
          ) : (
            <>
              <section>
                <div className="toolbar">
                  {[
                    "Scope",
                    "DC transfer",
                    "Bode",
                    ...(capture?.noise.length ? ["Noise"] : []),
                  ].map((t) => (
                    <button
                      key={t}
                      aria-pressed={view === t}
                      disabled={t === "Bode" && !result.ac.length}
                      onClick={() => select(t)}
                    >
                      {t}
                    </button>
                  ))}
                  <div />
                  <button onClick={() => download(true)}>↓ CSV</button>
                  <button onClick={() => download(false)}>↓ JSON</button>
                </div>
                {capture && (
                  <div className="strip">
                    {p.wave === "DC" && view === "Scope" ? (
                      <button
                        aria-pressed={removeMean}
                        onClick={() => center(!removeMean)}
                      >
                        Remove mean {removeMean ? "ON" : "OFF"}
                      </button>
                    ) : (
                      <span>DC COUPLING</span>
                    )}
                    <span>{p.temp} °C</span>
                    <span>
                      {fmt((p.cycles / p.frequency) * 1000)} ms record
                    </span>
                    {capture.noise.length > 0 && (
                      <>
                        <button
                          aria-pressed={seed > 0}
                          onClick={() => reseed(seed ? 0 : 1)}
                        >
                          Noise {seed ? "ON" : "OFF"}
                        </button>
                        <button onClick={() => reseed(seed + 1)}>
                          Single ↻
                        </button>
                      </>
                    )}
                  </div>
                )}
                <Plot key={view} data={data} view={view} />
                {view === "Noise" && (
                  <p>
                    Output spectral density at the DC operating point. Noise RMS
                    integrates from 1 Hz to the lower of Nyquist and 10 MHz.
                    Single draws a new band-limited trace.
                  </p>
                )}
                {view === "Bode" && (
                  <p>
                    Small-signal response around a linear operating point.
                    Output limits and slew are excluded.
                  </p>
                )}
              </section>
              <section>
                <h2>Scope measurements {residual ? "· including DC" : ""}</h2>
                <div className="metrics">
                  {metrics.map(([name, v, u]) => (
                    <div key={name}>
                      <small>{name}</small>
                      <br />
                      {fmt(v)} <small>{u}</small>
                    </div>
                  ))}
                </div>
                {capture ? (
                  <div className="limits">
                    26 BJTs · ngspice 46 · {capture.scope[0].points.length}{" "}
                    samples
                    {Math.abs(p.offset) + p.amplitude >
                      Math.min(p.positive, -p.negative) - 2 && (
                      <strong>Check input range</strong>
                    )}
                    {p.circuit === "open" && (
                      <strong>AC response may be biased into saturation</strong>
                    )}
                  </div>
                ) : (
                  <div className="limits">
                    <span>
                      Output range {fmt(fast.lo)} to {fmt(fast.hi)} V
                    </span>
                    {fast.clipping && <strong>Rail reached</strong>}
                    {fast.currentLimited && <strong>Current limited</strong>}
                    {fast.slewing && <strong>Slew limited</strong>}
                  </div>
                )}
              </section>
            </>
          )}
          {spice ? (
            <details>
              <summary>Transistor model & SPICE deck</summary>
              <p>
                Based on the{" "}
                <a href="https://pallen.ece.gatech.edu/Academic/ECE_6412/Spring_2003/L220-ACAnalysisof741-2UP.pdf">
                  classic 741 circuit
                </a>{" "}
                with estimated bipolar parameters. Temperature affects
                transistor equations. Added drift shifts the positive input
                relative to 25 °C. Device mismatch, package heating and process
                corners are uncharacterized.
              </p>
              <p>
                AC and noise linearize at DC offset. Noise uses shot, thermal
                and flicker spectra to synthesize output samples after the
                transient solve. Nonlinear switching and rectifier modes omit
                these analyses. DC timebase sets the duration of one division of
                the record. Peak slew uses the clean trace and includes edge
                spikes.
              </p>
              <p>
                <a download href="/engine/COPYING">
                  ngspice notices
                </a>{" "}
                ·{" "}
                <a download href="/engine/LICENSE">
                  WASM license
                </a>
              </p>
              <pre>{deck(p)}</pre>
            </details>
          ) : (
            <details>
              <summary>Model assumptions & units</summary>
              <p>
                Single-pole behavioral model with finite DC gain, slew and hard
                output limits. Defaults approximate the{" "}
                <a href="https://www.ti.com/lit/ds/symlink/lm741.pdf">LM741</a>.
                Each trace uses 1,000 samples per cycle after 3–40 warm-up
                cycles. Very fast edges may be under-resolved. Extreme settings
                may still be settling.
              </p>
              <p>
                Reference drives the + input in inverting mode, the − input in
                open loop, or the grounded end of the divider. Source R models
                bias drop. CMRR uses the driven + voltage or reference. PSRR
                uses supply span deviation from 30 V. Current limit considers
                only the resistive load.
              </p>
              <p>
                Schmitt feedback switches between output targets with finite
                slew. The rectifier clamps a follower at zero and shows its
                conducting gain. Both omit Bode analysis. DC transfer assumes
                settled output. Noise, input range violations, recovery,
                temperature and parasitics are excluded.
              </p>
              <p>
                JSON uses the units printed beside each setting. Trace x values
                use seconds, volts or Hz.
              </p>
            </details>
          )}
        </article>
        <aside>
          <section>
            <h2>Supply & limits</h2>
            {fields(spice ? power.slice(0, 2) : power)}
          </section>
          <section>
            {spice ? (
              <>
                <h2>Thermal & parasitics</h2>
                {fields(
                  physical.filter(
                    ([k]) =>
                      k !== "cf" ||
                      ["inv", "noninv", "schmitt"].includes(p.circuit),
                  ),
                )}
              </>
            ) : (
              <>
                <h2>Device · LM741 baseline</h2>
                {fields(model)}
              </>
            )}
          </section>
        </aside>
      </div>
    </main>
  );
}
