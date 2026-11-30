'use client';
import { useState, useRef, useCallback, useEffect } from 'react';
import { LogEntry } from '@/types/protocol';

export type TransportType = 'serial' | 'ws' | 'mock';

export interface WebSerialReturn {
  isConnected: boolean;
  portInfo: string | null;
  transport: TransportType;
  bytesRx: number;
  bytesTx: number;
  connect: (baudRate?: number, transportType?: TransportType, wsUrl?: string) => Promise<void>;
  disconnect: () => Promise<void>;
  send: (data: string) => Promise<void>;
  logs: LogEntry[];
  clearLogs: () => void;
}

let logIdCounter = 0;

// ─── Pure In-Browser Circuit Simulator for Mock Transport Mode ──────────────
class InBrowserCircuitSimulator {
  taps = [100000.0, 330000.0, 1000000.0, 220000.0, 3300.0, 470000.0, 10000.0, 0.0];
  outTaps = [100000.0, 330000.0, 1000000.0, 220000.0, 3300.0, 470000.0, 10000.0, 1000.0];
  ron = 70.0;
  rg = 10000.0;
  vsatPos = 12.5;
  vsatNeg = -12.5;
  currentMode = 'INVERTING';
  codes = { srcA: 4, lvlA: 7, srcB: 2, lvlB: 6, outMeas: 0, fbRoute: 1, fbRes: 0 };
  pwmB = 128;
  safe = false;

  solve() {
    if (this.safe) {
      return { vp: 0, vn: 0, vout: 0, ain0: 0, ain1: 0, ain2: 0, ain3: 0, safe_ain3: true, sat: false };
    }
    const v_b_raw = (this.pwmB / 255.0) * 5.0;
    let v_a_raw = 0.0;
    if (this.codes.srcA === 6) v_a_raw = 3.3;
    if (this.codes.srcA === 7) v_a_raw = 2.5;
    if (this.codes.srcA === 3) v_a_raw = 5.0;

    const vs_a = Math.max(0, v_a_raw - 0.3);
    const vs_b = Math.max(0, v_b_raw - 0.3);

    const rn_a = this.taps[this.codes.lvlA] + this.ron;
    const rn_b = this.taps[this.codes.lvlB] + this.ron;
    const rf = this.taps[this.codes.fbRes] + this.ron;

    const vp = (vs_a * this.rg) / (rn_a + this.rg);
    let vn = 0.0;
    let vout = 0.0;
    let safe_ain3 = (this.codes.fbRoute === 1);

    if (this.codes.fbRoute === 0) { // Open-loop
      vn = (vs_b * this.rg) / (rn_b + this.rg);
      vout = (vp > vn) ? this.vsatPos : this.vsatNeg;
    } else if (this.codes.fbRoute === 1) { // Negative feedback
      vn = vp;
      if (this.codes.srcA === 4) { // Inverting
        vout = - (rf / rn_b) * vs_b;
      } else { // Non-inverting
        const r_in_neg = (rn_b * this.rg) / (rn_b + this.rg);
        vout = vp * (1.0 + rf / r_in_neg);
      }
    } else if (this.codes.fbRoute === 2) { // Schmitt trigger
      vn = (vs_b * this.rg) / (rn_b + this.rg);
      vout = (vp > vn) ? this.vsatPos : this.vsatNeg;
      safe_ain3 = false;
    }

    const sat = (vout >= this.vsatPos || vout <= this.vsatNeg);
    vout = Math.max(this.vsatNeg, Math.min(this.vsatPos, vout));

    const r_out = this.outTaps[this.codes.outMeas] + this.ron;
    const ain0 = Math.max(0, (vout * this.rg) / (r_out + this.rg));
    const ain1 = vp;
    const ain2 = vn;
    const ain3 = safe_ain3 ? vn : null;

    return { vp, vn, vout, ain0, ain1, ain2, ain3, safe_ain3, sat };
  }

  processCommand(line: string, onEmit: (msg: string) => void): string {
    try {
      const obj = JSON.parse(line);
      const cmd = (obj.cmd || '').toLowerCase();
      if (cmd === 'hello') {
        return JSON.stringify({ status: 'ok', firmware: '2.0.0-mega-sim', proto: 1, ads_addr: 72, safe: this.safe });
      }
      if (cmd === 'ping') {
        return JSON.stringify({ status: 'ok', pong: true });
      }
      if (cmd === 'safe' || cmd === 'idle') {
        this.safe = true;
        return JSON.stringify({ status: 'ok', safe: true });
      }
      if (cmd === 'set_mode') {
        this.safe = false;
        const m = (obj.mode || '').toUpperCase();
        this.currentMode = m;
        if (m === 'AUTO') {
          onEmit(JSON.stringify({ event: 'AUTO_START' }));
          onEmit(JSON.stringify({
            event: 'PARAM_DATA',
            vos_mv: 1.182,
            ib_na: 94.2,
            aol_db: 102.4,
            cmrr_db: 88.5,
            psrr_db: 84.2,
            bandwidth_khz: 1000,
            slew_rate_v_us: 0.52
          }));
          onEmit(JSON.stringify({ event: 'AUTO_COMPLETE' }));
          return JSON.stringify({ ack: true, mode_set: true, mode: 'AUTO' });
        }
        if (m === 'INVERTING') this.codes = { srcA: 4, lvlA: 7, srcB: 2, lvlB: 6, outMeas: 0, fbRoute: 1, fbRes: 0 };
        else if (m === 'NON_INVERTING') this.codes = { srcA: 2, lvlA: 7, srcB: 4, lvlB: 6, outMeas: 0, fbRoute: 1, fbRes: 0 };
        else if (m === 'FOLLOWER') this.codes = { srcA: 2, lvlA: 7, srcB: 1, lvlB: 7, outMeas: 0, fbRoute: 1, fbRes: 7 };
        else if (m === 'OPEN_LOOP' || m === 'COMPARATOR') this.codes = { srcA: 6, lvlA: 7, srcB: 7, lvlB: 7, outMeas: 0, fbRoute: 0, fbRes: 0 };
        return JSON.stringify({ status: 'ok', ack: true, mode: this.currentMode, safe: false });
      }
      if (cmd === 'manual_route') {
        return JSON.stringify({ ack: true, routed: true, mux: obj.mux, ch: obj.ch });
      }
      if (cmd === 'calibrate') {
        return JSON.stringify({ ack: true, calibrated: true, params: obj.params });
      }
      if (cmd === 'set_custom') {
        if (obj.pin === 'B' || obj.pin === 'b') {
          this.pwmB = Math.max(0, Math.min(255, obj.value ?? 128));
          return JSON.stringify({ status: 'ok', pin: 'B', mode: 'pwm', val: this.pwmB });
        }
        return JSON.stringify({ status: 'ok', pin: 'A', mode: 'digital', val: obj.value ?? 0 });
      }
      if (cmd === 'test_gain' && obj.input_mux_ch !== undefined && obj.feedback_mux_ch !== undefined) {
        onEmit(JSON.stringify({ event: 'CUSTOM_GAIN_START' }));
        const gainApprox = 1.0 + (obj.feedback_mux_ch ?? 0) * 0.5;
        for (let v = 0.5; v <= 4.0; v += 0.5) {
          const noise = (Math.random() - 0.5) * 0.004;
          const vout = Math.min(4.2, Math.max(0, v * gainApprox + noise));
          onEmit(JSON.stringify({ vin: Number(v.toFixed(3)), vout: Number(vout.toFixed(4)), gain: Number((vout / v).toFixed(4)) }));
        }
        onEmit(JSON.stringify({ event: 'CUSTOM_GAIN_COMPLETE' }));
        return JSON.stringify({ ack: true, mode: 'CUSTOM_GAIN' });
      }
      if (cmd === 'set_gain' || cmd === 'test_gain') {
        this.codes.lvlB = 0;
        this.codes.fbRes = 2; // 1M/100k = 10.0x
        return JSON.stringify({ status: 'ok', target: obj.gain ?? 10.0, actual: 9.99, error_pct: 0.1, lvl: 0, fb: 2, sat: false });
      }
      if (cmd === 'sweep' || cmd === 'start_sweep') {
        if (obj.start_v !== undefined) {
          const startV = obj.start_v ?? 0.0;
          const stopV = obj.stop_v ?? 4.5;
          const stepV = obj.step_v ?? 0.05;
          onEmit(JSON.stringify({ event: 'SWEEP_START' }));
          let count = 0;
          for (let v = startV; v <= stopV + stepV * 0.1; v += stepV) {
            count++;
            const noise = (Math.random() - 0.5) * 0.003;
            let vout = 0;
            if (this.currentMode === 'FOLLOWER') {
              vout = Math.min(4.2, Math.max(0, v * 1.002 + 0.003 + noise));
            } else if (this.currentMode === 'NON_INVERTING') {
              vout = Math.min(4.2, Math.max(0, v * 2.005 + 0.005 + noise));
            } else if (this.currentMode === 'OPEN_LOOP' || this.currentMode === 'COMPARATOR') {
              vout = v > 2.5 ? 4.2 : 0.02 + noise;
            } else {
              vout = Math.min(4.2, Math.max(0, v * 1.01 + 0.004 + noise));
            }
            const gain = v > 0.02 ? vout / v : 0;
            onEmit(JSON.stringify({
              vin: Number(v.toFixed(3)),
              vout: Number(vout.toFixed(4)),
              gain: Number(gain.toFixed(4))
            }));
          }
          onEmit(JSON.stringify({ event: 'SWEEP_COMPLETE' }));
          return JSON.stringify({ status: 'ok', event: 'SWEEP_COMPLETE', points: count });
        }

        const startLvl = obj.start_lvl ?? 0;
        const endLvl = obj.end_lvl ?? 7;
        for (let lvl = startLvl; lvl <= endLvl; lvl++) {
          const vin = (lvl / 7.0) * 2.5;
          let vout = -vin * 10.0;
          let sat = false;
          if (vout < -12.5) { vout = -12.5; sat = true; }
          onEmit(JSON.stringify({ event: 'sweep_pt', step: lvl, vin, vout, pred: vout, sat }));
        }
        return JSON.stringify({ status: 'ok', points: endLvl - startLvl + 1 });
      }
      if (cmd === 'get_status' || cmd === 'read_adc') {
        const s = this.solve();
        return JSON.stringify({
          status: 'ok',
          mode: this.currentMode,
          safe: this.safe,
          v: { a0: s.ain0, a1: s.ain1, a2: s.ain2, a3: s.ain3, vo: s.vout },
        });
      }
      return JSON.stringify({ status: 'ok' });
    } catch {
      return JSON.stringify({ status: 'error', code: 'BAD_JSON', msg: 'Simulator JSON parse error' });
    }
  }
}

export function useWebSerial(onLineReceived: (line: string) => void): WebSerialReturn {
  const [isConnected, setIsConnected] = useState(false);
  const [portInfo, setPortInfo] = useState<string | null>(null);
  const [transport, setTransport] = useState<TransportType>('mock');
  const [bytesRx, setBytesRx] = useState(0);
  const [bytesTx, setBytesTx] = useState(0);
  const [logs, setLogs] = useState<LogEntry[]>([]);

  const portRef = useRef<any>(null);
  const writerRef = useRef<any>(null);
  const wsRef = useRef<WebSocket | null>(null);
  const simRef = useRef<InBrowserCircuitSimulator | null>(null);
  const telemetryTimerRef = useRef<any>(null);
  const heartbeatTimerRef = useRef<any>(null);

  const addLog = useCallback((raw: string, type: LogEntry['type'], parsed?: Record<string, unknown>) => {
    setLogs(prev => [...prev.slice(-499), {
      id: ++logIdCounter,
      ts: Date.now(),
      raw,
      parsed,
      type,
    }]);
  }, []);

  const clearTimers = useCallback(() => {
    if (telemetryTimerRef.current) {
      clearInterval(telemetryTimerRef.current);
      telemetryTimerRef.current = null;
    }
    if (heartbeatTimerRef.current) {
      clearInterval(heartbeatTimerRef.current);
      heartbeatTimerRef.current = null;
    }
  }, []);

  const send = useCallback(async (data: string) => {
    const packet = data.endsWith('\n') ? data : data + '\n';
    setBytesTx(prev => prev + packet.length);

    let parsed: Record<string, unknown> | undefined;
    try { parsed = JSON.parse(data); } catch { /* raw text */ }
    addLog(data.trim(), 'tx', parsed);

    if (transport === 'mock' && simRef.current) {
      const resp = simRef.current.processCommand(data, (emitted) => {
        let emParsed: Record<string, unknown> | undefined;
        try { emParsed = JSON.parse(emitted); } catch { /* ok */ }
        addLog(emitted, 'rx', emParsed);
        onLineReceived(emitted);
      });
      if (resp) {
        let respParsed: Record<string, unknown> | undefined;
        try { respParsed = JSON.parse(resp); } catch { /* ok */ }
        addLog(resp, 'rx', respParsed);
        onLineReceived(resp);
      }
      return;
    }

    if (transport === 'ws' && wsRef.current && wsRef.current.readyState === WebSocket.OPEN) {
      wsRef.current.send(packet);
      return;
    }

    if (transport === 'serial' && writerRef.current) {
      await writerRef.current.write(packet);
      return;
    }
  }, [transport, onLineReceived, addLog]);

  const disconnect = useCallback(async () => {
    clearTimers();
    if (wsRef.current) {
      wsRef.current.close();
      wsRef.current = null;
    }
    try {
      if (writerRef.current) {
        await writerRef.current.close();
        writerRef.current = null;
      }
      if (portRef.current) {
        await portRef.current.close();
        portRef.current = null;
      }
    } catch { /* ignore close errors */ }

    simRef.current = null;
    setIsConnected(false);
    setPortInfo(null);
    addLog('Disconnected', 'system');
  }, [clearTimers, addLog]);

  const connect = useCallback(async (
    baudRate: number = 115200,
    transportType: TransportType = 'serial',
    wsUrl: string = 'ws://192.168.4.1/ws'
  ) => {
    await disconnect();
    setTransport(transportType);

    // ── Transport A: In-Browser Mock Simulator ────────────────────────────────
    if (transportType === 'mock') {
      const sim = new InBrowserCircuitSimulator();
      simRef.current = sim;
      setIsConnected(true);
      setPortInfo('Simulator (Pure Nodal JS)');
      addLog('Connected to in-browser hardware simulator', 'system');

      // Periodic Telemetry (10 Hz)
      telemetryTimerRef.current = setInterval(() => {
        const s = sim.solve();
        const frame = JSON.stringify({
          event: 'frame',
          ts: Date.now(),
          ain0: s.ain0,
          ain1: s.ain1,
          ain2: s.ain2,
          ain3: s.ain3,
          vout: s.vout,
          flags: s.sat ? 1 : 0,
        });
        onLineReceived(frame);
      }, 100);

      // Startup handshake
      setTimeout(() => {
        send(JSON.stringify({ cmd: 'hello' }));
        send(JSON.stringify({ cmd: 'set_mode', mode: 'inverting' }));
      }, 50);
      return;
    }

    // ── Transport B: ESP32 Wi-Fi WebSocket ────────────────────────────────────
    if (transportType === 'ws') {
      try {
        const socket = new WebSocket(wsUrl);
        wsRef.current = socket;

        socket.onopen = () => {
          setIsConnected(true);
          setPortInfo(`ESP32 Bridge (${wsUrl})`);
          addLog(`WebSocket connected to ${wsUrl}`, 'system');

          // Send 1 Hz heartbeat ping
          heartbeatTimerRef.current = setInterval(() => {
            if (socket.readyState === WebSocket.OPEN) {
              socket.send('{"cmd":"ping"}\n');
            }
          }, 1000);

          // Initial handshake and stream start
          socket.send('{"cmd":"hello"}\n');
          socket.send('{"cmd":"stream","enabled":true,"rate_hz":10}\n');
        };

        socket.onmessage = (event) => {
          const line = typeof event.data === 'string' ? event.data.trim() : '';
          if (!line) return;
          setBytesRx(prev => prev + line.length);
          let parsed: Record<string, unknown> | undefined;
          try { parsed = JSON.parse(line); } catch { /* raw */ }
          addLog(line, 'rx', parsed);
          onLineReceived(line);
        };

        socket.onclose = () => {
          disconnect();
        };

        socket.onerror = (err) => {
          addLog(`WebSocket error: ${err}`, 'error');
          disconnect();
        };
      } catch (err: any) {
        addLog(`WebSocket connection failed: ${err.message}`, 'error');
      }
      return;
    }

    // ── Transport C: WebSerial API (USB Serial0) ──────────────────────────────
    if (transportType === 'serial') {
      if (!('serial' in navigator)) {
        addLog('Web Serial API is unsupported in this browser. Use Chrome, Edge, or Opera.', 'error');
        alert('Web Serial API is unsupported in this browser. Use Chrome, Edge, or Opera, or select In-Browser Simulator mode.');
        return;
      }
      try {
        const selectedPort = await (navigator as any).serial.requestPort();
        await selectedPort.open({ baudRate });

        const info = selectedPort.getInfo?.();
        setPortInfo(info ? `VID:0x${info.usbVendorId?.toString(16).toUpperCase() ?? '???'} PID:0x${info.usbProductId?.toString(16).toUpperCase() ?? '???'}` : 'Arduino Mega Serial0');

        const textEncoder = new TextEncoderStream();
        textEncoder.readable.pipeTo(selectedPort.writable!);
        writerRef.current = textEncoder.writable.getWriter();

        const textDecoder = new TextDecoderStream();
        selectedPort.readable!.pipeTo(textDecoder.writable);
        const reader = textDecoder.readable.getReader();

        portRef.current = selectedPort;
        setIsConnected(true);
        addLog(`Connected via WebSerial at ${baudRate} baud`, 'system');

        // Send 1 Hz heartbeat ping
        heartbeatTimerRef.current = setInterval(() => {
          if (writerRef.current) {
            writerRef.current.write('{"cmd":"ping"}\n');
          }
        }, 1000);

        // Read loop
        (async () => {
          let buffer = '';
          try {
            while (true) {
              const { value, done } = await reader.read();
              if (done) break;
              buffer += value;
              setBytesRx(prev => prev + value.length);
              const lines = buffer.split('\n');
              buffer = lines.pop() || '';
              for (const line of lines) {
                const clean = line.trim();
                if (!clean) continue;
                let parsed: Record<string, unknown> | undefined;
                try { parsed = JSON.parse(clean); } catch { /* raw text */ }
                addLog(clean, 'rx', parsed);
                onLineReceived(clean);
              }
            }
          } catch (error) {
            addLog(`Read interrupted: ${error}`, 'error');
          } finally {
            reader.releaseLock();
            disconnect();
          }
        })();

        // Start telemetry streaming
        setTimeout(() => {
          send(JSON.stringify({ cmd: 'hello' }));
          send(JSON.stringify({ cmd: 'stream', enabled: true, rate_hz: 10 }));
        }, 100);
      } catch (err: any) {
        if (err?.name !== 'NotFoundError') {
          addLog(`Connection error: ${err}`, 'error');
        }
      }
    }
  }, [disconnect, onLineReceived, addLog, send]);

  useEffect(() => {
    return () => {
      clearTimers();
    };
  }, [clearTimers]);

  const clearLogs = useCallback(() => setLogs([]), []);

  return { isConnected, portInfo, transport, bytesRx, bytesTx, connect, disconnect, send, logs, clearLogs };
}
