import { test } from "node:test";
import assert from "node:assert/strict";
import { POST } from "../src/app/api/chat/route.ts";
import { execute, probe } from "../src/utils/benchTools.ts";
import { initial } from "../src/utils/opamp.ts";
const base = { p: initial, engine: "spice", seed: 1, view: "Scope" };
test("edits are atomic, resettable and restricted to available controls", () => {
  const next = execute(base, "configure", {
    circuit: "inv",
    rf: 50,
    temp: 85,
    view: "Noise",
  });
  assert.equal(next.p.temp, 85);
  assert.equal(base.p.temp, 25);
  assert.equal(execute(next, "configure", { circuit: "rect" }).view, "Scope");
  assert.deepEqual(execute(next, "reset", {}), base);
  for (const args of [
    { temp: 200 },
    { cycles: 1.5 },
    { engine: "fast", temp: 80 },
    { rf: "20" },
    { wave: "unknown" },
    { view: "Noise", circuit: "rect" },
    { frequency: NaN },
    { constructor: 0 },
    JSON.parse('{"__proto__":{}}'),
  ]) {
    assert.throws(() => execute(base, "configure", args));
  }
  assert.throws(() => execute(base, "send_serial", {}));
});
const request = (body, origin = "http://localhost:3000") =>
  new Request("http://localhost:3000/api/chat", {
    method: "POST",
    headers: {
      host: "localhost:3000",
      origin,
      "content-type": "application/json",
      "x-deepseek-key": "test-key",
    },
    body: JSON.stringify(body),
  });
test("route relays a tool result and returns only public Markdown", async (t) => {
  const call = {
    type: "function",
    id: "id_1",
    function: { name: "configure", arguments: '{"rf":90}' },
  };
  const body = {
    history: [{ role: "user", content: "Set gain to ten" }],
    context: base,
    rounds: [],
  };
  const fetch = t.mock.method(globalThis, "fetch", async (url, init) => {
    assert.equal(url, "https://api.deepseek.com/chat/completions");
    assert.equal(init.headers.Authorization, "Bearer test-key");
    const { messages, tools } = JSON.parse(init.body);
    assert.equal(tools.length, 3);
    const last = messages.at(-1);
    if (last.role === "tool") {
      assert.equal(last.tool_call_id, "id_1");
      assert.equal(JSON.parse(last.content).gain, 10);
      assert.equal(messages.at(-2).tool_calls[0].id, call.id);
    }
    return Response.json({
      choices: [
        {
          message:
            last.role === "tool"
              ? { content: "**10 V/V**", reasoning_content: "hidden" }
              : { tool_calls: [call] },
        },
      ],
    });
  });
  assert.equal(
    (await POST(request(body, "https://other.invalid"))).status,
    403,
  );
  assert.deepEqual(await (await POST(request(body))).json(), { calls: [call] });
  body.rounds = [{ calls: [call], result: { gain: 10 } }];
  assert.deepEqual(await (await POST(request(body))).json(), {
    text: "**10 V/V**",
  });
  assert.equal(fetch.mock.callCount(), 2);
});
test("plot probes report the nearest actual sample with its unit and reject extrapolation", () => {
  const data = [
    {
      name: "Magnitude",
      unit: "dB",
      points: [
        { x: 950, y: 12 },
        { x: 1010, y: 11.9 },
      ],
    },
  ];
  assert.deepEqual(probe(data, 1000), [
    { name: "Magnitude", unit: "dB", x: 1010, y: 11.9 },
  ]);
  assert.deepEqual(probe(data, 2000).range, [950, 1010]);
  assert.throws(() => execute(base, "measure", { x: "1000" }));
});
