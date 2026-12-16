import { test } from "node:test";
import assert from "node:assert/strict";
import create from "@o.z/ngspice-wasm";
import { solve } from "../public/solve.mjs";
import { deck, acquisition } from "../src/utils/spice.ts";
import { initial } from "../src/utils/opamp.ts";

async function run(options = {}) {
  const p = { ...initial, ...options };
  const { output } = await solve(create, deck(p));
  return acquisition(output, p, 1);
}
test("ngspice: gain, bandwidth, density and measured output", async () => {
  const a = await run();
  assert.ok(Math.abs(a.gain - 5) < 0.01);
  assert.ok(a.bandwidth > 140000 && a.bandwidth < 250000);
  assert.ok(a.max > 4.9 && a.max < 5.1);
  const density = a.noise[0].points.find((r) => r.x === 1000).y / a.gain;
  assert.ok(density > 20 && density < 40);
  assert.ok(a.noiseRms > 0);
});
test("ngspice: temperature, compensation and noise traces", async () => {
  const dc = { wave: "DC", amplitude: 0 };
  const cold = await run(dc),
    hot = await run({ ...dc, temp: 85 });
  assert.ok(hot.mean > cold.mean + 0.001);
  assert.ok(cold.max > cold.min);
  const slow = await run({ cc: 80 });
  assert.ok(slow.bandwidth < cold.bandwidth * 0.6);
});
test("ngspice: square slew and switching branches", async () => {
  const square = await run({ wave: "Square", frequency: 10000 });
  assert.ok(square.rise > 0.35 && square.rise < 0.8);
  const schmitt = await run({ circuit: "schmitt", amplitude: 5 });
  assert.ok(
    schmitt.dc[0].points[250].y > 10 && schmitt.dc[1].points[250].y < -10,
  );
});
