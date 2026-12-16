// Each acquisition gets a fresh worker and a private ngspice virtual filesystem.
export async function solve(create, deck) {
  const messages = [];
  const log = (s) => {
    if (messages.length < 100) messages.push(s);
  };
  const m = await create({ print: log, printErr: log });
  // ngspice reads Linux memory metadata before analysis. Supply it in Emscripten MEMFS.
  m.FS.writeFile(
    "/proc/meminfo",
    "MemTotal:       4096000 kB\nMemFree:        2048000 kB\nMemAvailable:   2048000 kB\n",
  );
  m.FS.writeFile("/bench.cir", deck);
  const args = ["ngspice", "-b", "/bench.cir"];
  const argv = m.stackAlloc((args.length + 1) * 4);
  args.forEach((arg, i) => {
    m.HEAPU32[argv / 4 + i] = m.stringToUTF8OnStack(arg);
  });
  m.HEAPU32[argv / 4 + args.length] = 0;
  try {
    m._main(args.length, argv);
  } catch (e) {
    if (!(e instanceof m.ExitStatus)) throw e;
  }
  const output = {};
  for (const file of m.FS.readdir("/").filter((f) => f.endsWith(".dat"))) {
    output[file.split(".")[0]] = m.FS.readFile("/" + file, { encoding: "utf8" })
      .trim()
      .split("\n")
      .map((line) => line.trim().split(/\s+/).map(Number));
  }
  return { output, messages };
}
if (typeof self !== "undefined") {
  self.onmessage = async ({ data }) => {
    try {
      const { default: create } = await import("/engine/ngspice.js");
      const { output, messages } = await solve(create, data);
      if (
        !output.trace?.length ||
        messages.some((s) =>
          /simulation\(s\) aborted|timestep too small/i.test(s),
        )
      )
        throw Error(
          "Solver could not converge. Reduce drive or load capacitance.",
        );
      self.postMessage({ output });
    } catch (e) {
      self.postMessage({ error: e.message });
    }
  };
}
