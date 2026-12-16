import {
  Chart,
  LinearScale,
  LogarithmicScale,
  LineElement,
  PointElement,
  ScatterController,
  Tooltip,
} from "chart.js";
import { useEffect, useRef, useState } from "react";
import type { Series } from "@/utils/opamp";

Chart.register(
  LinearScale,
  LogarithmicScale,
  LineElement,
  PointElement,
  ScatterController,
  Tooltip,
);
import { Pause, Play } from "lucide-react";
const colors = ["#ffc962", "#48d4ff"];
const mono = "'JetBrains Mono Variable',monospace";
function axisLabel(n: number) {
  if (Math.abs(n) >= 1e6) return fmt(n / 1e6) + "M";
  if (Math.abs(n) >= 1000) return fmt(n / 1000) + "k";
  return fmt(n);
}
export function fmt(n: number) {
  return Number(n.toPrecision(4)).toString();
}

export default function Plot({ data, view }: { data: Series[]; view: string }) {
  const canvas = useRef<HTMLCanvasElement>(null);
  const [running, setRunning] = useState(true);
  const [position, setPosition] = useState(0);
  const [probe, setProbe] = useState<number | null>(null);
  const scope = view === "Scope",
    ac = view === "Bode" || view === "Noise";
  const end = data[0].points.at(-1)!.x;
  const scale = scope ? (end < 0.001 ? 1e6 : end < 1 ? 1000 : 1) : 1;
  const unit = scope
    ? scale === 1
      ? "s"
      : scale === 1000
        ? "ms"
        : "µs"
    : ac
      ? "Hz"
      : "V";
  const index = Math.round((probe ?? position) * (data[0].points.length - 1));
  const x = data[0].points[index].x;
  const cursor = useRef<HTMLDivElement>(null);
  const chart = useRef<Chart<"scatter"> | null>(null);

  useEffect(() => {
    const axis = {
      grid: { color: "#25303e", tickLength: 5 },
      ticks: {
        color: "#93a2b6",
        font: { family: mono, size: 10 },
        maxRotation: 0,
        maxTicksLimit: 9,
      },
    };
    const instance = new Chart(canvas.current!, {
      type: "scatter",
      data: {
        datasets: data.map((s, i) => ({
          label: s.name,
          data: s.points,
          showLine: true,
          pointRadius: 0,
          borderWidth: 2,
          borderColor: colors[s.name.startsWith("CH2") ? 1 : i],
          yAxisID: ac && i ? "phase" : "y",
        })),
      },
      options: {
        responsive: true,
        maintainAspectRatio: false,
        animation: false,
        parsing: false,
        plugins: { tooltip: { enabled: false }, legend: { display: false } },
        events: [],
        scales: {
          x: {
            ...axis,
            type: ac ? "logarithmic" : "linear",
            min: data[0].points[0].x,
            max: end,
            ticks: {
              ...axis.ticks,
              callback: (v) =>
                ac
                  ? Number.isInteger(Math.log10(+v))
                    ? axisLabel(+v)
                    : ""
                  : fmt(+v * scale),
            },
            title: {
              display: true,
              text:
                (scope ? "Time" : ac ? "Frequency" : "Input") +
                " (" +
                unit +
                ")",
              color: "#a1b4ca",
            },
          },
          y: {
            ...axis,
            grid: {
              ...axis.grid,
              color: (ctx) => (ctx.tick.value === 0 ? "#536276" : "#25303e"),
            },
            title: {
              display: true,
              text:
                view === "Noise"
                  ? "Output (nV/√Hz)"
                  : ac
                    ? "Gain (dB)"
                    : "Voltage (" + data[0].unit + ")",
              color: ac ? colors[0] : "#a1b4ca",
            },
          },
          ...(view === "Bode"
            ? {
                phase: {
                  position: "right" as const,
                  grid: { display: false },
                  ticks: axis.ticks,
                  title: { display: true, text: "Phase (°)", color: colors[1] },
                },
              }
            : {}),
        },
      },
    });
    chart.current = instance;
    return () => {
      instance.destroy();
      chart.current = null;
    };
  }, [data, ac, end, scale, scope, unit, view]);
  useEffect(() => {
    if (!scope || !running || probe !== null) return;
    const id = setInterval(() => setPosition((v) => (v + 0.01) % 1), 40);
    return () => clearInterval(id);
  }, [scope, running, probe]);
  useEffect(() => {
    const c = chart.current!,
      line = cursor.current!;
    const move = () => {
      line.style.left = c.scales.x.getPixelForValue(x) + "px";
      line.style.top = c.chartArea.top + "px";
      line.style.height = c.chartArea.height + "px";
    };
    move();
    const observer = new ResizeObserver(move);
    observer.observe(c.canvas);
    return () => observer.disconnect();
  }, [x, data]);
  return (
    <>
      <div className="readout">
        {data.map((s, i) => (
          <span
            className="channel"
            key={s.name}
            style={{ color: colors[s.name.startsWith("CH2") ? 1 : i] }}
          >
            <i />
            {scope
              ? s.name
                  .replace(/^CH[12] · /, "")
                  .replace(/^In$/, "Input")
                  .replace(/^Out$/, "Output")
              : s.name}
            <b>
              {fmt(s.points[index].y)} {s.unit}
            </b>
          </span>
        ))}
        <span className="position">
          {scope ? "t" : ac ? "f" : "Vin"} = {fmt(x * scale)} {unit}
        </span>
        {scope && (
          <button
            title="Toggle cursor playback"
            onClick={() => setRunning(!running)}
          >
            {running ? (
              <>
                <Pause /> Pause
              </>
            ) : (
              <>
                <Play /> Run
              </>
            )}
          </button>
        )}
      </div>
      <div
        className="plot"
        title="Move to inspect samples. Click to pin the cursor."
        onPointerMove={(e) => {
          const { left, width } = chart.current!.chartArea;
          setProbe(
            Math.max(
              0,
              Math.min(
                1,
                (e.clientX -
                  e.currentTarget.getBoundingClientRect().left -
                  left) /
                  width,
              ),
            ),
          );
        }}
        onPointerLeave={() => setProbe(null)}
        onClick={() => {
          if (probe !== null) {
            setPosition(probe);
            setRunning(false);
          }
        }}
      >
        <canvas ref={canvas} aria-label={view + " plot"} />
        <div ref={cursor} className="cursor" />
      </div>
    </>
  );
}
