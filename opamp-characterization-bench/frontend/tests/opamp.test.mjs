import test from "node:test";
import assert from "node:assert/strict";
import { initial, simulate, circuits, waves } from "../src/utils/opamp.ts";

const run = (settings) => simulate({ ...initial, ...settings });
function near(v, target, tolerance = 0.001) {
  assert.ok(Math.abs(v - target) < tolerance, `${v} vs ${target}`);
}
test("linear gain, offset, RMS and pole", () => {
  const a = run({});
  near(a.gain, 5);
  near(a.rms, 5 / Math.sqrt(2));
  near(a.mean, 0.0078, 1e-5);
  near(a.bandwidth, 200005);
  near(run({ circuit: "inv" }).gain, -4);
  const buffer = run({ circuit: "buffer", amplitude: 0.01, frequency: 1e6 });
  near(buffer.max, 0.001 + 0.01 / Math.sqrt(2), 1e-5);
  const index = buffer.ac[0].points.findIndex((p) => p.x === 1e6);
  near(buffer.ac[0].points[index].y, -3.0103);
  near(buffer.ac[1].points[index].y, -45);
});
test("asymmetric rails, load current and slew", () => {
  const a = run({ positive: 10, amplitude: 5 });
  assert.equal(a.max, 9);
  assert.equal(a.min, -14);
  assert.ok(a.clipping);
  const b = run({ load: 0.1 });
  assert.equal(b.max, 2.5);
  assert.ok(b.currentLimited);
  const c = run({ frequency: 50000, amplitude: 2 });
  near(c.peakSlope, 0.5);
  assert.ok(c.slewing);
});
test("comparator, rectification and opposite Schmitt sweep branches", () => {
  assert.equal(run({ wave: "DC", offset: -1, circuit: "open" }).max, -14);
  assert.equal(run({ circuit: "rect" }).min, 0);
  const s = run({ circuit: "schmitt", amplitude: 5 });
  near(s.upper - s.lower, 5.6);
  assert.equal(s.dc[0].points[500].y, 14);
  assert.equal(s.dc[1].points[500].y, -14);
  assert.equal(s.ac.length, 0);
});
test("all waveforms and topologies have bounded traces", () => {
  for (const circuit of Object.keys(circuits))
    for (const wave of waves) {
      const s = run({
        circuit,
        wave,
        frequency: 1e6,
        rf: 99,
        rin: 1,
        gain: 100,
      });
      assert.ok(s.scope[1].points.every(({ y }) => y >= s.lo && y <= s.hi));
      assert.ok(Number.isFinite(s.gain));
    }
});
