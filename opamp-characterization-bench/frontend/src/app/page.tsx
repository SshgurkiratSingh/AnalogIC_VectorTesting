'use client';
import React, { useState, useCallback, useRef, useEffect } from 'react';
import {
  Chart as ChartJS,
  LinearScale,
  PointElement,
  LineElement,
  Tooltip,
  Legend,
  Title,
  Filler,
} from 'chart.js';
import { Scatter } from 'react-chartjs-2';
import { useWebSerial, TransportType } from '@/hooks/useWebSerial';
import {
  SystemMode,
  SweepPoint,
  ExtractedParameters,
  TelemetryFrame,
  INPUT_MUX_CHANNELS_A,
  INPUT_MUX_CHANNELS_B,
  RESISTOR_LADDER_TAPS,
  FEEDBACK_ROUTE_CHANNELS,
  MEGA_PIN_MAP,
  FRAME_FLAGS,
} from '@/types/protocol';
import {
  linregress,
  gainTodB,
  estimateSlewRate,
  sweepToCSV,
  downloadString,
  formatTs,
} from '@/utils/dsp';

ChartJS.register(LinearScale, PointElement, LineElement, Tooltip, Legend, Title, Filler);

// ─── Sweep defaults ───────────────────────────────────────────────────────────
const DEFAULT_SWEEP = { start: 0.0, stop: 4.5, step: 0.05 };

// ─── Tab definitions ──────────────────────────────────────────────────────────
type Tab = 'sweep' | 'gain' | 'manual' | 'schematic' | 'calibration' | 'protocol' | 'pinmap';

// ─── Helpers ──────────────────────────────────────────────────────────────────
function clsx(...classes: (string | boolean | undefined | null)[]): string {
  return classes.filter(Boolean).join(' ');
}

function MetricCard({ label, value, unit, color = 'text-amber-400', sub }: {
  label: string; value: string | undefined; unit?: string; color?: string; sub?: string;
}) {
  return (
    <div className="bg-slate-900 border border-slate-800 rounded-lg p-4 flex flex-col gap-1">
      <span className="text-slate-500 text-[10px] tracking-widest uppercase">{label}</span>
      <span className={`text-2xl font-black font-mono ${color}`}>
        {value ?? <span className="text-slate-700">---</span>}
        {value !== undefined && unit && <span className="text-sm ml-1 text-slate-400">{unit}</span>}
      </span>
      {sub && <span className="text-slate-600 text-[10px]">{sub}</span>}
    </div>
  );
}

function SectionHeader({ title, badge }: { title: string; badge?: string }) {
  return (
    <div className="flex items-center gap-3 mb-3">
      <h2 className="text-xs font-bold tracking-widest uppercase text-emerald-400">{title}</h2>
      {badge && (
        <span className="text-[10px] bg-emerald-500/20 border border-emerald-500/40 text-emerald-300 px-2 py-0.5 rounded-full">
          {badge}
        </span>
      )}
      <div className="flex-1 border-t border-slate-800" />
    </div>
  );
}

// ─── Main Component ───────────────────────────────────────────────────────────
export default function BenchDashboard() {
  const [mode, setMode] = useState<SystemMode>('SAFE_STATE');
  const [activeTab, setActiveTab] = useState<Tab>('sweep');
  const [params, setParams] = useState<ExtractedParameters>({});
  const [sweepData, setSweepData] = useState<SweepPoint[]>([]);
  const [sweepRunning, setSweepRunning] = useState(false);
  const sweepStartTs = useRef<number>(0);

  // Connection settings
  const [selectedTransport, setSelectedTransport] = useState<TransportType>('mock');
  const [wsUrl, setWsUrl] = useState('ws://192.168.4.1/ws');

  // Real-time live telemetry
  const [telemetry, setTelemetry] = useState<{
    vout: number;
    ain0: number;
    ain1: number;
    ain2: number;
    ain3: number | null;
    flags: number;
  }>({ vout: 0, ain0: 0, ain1: 0, ain2: 0, ain3: 0, flags: 0 });

  // Sweep config
  const [sweepCfg, setSweepCfg] = useState(DEFAULT_SWEEP);

  // Custom Gain state
  const [targetGainInput, setTargetGainInput] = useState<number>(10.0);
  const [gainResult, setGainResult] = useState<{
    actual?: number;
    error_pct?: number;
    lvl?: number;
    fb?: number;
    sat?: boolean;
  }>({});

  // Signal Generator state
  const [srcA, setSrcA] = useState<number>(4); // GND
  const [lvlA, setLvlA] = useState<number>(7); // 0 ohm
  const [srcB, setSrcB] = useState<number>(2); // Custom B PWM
  const [lvlB, setLvlB] = useState<number>(6); // 10k
  const [customBVal, setCustomBVal] = useState<number>(128);

  // Manual route state
  const [manualMux, setManualMux] = useState<'U4' | 'U6' | 'U7' | 'U8' | 'U2' | 'U10' | 'U9'>('U4');
  const [manualCh, setManualCh] = useState<number>(0);

  // Calibration
  const [calBenchGain, setCalBenchGain] = useState(100);

  // Console auto-scroll
  const consoleEndRef = useRef<HTMLDivElement>(null);

  // Computed metrics
  const computedGain = sweepData.length >= 2
    ? linregress(sweepData.map(p => p.vin), sweepData.map(p => p.vout))
    : null;
  const gainDB = computedGain ? gainTodB(computedGain.slope) : null;
  const slewRate = sweepData.length >= 2 ? estimateSlewRate(sweepData) : null;

  // ─── Serial line handler ────────────────────────────────────────────────────
  const handleSerialLine = useCallback((line: string) => {
    try {
      const parsed = JSON.parse(line);

      // 1. Live Telemetry Frame Event
      if (parsed.event === 'frame') {
        const frame = parsed as TelemetryFrame;
        setTelemetry({
          vout: frame.vout,
          ain0: frame.ain0,
          ain1: frame.ain1,
          ain2: frame.ain2,
          ain3: frame.ain3,
          flags: frame.flags,
        });
      }

      // 2. DC Sweep Point Event
      if (parsed.event === 'sweep_pt') {
        const ts = Date.now() - sweepStartTs.current;
        const gain = Math.abs(parsed.vin) > 0.01 ? parsed.vout / parsed.vin : undefined;
        setSweepData(prev => [...prev, {
          vin: parsed.vin,
          vout: parsed.vout,
          pred: parsed.pred,
          sat: parsed.sat,
          gain,
          timestamp: ts,
        }]);
      }

      // 3. Status Responses
      if (parsed.status === 'ok') {
        if (parsed.mode) {
          setMode(parsed.mode as SystemMode);
        }
        if (parsed.safe !== undefined && parsed.safe) {
          setMode('SAFE_STATE');
        }
        if (parsed.actual !== undefined) {
          setGainResult({
            actual: parsed.actual,
            error_pct: parsed.error_pct,
            lvl: parsed.lvl,
            fb: parsed.fb,
            sat: parsed.sat,
          });
        }
        if (parsed.points !== undefined) {
          setSweepRunning(false);
        }
      }

      // 4. Fault Events
      if (parsed.event === 'fault') {
        setMode('SAFE_STATE');
      }

      // 5. Parameter extraction events (legacy compatibility)
      if (parsed.event === 'PARAM_DATA') {
        setParams(prev => ({
          ...prev,
          ...(parsed.vos_mv !== undefined ? { vos_mv: parsed.vos_mv } : {}),
          ...(parsed.ib_na !== undefined ? { ib_na: parsed.ib_na } : {}),
          ...(parsed.aol_db !== undefined ? { aol_db: parsed.aol_db } : {}),
          ...(parsed.cmrr_db !== undefined ? { cmrr_db: parsed.cmrr_db } : {}),
          ...(parsed.psrr_db !== undefined ? { psrr_db: parsed.psrr_db } : {}),
          ...(parsed.bandwidth_khz !== undefined ? { bandwidth_khz: parsed.bandwidth_khz } : {}),
        }));
      }

      // 6. Sweep state tracking
      if (parsed.event === 'SWEEP_START' || parsed.event === 'CUSTOM_GAIN_START') {
        sweepStartTs.current = Date.now();
        setSweepRunning(true);
      }
      if (parsed.event === 'SWEEP_COMPLETE' || parsed.event === 'CUSTOM_GAIN_COMPLETE' || parsed.event === 'AUTO_COMPLETE') {
        setSweepRunning(false);
      }
    } catch {
      // Non-JSON telemetry – already logged by hook
    }
  }, []);

  const { isConnected, portInfo, transport, bytesRx, bytesTx, connect, disconnect, send, logs, clearLogs } =
    useWebSerial(handleSerialLine);

  // Auto-scroll console
  useEffect(() => {
    consoleEndRef.current?.scrollIntoView({ behavior: 'smooth' });
  }, [logs.length]);

  // ─── Command senders ────────────────────────────────────────────────────────
  const handleConnectToggle = async () => {
    if (isConnected) {
      await disconnect();
    } else {
      await connect(115200, selectedTransport, wsUrl);
    }
  };

  const setCircuitMode = (targetMode: string) => {
    send(JSON.stringify({ cmd: 'set_mode', mode: targetMode }));
  };

  const sendEmergencySafe = () => {
    send(JSON.stringify({ cmd: 'safe' }));
    setMode('SAFE_STATE');
  };

  const sendSweep = () => {
    setSweepData([]);
    setSweepRunning(true);
    sweepStartTs.current = Date.now();
    send(JSON.stringify({ cmd: 'sweep', start_lvl: 0, end_lvl: 7, step_ms: 50 }));
  };

  const sendApplyGain = () => {
    send(JSON.stringify({ cmd: 'set_gain', gain: targetGainInput }));
  };

  const sendSourceA = (src: number, lvl: number) => {
    setSrcA(src);
    setLvlA(lvl);
    send(JSON.stringify({ cmd: 'set_source', channel: 'A', source: src, level: lvl }));
  };

  const sendSourceB = (src: number, lvl: number) => {
    setSrcB(src);
    setLvlB(lvl);
    send(JSON.stringify({ cmd: 'set_source', channel: 'B', source: src, level: lvl }));
  };

  const sendCustomBPwm = (val: number) => {
    setCustomBVal(val);
    send(JSON.stringify({ cmd: 'set_custom', pin: 'B', mode: 'pwm', value: val }));
  };

  const sendManualRoute = () => {
    send(JSON.stringify({ cmd: 'set_tap', mux: manualMux, channel: manualCh }));
  };

  const sendCalibrate = () => {
    send(JSON.stringify({ cmd: 'calib', action: 'read' }));
  };

  const sendPing = () => send(JSON.stringify({ cmd: 'ping' }));

  // ─── CSV export ─────────────────────────────────────────────────────────────
  const exportCSV = () => {
    const csv = sweepToCSV(sweepData);
    downloadString(csv, `sweep_${Date.now()}.csv`);
  };

  const exportJSON = () => {
    downloadString(JSON.stringify({ params, sweepData, telemetry, config: sweepCfg }, null, 2), `bench_${Date.now()}.json`, 'application/json');
  };

  // ─── Chart data ─────────────────────────────────────────────────────────────
  const sweepChartData = {
    datasets: [
      {
        label: 'Vout vs Vin (Measured)',
        data: sweepData.map(p => ({ x: p.vin, y: p.vout })),
        pointRadius: sweepData.length > 200 ? 2 : 4,
        pointHoverRadius: 6,
        borderColor: '#34d399',
        backgroundColor: 'rgba(52,211,153,0.15)',
        showLine: true,
        tension: 0.1,
        fill: false,
      },
      ...(sweepData.some(p => p.pred !== undefined) ? [{
        label: 'Nodal Model (Theoretical)',
        data: sweepData.filter(p => p.pred !== undefined).map(p => ({ x: p.vin, y: p.pred! })),
        borderColor: '#38bdf8',
        backgroundColor: 'transparent',
        borderDash: [4, 4],
        pointRadius: 0,
        showLine: true,
        tension: 0.1,
      }] : []),
      ...(computedGain && sweepData.length >= 2 ? [{
        label: `Linear fit (slope=${computedGain.slope.toFixed(3)}, R²=${computedGain.r2.toFixed(4)})`,
        data: [
          { x: sweepCfg.start, y: sweepCfg.start * computedGain.slope + computedGain.intercept },
          { x: sweepCfg.stop, y: sweepCfg.stop * computedGain.slope + computedGain.intercept },
        ],
        borderColor: '#f59e0b',
        backgroundColor: 'transparent',
        borderDash: [6, 3],
        pointRadius: 0,
        showLine: true,
        tension: 0,
      }] : []),
    ],
  };

  const gainChartData = {
    datasets: [{
      label: 'Gain (Vout/Vin)',
      data: sweepData
        .filter(p => Math.abs(p.vin) > 0.05)
        .map(p => ({ x: p.vin, y: p.vout / p.vin })),
      pointRadius: 3,
      borderColor: '#818cf8',
      backgroundColor: 'rgba(129,140,248,0.2)',
      showLine: true,
      tension: 0.2,
    }],
  };

  const chartOptions = (xLabel: string, yLabel: string) => ({
    animation: { duration: 0 },
    responsive: true,
    maintainAspectRatio: false,
    plugins: {
      legend: { labels: { color: '#94a3b8', font: { family: 'monospace', size: 10 } } },
      tooltip: {
        callbacks: {
          label: (ctx: any) => `${ctx.dataset.label}: (${ctx.parsed.x.toFixed(3)}, ${ctx.parsed.y.toFixed(3)})`,
        },
      },
    },
    scales: {
      x: {
        type: 'linear' as const,
        title: { display: true, text: xLabel, color: '#64748b', font: { family: 'monospace', size: 11 } },
        grid: { color: 'rgba(255,255,255,0.05)' },
        ticks: { color: '#64748b', font: { family: 'monospace', size: 10 } },
      },
      y: {
        title: { display: true, text: yLabel, color: '#64748b', font: { family: 'monospace', size: 11 } },
        grid: { color: 'rgba(255,255,255,0.05)' },
        ticks: { color: '#64748b', font: { family: 'monospace', size: 10 } },
      },
    },
  });

  // ─── Render Tabs ────────────────────────────────────────────────────────────
  const tabs: { id: Tab; label: string }[] = [
    { id: 'sweep', label: 'Sweep & Plot' },
    { id: 'gain', label: 'Gain Search' },
    { id: 'schematic', label: 'Live Schematic' },
    { id: 'manual', label: 'Manual Matrix' },
    { id: 'calibration', label: 'Calibration' },
    { id: 'pinmap', label: 'Pin Map' },
    { id: 'protocol', label: 'Protocol' },
  ];

  const modeColor = (m: string) =>
    mode.toUpperCase() === m.toUpperCase()
      ? 'bg-emerald-500/20 border-emerald-500 text-emerald-300'
      : 'bg-slate-900 border-slate-700 text-slate-400 hover:border-slate-500';

  const inputCls = 'bg-slate-800 border border-slate-700 text-slate-200 rounded px-3 py-1.5 text-sm focus:outline-none focus:border-emerald-500 font-mono';
  const btnCls = (variant: 'primary' | 'secondary' | 'danger' | 'ghost' = 'primary') =>
    clsx(
      'text-xs font-bold uppercase px-4 py-2 rounded transition font-mono',
      variant === 'primary' && 'bg-emerald-600 hover:bg-emerald-500 text-white',
      variant === 'secondary' && 'bg-slate-700 hover:bg-slate-600 text-slate-200 border border-slate-600',
      variant === 'danger' && 'bg-rose-700 hover:bg-rose-600 text-white',
      variant === 'ghost' && 'border border-slate-700 hover:border-slate-500 text-slate-400 hover:text-slate-200',
    );

  return (
    <main className="min-h-screen bg-slate-950 text-slate-100 font-mono flex flex-col">
      {/* ── Header ── */}
      <header className="flex justify-between items-center border-b border-slate-800 px-6 py-3 bg-slate-950/80 backdrop-blur sticky top-0 z-10">
        <div>
          <h1 className="text-lg font-black tracking-wider text-emerald-400">
            ANALOGIC_VECTORTESTING
            <span className="text-slate-600 ml-2 font-normal text-xs">// LM741 BENCH v2.0</span>
          </h1>
          <p className="text-[10px] text-slate-500">7x CD74HC4067 MUX Matrix | ADS1115 16-Bit ADC | ESP32 Wi-Fi & WebSerial</p>
        </div>
        <div className="flex items-center gap-3">
          {/* Quick Simulation Mode Button if not connected */}
          {!isConnected && (
            <button
              onClick={async () => {
                setSelectedTransport('mock');
                await connect(115200, 'mock');
              }}
              className="bg-purple-700 hover:bg-purple-600 text-white text-xs font-bold uppercase px-3 py-1.5 rounded transition font-mono flex items-center gap-1.5 shadow-sm shadow-purple-900/50"
              title="Launch instant in-browser LM741 simulation without physical hardware"
            >
              <span>🧪</span> Run Simulation Mode
            </button>
          )}

          {/* Transport Selector */}
          <select
            value={selectedTransport}
            disabled={isConnected}
            onChange={e => setSelectedTransport(e.target.value as TransportType)}
            className="bg-slate-900 border border-slate-700 text-[11px] text-slate-300 rounded px-2 py-1"
          >
            <option value="mock">In-Browser Simulator (Mock)</option>
            <option value="serial">WebSerial USB (Serial0)</option>
            <option value="ws">ESP32 Wi-Fi (WebSocket)</option>
          </select>

          {selectedTransport === 'ws' && !isConnected && (
            <input
              type="text"
              value={wsUrl}
              onChange={e => setWsUrl(e.target.value)}
              className="bg-slate-900 border border-slate-700 text-[10px] text-slate-300 rounded px-2 py-1 w-44"
              placeholder="ws://192.168.4.1/ws"
            />
          )}

          {/* Status pill */}
          <div className={clsx('flex items-center gap-2 text-xs px-3 py-1 rounded-full border',
            isConnected
              ? (transport === 'mock'
                  ? 'border-purple-600 bg-purple-600/10 text-purple-300'
                  : 'border-emerald-600 bg-emerald-600/10 text-emerald-400')
              : 'border-slate-700 bg-slate-900 text-slate-500')}>
            <span className={clsx('h-2 w-2 rounded-full',
              isConnected
                ? (transport === 'mock' ? 'bg-purple-400 animate-pulse' : 'bg-emerald-400 animate-pulse')
                : 'bg-slate-600')} />
            {isConnected
              ? (transport === 'mock' ? 'SIMULATION ACTIVE (Hardware Bypassed)' : (portInfo ?? 'CONNECTED'))
              : 'DISCONNECTED'}
          </div>

          {/* Byte counters */}
          {isConnected && (
            <div className="text-[10px] text-slate-600 text-right leading-tight">
              <div>RX {bytesRx.toLocaleString()} B</div>
              <div>TX {bytesTx.toLocaleString()} B</div>
            </div>
          )}

          {/* Connect / Disconnect */}
          <button onClick={handleConnectToggle} className={btnCls(isConnected ? 'danger' : 'primary')}>
            {isConnected ? (transport === 'mock' ? 'Exit Simulation' : 'Disconnect') : 'Connect'}
          </button>

          {/* Emergency Safe Button */}
          <button onClick={sendEmergencySafe} className={btnCls('danger')}>
            EMERGENCY SAFE
          </button>
        </div>
      </header>

      {/* ── In-Browser Simulation Active Banner ── */}
      {isConnected && transport === 'mock' && (
        <div className="bg-purple-950/70 border-b border-purple-800/80 px-6 py-1.5 flex items-center justify-between text-xs text-purple-200">
          <div className="flex items-center gap-2">
            <span className="flex h-2 w-2 rounded-full bg-purple-400 animate-ping" />
            <span className="font-bold tracking-wider uppercase text-[11px] text-purple-300">
              In-Browser Circuit Simulation Mode Active
            </span>
            <span className="text-purple-400/90 text-[11px] hidden md:inline">
              — Physical hardware bypassed. Real-time LM741 nodal transfer physics, KCL resistor attenuation, and ADS1115 ADC modeling active.
            </span>
          </div>
          <div className="flex items-center gap-2">
            <span className="text-[10px] bg-purple-900/90 border border-purple-600 px-2 py-0.5 rounded text-purple-200 font-mono">
              Driverless Simulation Engine
            </span>
          </div>
        </div>
      )}

      {/* ── Live Telemetry Cards Bar ── */}
      <section className="grid grid-cols-6 gap-3 px-6 py-4 border-b border-slate-800">
        <MetricCard label="Vout (Reconstructed)" value={telemetry.vout.toFixed(2)} unit="V" color="text-cyan-400"
          sub={telemetry.flags & FRAME_FLAGS.SATURATED ? 'SATURATED' : 'Linear region'} />
        <MetricCard label="AIN0 (Scaled Vout)" value={telemetry.ain0.toFixed(3)} unit="V" color="text-slate-300"
          sub="Attenuated via U2" />
        <MetricCard label="AIN1 (+Vin Node)" value={telemetry.ain1.toFixed(3)} unit="V" color="text-yellow-400"
          sub="Non-inverting input" />
        <MetricCard label="AIN2 (-Vin Node)" value={telemetry.ain2.toFixed(3)} unit="V" color="text-emerald-400"
          sub="Inverting / Virtual GND" />
        <MetricCard label="AIN3 (VoutAtten1)" value={telemetry.ain3 !== null ? telemetry.ain3.toFixed(3) : undefined} unit="V"
          color="text-purple-400" sub={telemetry.ain3 === null ? 'SUPPRESSED (Safe)' : 'Feedback tap'} />
        <MetricCard label="Operating Mode" value={mode} color="text-amber-400"
          sub={`Watchdog: ${isConnected ? 'OK (1 Hz)' : 'INACTIVE'}`} />
      </section>

      {/* ── Operational Topology Selector Bar ── */}
      <section className="flex items-center gap-2 px-6 py-2 border-b border-slate-800 bg-slate-900/50 flex-wrap">
        <span className="text-[10px] text-slate-600 mr-2">CIRCUIT TOPOLOGY:</span>
        {[
          ['INVERTING', 'Inverting Amp'],
          ['NON_INVERTING', 'Non-Inverting'],
          ['FOLLOWER', 'Follower'],
          ['OPEN_LOOP', 'Open-Loop'],
          ['COMPARATOR', 'Comparator'],
          ['SCHMITT_INV', 'Schmitt Trigger'],
          ['PRECISION_RECTIFIER', 'Precision Rect'],
          ['MANUAL', 'Manual'],
        ].map(([mKey, label]) => (
          <button
            key={mKey}
            disabled={!isConnected}
            onClick={() => setCircuitMode(mKey.toLowerCase())}
            className={clsx('text-[10px] font-bold px-3 py-1 rounded border uppercase transition',
              modeColor(mKey), 'disabled:opacity-30 disabled:cursor-not-allowed')}
          >
            {label}
          </button>
        ))}
      </section>

      {/* ── Main layout: Tabs + Console ── */}
      <div className="flex flex-1 overflow-hidden">
        {/* Left column: Tabs */}
        <div className="flex-1 flex flex-col overflow-auto">
          {/* Tab bar */}
          <div className="flex border-b border-slate-800 px-6 pt-3 gap-1">
            {tabs.map(t => (
              <button
                key={t.id}
                onClick={() => setActiveTab(t.id)}
                className={clsx('text-[11px] font-bold px-4 py-2 rounded-t border-b-2 transition',
                  activeTab === t.id
                    ? 'border-emerald-500 text-emerald-300 bg-slate-900'
                    : 'border-transparent text-slate-500 hover:text-slate-300')}
              >
                {t.label}
              </button>
            ))}
          </div>

          {/* Tab content */}
          <div className="flex-1 overflow-auto p-6">

            {/* ── TAB: Sweep & Plot ── */}
            {activeTab === 'sweep' && (
              <div className="space-y-6">
                <SectionHeader title="DC Transfer Characterization Sweep" />
                <div className="flex gap-4 items-end flex-wrap">
                  <button disabled={!isConnected || sweepRunning} onClick={sendSweep} className={btnCls('primary')}>
                    {sweepRunning ? 'Acquiring Sweep...' : 'Run Automated Sweep'}
                  </button>
                  <button disabled={sweepData.length === 0} onClick={() => setSweepData([])} className={btnCls('ghost')}>
                    Clear
                  </button>
                  <button disabled={sweepData.length === 0} onClick={exportCSV} className={btnCls('secondary')}>
                    Export CSV
                  </button>
                  <button disabled={sweepData.length === 0} onClick={exportJSON} className={btnCls('secondary')}>
                    Export JSON
                  </button>
                </div>

                {/* Transfer curve chart */}
                <SectionHeader title="Transfer Curve (Vout vs Vin)" badge={`${sweepData.length} pts`} />
                <div className="bg-slate-900 border border-slate-800 rounded-lg p-4 h-80">
                  {sweepData.length > 0 ? (
                    <Scatter data={sweepChartData} options={chartOptions('Vin (V)', 'Vout (V)')} />
                  ) : (
                    <div className="h-full flex items-center justify-center text-slate-700 text-sm">
                      No data — connect and run a DC sweep to plot transfer characteristics
                    </div>
                  )}
                </div>

                {/* Gain flatness chart */}
                <SectionHeader title="Gain vs Vin" badge="closed-loop" />
                <div className="bg-slate-900 border border-slate-800 rounded-lg p-4 h-64">
                  {sweepData.filter(p => Math.abs(p.vin) > 0.05).length > 0 ? (
                    <Scatter data={gainChartData} options={chartOptions('Vin (V)', 'Gain (Vout/Vin)')} />
                  ) : (
                    <div className="h-full flex items-center justify-center text-slate-700 text-sm">
                      Gain curve will plot alongside sweep points
                    </div>
                  )}
                </div>
              </div>
            )}

            {/* ── TAB: Gain Search & Signal Generators ── */}
            {activeTab === 'gain' && (
              <div className="space-y-6">
                <SectionHeader title="Automated Closed-Loop Gain Search" />
                <p className="text-[11px] text-slate-500 leading-relaxed">
                  Enter a target magnitude (|Av|). The firmware searches all level attenuator taps and feedback resistors
                  to minimize on-resistance offset error and apply the optimal combination.
                </p>

                <div className="grid grid-cols-2 gap-6">
                  {/* Gain Search Box */}
                  <div className="bg-slate-900 border border-slate-800 rounded-lg p-5 space-y-4">
                    <h3 className="text-xs font-bold text-slate-300 uppercase">Target Closed-Loop Gain</h3>
                    <div>
                      <label className="block text-[10px] text-slate-500 mb-1 uppercase">Target |Av|:</label>
                      <input
                        type="number"
                        step="0.5"
                        min="0.1"
                        max="1000"
                        value={targetGainInput}
                        onChange={e => setTargetGainInput(parseFloat(e.target.value) || 10.0)}
                        className={inputCls + ' w-full'}
                      />
                    </div>
                    <button disabled={!isConnected} onClick={sendApplyGain} className={btnCls('primary')}>
                      Find & Apply Resistor Taps
                    </button>
                    {gainResult.actual !== undefined && (
                      <div className="text-[11px] bg-slate-800/60 rounded p-3 space-y-1">
                        <div>Achievable Gain: <strong className="text-emerald-400">{gainResult.actual.toFixed(2)}x</strong></div>
                        <div>Error: <span className="text-amber-400">{gainResult.error_pct?.toFixed(1)}%</span></div>
                        <div>Selected Taps: Level B = CH{gainResult.lvl}, Rf = CH{gainResult.fb}</div>
                        {gainResult.sat && (
                          <div className="text-rose-400 font-bold mt-1">Warning: Predicted output saturation!</div>
                        )}
                      </div>
                    )}
                  </div>

                  {/* Signal Generator Controls */}
                  <div className="bg-slate-900 border border-slate-800 rounded-lg p-5 space-y-4">
                    <h3 className="text-xs font-bold text-slate-300 uppercase">Input Stimulus Configuration</h3>
                    <div>
                      <label className="block text-[10px] text-slate-500 mb-1 uppercase">Channel A Source (+Vin):</label>
                      <select
                        value={srcA}
                        onChange={e => sendSourceA(Number(e.target.value), lvlA)}
                        className={inputCls + ' w-full'}
                      >
                        {INPUT_MUX_CHANNELS_A.map(ch => (
                          <option key={ch.ch} value={ch.ch}>CH{ch.ch}: {ch.label} ({ch.description})</option>
                        ))}
                      </select>
                    </div>
                    <div>
                      <label className="block text-[10px] text-slate-500 mb-1 uppercase">Channel B Source (-Vin):</label>
                      <select
                        value={srcB}
                        onChange={e => sendSourceB(Number(e.target.value), lvlB)}
                        className={inputCls + ' w-full'}
                      >
                        {INPUT_MUX_CHANNELS_B.map(ch => (
                          <option key={ch.ch} value={ch.ch}>CH{ch.ch}: {ch.label} ({ch.description})</option>
                        ))}
                      </select>
                    </div>
                    <div>
                      <label className="block text-[10px] text-slate-500 mb-1 uppercase">
                        Custom B PWM Output (D10): {customBVal} ({(customBVal / 255.0 * 5.0).toFixed(2)}V)
                      </label>
                      <input
                        type="range"
                        min="0"
                        max="255"
                        value={customBVal}
                        onChange={e => sendCustomBPwm(Number(e.target.value))}
                        className="w-full"
                      />
                    </div>
                  </div>
                </div>
              </div>
            )}

            {/* ── TAB: Live Nodal Schematic ── */}
            {activeTab === 'schematic' && (
              <div className="space-y-6">
                <SectionHeader title="Live Nodal Circuit Topology" />
                <div className="bg-slate-900 border border-slate-800 rounded-lg p-6">
                  <div className="w-full h-80 flex items-center justify-center">
                    <svg viewBox="0 0 700 240" className="w-full h-full">
                      {/* LM741 Triangle */}
                      <polygon points="340,50 340,190 440,120" fill="#0f172a" stroke="#38bdf8" strokeWidth="2" />
                      <text x="360" y="125" fill="#f8fafc" fontSize="14" fontWeight="bold">LM741</text>
                      <text x="345" y="80" fill="#facc15" fontWeight="bold">+</text>
                      <text x="345" y="165" fill="#4ade80" fontWeight="bold">−</text>

                      {/* Rails */}
                      <line x1="390" y1="50" x2="390" y2="25" stroke="#f87171" strokeWidth="2" />
                      <text x="375" y="20" fill="#f87171">+15V</text>
                      <line x1="390" y1="190" x2="390" y2="215" stroke="#f87171" strokeWidth="2" />
                      <text x="375" y="230" fill="#f87171">−15V</text>

                      {/* Channel A (+Vin) */}
                      <line x1="100" y1="75" x2="340" y2="75" stroke="#facc15" strokeWidth="2" />
                      <rect x="30" y="60" width="70" height="30" rx="4" fill="#1e293b" stroke="#facc15" />
                      <text x="42" y="79" fill="#facc15">U7/U8</text>
                      <circle cx="280" cy="75" r="4" fill="#facc15" />
                      <text x="240" y="65" fill="#facc15">V+: {telemetry.ain1.toFixed(2)}V</text>

                      {/* Channel B (-Vin) */}
                      <line x1="100" y1="165" x2="340" y2="165" stroke="#4ade80" strokeWidth="2" />
                      <rect x="30" y="150" width="70" height="30" rx="4" fill="#1e293b" stroke="#4ade80" />
                      <text x="42" y="169" fill="#4ade80">U4/U6</text>
                      <circle cx="280" cy="165" r="4" fill="#4ade80" />
                      <text x="240" y="185" fill="#4ade80">V−: {telemetry.ain2.toFixed(2)}V</text>

                      {/* Vout */}
                      <line x1="440" y1="120" x2="560" y2="120" stroke="#22d3ee" strokeWidth="2" />
                      <circle cx="500" cy="120" r="4" fill="#22d3ee" />
                      <text x="475" y="110" fill="#22d3ee">Vout: {telemetry.vout.toFixed(2)}V</text>

                      {/* Feedback Loop */}
                      <path d="M 500,120 L 500,205 L 280,205 L 280,165" fill="none" stroke="#c084fc" strokeWidth="2" strokeDasharray="4" />
                      <rect x="350" y="195" width="80" height="24" rx="4" fill="#1e293b" stroke="#c084fc" />
                      <text x="360" y="211" fill="#c084fc">Rf (U9/U10)</text>

                      {/* Output Measurement */}
                      <line x1="560" y1="120" x2="560" y2="75" stroke="#38bdf8" strokeWidth="1.5" />
                      <rect x="530" y="50" width="60" height="25" rx="4" fill="#1e293b" stroke="#38bdf8" />
                      <text x="538" y="67" fill="#38bdf8">U2 Meas</text>
                      <line x1="590" y1="62" x2="630" y2="62" stroke="#38bdf8" strokeWidth="1.5" />
                      <rect x="630" y="45" width="60" height="35" rx="4" fill="#1e293b" stroke="#38bdf8" />
                      <text x="636" y="60" fill="#38bdf8" fontSize="10">ADS1115</text>
                      <text x="638" y="72" fill="#f8fafc" fontSize="9">AIN0</text>
                    </svg>
                  </div>
                </div>
              </div>
            )}

            {/* ── TAB: Manual Matrix ── */}
            {activeTab === 'manual' && (
              <div className="space-y-6">
                <SectionHeader title="Direct Multiplexer Addressing" />
                <div className="bg-slate-900 border border-slate-800 rounded-lg p-5 space-y-4">
                  <div className="grid grid-cols-2 gap-4">
                    <div>
                      <label className="block text-[10px] text-slate-500 mb-1 uppercase">Multiplexer Bank</label>
                      <select value={manualMux} onChange={e => setManualMux(e.target.value as any)} className={inputCls + ' w-full'}>
                        <option value="U4">U4 — Source Generator B (-Vin)</option>
                        <option value="U6">U6 — Level Attenuator B (-Vin)</option>
                        <option value="U7">U7 — Source Generator A (+Vin)</option>
                        <option value="U8">U8 — Level Attenuator A (+Vin)</option>
                        <option value="U2">U2 — Output Measurement Scaler</option>
                        <option value="U10">U10 — Feedback Route Mux</option>
                        <option value="U9">U9 — Feedback Resistor (Rf)</option>
                      </select>
                    </div>
                    <div>
                      <label className="block text-[10px] text-slate-500 mb-1 uppercase">Channel (0–7)</label>
                      <input
                        type="number" min={0} max={7} value={manualCh}
                        onChange={e => setManualCh(Math.min(7, Math.max(0, parseInt(e.target.value) || 0)))}
                        className={inputCls + ' w-full'}
                      />
                    </div>
                  </div>
                  <button disabled={!isConnected} onClick={sendManualRoute} className={btnCls('primary')}>
                    Assert Channel {manualCh} on {manualMux}
                  </button>
                </div>
              </div>
            )}

            {/* ── TAB: Calibration ── */}
            {activeTab === 'calibration' && (
              <div className="space-y-6">
                <SectionHeader title="EEPROM Calibration & Extracted Parameters" />
                <div className="bg-slate-900 border border-slate-800 rounded-lg p-5 space-y-4">
                  <button disabled={!isConnected} onClick={sendCalibrate} className={btnCls('primary')}>
                    Query EEPROM Calibration Record
                  </button>
                  <button disabled={!isConnected} onClick={() => send(JSON.stringify({ cmd: 'calib', action: 'save' }))} className={btnCls('secondary')}>
                    Commit Defaults to EEPROM
                  </button>
                </div>
              </div>
            )}

            {/* ── TAB: Pin Map ── */}
            {activeTab === 'pinmap' && (
              <div className="space-y-6">
                <SectionHeader title="Hardware Pin Allocation (Arduino Mega 2560)" />
                <div className="bg-slate-900 border border-slate-800 rounded-lg overflow-hidden">
                  <table className="w-full text-[11px]">
                    <thead>
                      <tr className="border-b border-slate-800 text-slate-500">
                        <th className="p-3 text-left">Peripheral</th>
                        <th className="p-3 text-left">S0</th>
                        <th className="p-3 text-left">S1</th>
                        <th className="p-3 text-left">S2</th>
                        <th className="p-3 text-left">Description</th>
                      </tr>
                    </thead>
                    <tbody>
                      {Object.entries(MEGA_PIN_MAP).map(([name, info]: any) => (
                        <tr key={name} className="border-b border-slate-800/50 hover:bg-slate-800/30">
                          <td className="p-3 text-emerald-400 font-bold">{name}</td>
                          <td className="p-3 text-slate-300 font-mono">{info.s0 ?? '—'}</td>
                          <td className="p-3 text-slate-300 font-mono">{info.s1 ?? '—'}</td>
                          <td className="p-3 text-slate-300 font-mono">{info.s2 ?? '—'}</td>
                          <td className="p-3 text-slate-500">{info.note}</td>
                        </tr>
                      ))}
                    </tbody>
                  </table>
                </div>
              </div>
            )}

            {/* ── TAB: Protocol ── */}
            {activeTab === 'protocol' && (
              <div className="space-y-6">
                <SectionHeader title="JSON-RPC Command & Event Specification" />
                <p className="text-[11px] text-slate-500">
                  All transactions operate in newline-delimited JSON across USB Serial0 and ESP32 WebSocket at 115200 baud.
                </p>
                <div className="bg-slate-900 border border-slate-800 rounded-lg p-4 font-mono text-[11px] space-y-2">
                  <div>{"{\"cmd\":\"hello\"}"} → Handshake & versioning</div>
                  <div>{"{\"cmd\":\"get_status\"}"} → Live telemetry & node voltages</div>
                  <div>{"{\"cmd\":\"set_mode\",\"mode\":\"inverting\"}"} → Safe state transition</div>
                  <div>{"{\"cmd\":\"set_gain\",\"gain\":10.0}"} → Automated resistor tap search</div>
                  <div>{"{\"cmd\":\"sweep\",\"start_lvl\":0,\"end_lvl\":7}"} → DC transfer sweep</div>
                  <div>{"{\"cmd\":\"safe\"}"} → Immediate hardware safety isolation</div>
                  <div>{"{\"cmd\":\"ping\"}"} → Watchdog refresh heartbeat (1 Hz)</div>
                </div>
              </div>
            )}
          </div>
        </div>

        {/* ── Right column: Serial console ── */}
        <div className="w-96 flex flex-col border-l border-slate-800 bg-slate-950">
          <div className="flex items-center justify-between px-4 py-2 border-b border-slate-800 bg-slate-900/50">
            <span className="text-[10px] font-bold uppercase text-slate-400 tracking-wider">Communication Log</span>
            <div className="flex gap-2">
              <span className="text-[10px] text-slate-600">{logs.length} lines</span>
              <button onClick={clearLogs} className="text-[10px] text-slate-600 hover:text-slate-400 transition">Clear</button>
            </div>
          </div>
          <div className="flex-1 overflow-y-auto p-3 space-y-0.5 text-[10px] font-mono">
            {logs.map(log => {
              const tsStr = formatTs(log.ts % 86400000);
              const color = log.type === 'tx' ? 'text-sky-400'
                : log.type === 'error' ? 'text-rose-400'
                : log.type === 'system' ? 'text-amber-400/70'
                : 'text-slate-400';
              const prefix = log.type === 'tx' ? '->' : log.type === 'rx' ? '←' : log.type === 'error' ? '!' : '·';
              return (
                <div key={log.id} className={`flex gap-2 leading-relaxed ${color}`}>
                  <span className="text-slate-700 shrink-0">{tsStr}</span>
                  <span className="shrink-0">{prefix}</span>
                  <span className="break-all">{log.raw}</span>
                </div>
              );
            })}
            <div ref={consoleEndRef} />
          </div>
          {/* Manual send */}
          <div className="p-3 border-t border-slate-800">
            <ManualSendBox onSend={send} disabled={!isConnected} />
          </div>
        </div>
      </div>
    </main>
  );
}

// ─── Manual Send Box Component ─────────────────────────────────────────────────
function ManualSendBox({ onSend, disabled }: { onSend: (s: string) => void; disabled: boolean }) {
  const [val, setVal] = useState('');
  const submit = () => {
    const trimmed = val.trim();
    if (!trimmed) return;
    onSend(trimmed);
    setVal('');
  };
  return (
    <div className="flex gap-2">
      <input
        value={val}
        onChange={e => setVal(e.target.value)}
        onKeyDown={e => e.key === 'Enter' && !disabled && submit()}
        placeholder='{"cmd":"ping"}'
        disabled={disabled}
        className="flex-1 bg-slate-900 border border-slate-700 text-slate-200 rounded px-2 py-1.5 text-[10px] font-mono focus:outline-none focus:border-emerald-500 disabled:opacity-30"
      />
      <button
        onClick={submit}
        disabled={disabled || !val.trim()}
        className="text-[10px] font-bold px-3 py-1.5 bg-emerald-700 hover:bg-emerald-600 text-white rounded disabled:opacity-30 transition"
      >
        Send
      </button>
    </div>
  );
}
