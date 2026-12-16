"use client";
import { useMemo, useState } from "react";
import Link from "next/link";
import {
  simulate,
  initial,
  circuits,
  waves,
  type Parameters,
} from "@/utils/opamp";
import Plot, { fmt } from "./Plot";
import {
  Activity,
  ArrowLeft,
  ChartNoAxesColumn,
  ChevronDown,
  Cpu,
  Download,
  Gauge,
  Layers,
  LoaderCircle,
  RefreshCw,
  RotateCcw,
  SlidersHorizontal,
  Sparkles,
  Thermometer,
  Waves,
  Waypoints,
} from "lucide-react";
import Package from "./Package";
import "./lab.css";
const wavePaths = {
  Sine: "M1 10Q6 -4 12 10T23 10",
  Square: "M1 16V4H12V16H23V4",
  Triangle: "M1 16L7 4L17 16L23 4",
  Sawtooth: "M1 16L12 4V16L23 4",
  DC: "M1 10H23",
};
import { useSpice } from "./useSpice";
import { deck } from "@/utils/spice";
import {
  physical,
  source,
  network,
  power,
  model,
  examples,
  type Field,
} from "@/utils/controls";
import Assistant from "./Assistant";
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
        style={{
          backgroundSize:
            100 *
              (log
                ? Math.log(value / min) / Math.log(max / min)
                : (value - min) / (max - min)) +
            "% 3px,100% 3px",
        }}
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
  const [chat, showChat] = useState(false);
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
        <Link href="/" title="Return to bench" className="brand">
          <span>
            <Activity size={21} />
          </span>
          AnalogIC
        </Link>
        <h1>
          LM741 <span>Workstation</span>
        </h1>
        <span className="simulated">Simulated</span>
        <div className="engines">
          <button
            aria-pressed={spice}
            onClick={() => {
              enable(true);
              select("Scope");
            }}
          >
            <Cpu /> Transistor SPICE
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
        </div>
        <button
          onClick={() => {
            set(initial);
            center(true);
            reseed(1);
            select("Scope");
          }}
        >
          <RotateCcw /> Reset
        </button>
        <button
          className="chatToggle"
          aria-expanded={chat}
          aria-controls="assistant"
          onClick={() => showChat(!chat)}
        >
          <Sparkles /> DeepSeek
        </button>
      </header>
      <div className="contextBar" id="scope">
        <Link href="/">
          <ArrowLeft /> Bench
        </Link>
        <a className="jump" href="#controls">
          <SlidersHorizontal /> Controls
        </a>
        <div className="current">
          <b>{circuits[p.circuit]}</b>
          <span>
            {p.wave}
            {p.wave !== "DC" &&
              " · " +
                (p.frequency >= 1000
                  ? p.frequency / 1000 + " kHz"
                  : p.frequency + " Hz")}
          </span>
        </div>
        <label className="presets">
          <Layers /> Load preset <ChevronDown />
          <select
            aria-label="Load preset"
            value=""
            onChange={(e) => {
              const name = e.target.value;
              if (!name) return;
              if (
                ["Noise floor", "Hot drift", "Capacitive load"].includes(name)
              ) {
                enable(true);
                reseed(1);
                center(true);
              }
              set({ ...initial, ...examples[name] });
              select("Scope");
            }}
          >
            <option value="" disabled>
              Load preset
            </option>
            {Object.keys(examples).map((name) => (
              <option key={name}>{name}</option>
            ))}
          </select>
        </label>
      </div>
      <div className={chat ? "workspace withChat" : "workspace"}>
        <Assistant
          data={data}
          open={chat}
          close={() => showChat(false)}
          state={{ p, engine: spice ? "spice" : "fast", view, seed }}
          ready={!pending || !!error}
          readings={
            pending
              ? { error: error ?? "Acquiring" }
              : {
                  measurements: Object.fromEntries(
                    metrics.map(([name, v, u]) => [name, fmt(v) + " " + u]),
                  ),
                  limits: spice
                    ? undefined
                    : {
                        clipping: fast.clipping,
                        currentLimited: fast.currentLimited,
                        slewing: fast.slewing,
                      },
                  channels: data.map((s) => ({
                    name: s.name,
                    unit: s.unit,
                    samples: s.points.length,
                  })),
                  removedMean: residual && view === "Scope",
                }
          }
          apply={(next) => {
            set(next.p);
            enable(next.engine === "spice");
            select(next.view);
            reseed(next.seed);
          }}
        />

        <aside id="controls">
          <section>
            <h2>
              <Waves /> Signal generator
            </h2>
            <div className="waveforms" role="group" aria-label="Waveform">
              {waves.map((w) => (
                <button
                  key={w}
                  title={w}
                  aria-label={w}
                  aria-pressed={p.wave === w}
                  onClick={() => set({ ...p, wave: w })}
                >
                  <svg
                    width="23"
                    height="20"
                    viewBox="0 0 24 20"
                    fill="none"
                    stroke="currentColor"
                    strokeWidth="1.65"
                    strokeLinejoin="round"
                  >
                    <path d={wavePaths[w]} />
                  </svg>
                  {w === "Sawtooth" ? "Saw" : w}
                </button>
              ))}
            </div>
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
            <h2>
              <Waypoints /> Feedback & load
            </h2>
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
              <h2>
                {!error && <LoaderCircle className="animate-spin" />} ngspice 46
              </h2>
              {error ?? "Acquiring trace…"}
            </section>
          ) : (
            <>
              <section className="instrument">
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
                      {t === "Scope" ? "Oscilloscope" : t}
                    </button>
                  ))}
                  <label className="export">
                    <Download />
                    <span>Export</span>
                    <ChevronDown />
                    <select
                      aria-label="Export plot"
                      value=""
                      onChange={(e) => download(e.target.value === "csv")}
                    >
                      <option disabled value="">
                        Export plot
                      </option>
                      <option value="csv">CSV · Samples</option>
                      <option value="json">JSON · Full record</option>
                    </select>
                  </label>
                </div>
                <Plot key={view} data={data} view={view} />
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
                      <span>DC coupled</span>
                    )}
                    <span>
                      <Thermometer />
                      {p.temp} °C
                    </span>
                    <span>
                      {fmt((p.cycles / p.frequency) * 1000)} ms record
                    </span>
                    {capture.noise.length > 0 && (
                      <>
                        <button
                          aria-pressed={seed > 0}
                          onClick={() => reseed(seed ? 0 : 1)}
                        >
                          <i className="toggle" /> Noise
                        </button>
                        <button onClick={() => reseed(seed + 1)}>
                          <RefreshCw /> Single
                        </button>
                      </>
                    )}
                  </div>
                )}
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
                <h2>
                  <ChartNoAxesColumn /> Measurements{" "}
                  {residual ? "· including DC" : ""}
                  <small>Output</small>
                </h2>
                <div className="metrics">
                  {metrics.map(([name, v, u]) => (
                    <div key={name}>
                      <small>{name}</small>
                      <div>
                        {fmt(v)} <small>{u}</small>
                      </div>
                    </div>
                  ))}
                </div>
                {capture ? (
                  <div className="limits">
                    <Cpu /> ngspice 46 · 26 BJTs ·{" "}
                    {capture.scope[0].points.length} samples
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
            <h2>
              <Cpu /> LM741 <small>Top view</small>
            </h2>
            <Package />
            <h2 className="supply">
              <Gauge /> {spice ? "Power supply" : "Supply & limits"}
            </h2>
            {fields(spice ? power.slice(0, 2) : power)}
          </section>
          <section>
            {spice ? (
              <>
                <h2>
                  <Thermometer /> Thermal & parasitics
                </h2>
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
                <h2>
                  <SlidersHorizontal /> Device parameters
                </h2>
                {fields(model)}
              </>
            )}
          </section>
        </aside>
        <a className="jump" href="#scope">
          <Activity /> Back to plot
        </a>
      </div>
    </main>
  );
}
