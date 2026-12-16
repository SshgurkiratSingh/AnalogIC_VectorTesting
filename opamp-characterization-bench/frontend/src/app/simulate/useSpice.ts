import { useEffect, useMemo, useState } from "react";
import type { Parameters } from "@/utils/opamp";
import { deck, acquisition, type Tables } from "@/utils/spice";

export function useSpice(p: Parameters, active: boolean, seed: number) {
  const netlist = active ? deck(p) : "";
  const [record, setRecord] = useState<{
    netlist: string;
    output?: Tables;
    error?: string;
  }>();
  useEffect(() => {
    if (!netlist) return;
    let worker: Worker | undefined, timeout: ReturnType<typeof setTimeout>;
    const start = setTimeout(() => {
      const finish = (payload: { output?: Tables; error?: string }) => {
        clearTimeout(timeout);
        worker?.terminate();
        setRecord({ netlist, ...payload });
      };
      worker = new Worker("/solve.mjs", { type: "module" });
      worker.onmessage = (e) => finish(e.data);
      worker.onerror = () =>
        finish({ error: "Unable to load ngspice. Retry or use Fast mode." });
      timeout = setTimeout(
        () =>
          finish({
            error:
              "Acquisition timed out. Try a shorter window or lower capacitance.",
          }),
        15000,
      );
      worker.postMessage(netlist);
    }, 220);
    return () => {
      clearTimeout(start);
      clearTimeout(timeout);
      worker?.terminate();
    };
  }, [netlist]);
  return useMemo(() => {
    if (!active || record?.netlist !== netlist) return {};
    if (!record.output) return { error: record.error };
    try {
      return { capture: acquisition(record.output, p, seed) };
    } catch (e) {
      return { error: String(e) };
    }
  }, [active, record, netlist, p, seed]);
}
