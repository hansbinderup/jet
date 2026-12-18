// Benchmarks the JavaScript runtime on bench/cases with mitata.
// Usage: node --expose-gc bench/js/bench.mjs [--json out.json] [--runtime path/to/jet.js] [filter]
import { readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { parseArgs } from "node:util";
import { bench, do_not_optimize, run } from "mitata";

const root = resolve(import.meta.dirname, "../..");
const { values: args, positionals } = parseArgs({
  allowPositionals: true,
  options: { json: { type: "string" }, runtime: { type: "string" } },
});
const filter = positionals[0];
const { Program } = await import(pathToFileURL(resolve(args.runtime ?? join(root, "dist/js/jet.js"))).href);
if (typeof globalThis.gc !== "function") console.warn("warning: run with --expose-gc for steadier memory numbers");

/** Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id". */
function scaled(c) {
  const inputs = structuredClone(c.inputs);
  for (const [key, n] of Object.entries(c.scale ?? {})) {
    const src = inputs[key];
    inputs[key] = Array.from({ length: n }, (_, i) => {
      const item = { ...src[i % src.length] };
      if (typeof item.id === "number") item.id += Math.floor(i / src.length) * src.length;
      return item;
    });
  }
  return inputs;
}

/** Deep equality where numbers compare with a small relative tolerance (sums may round differently). */
function close(a, b) {
  if (typeof a === "number" && typeof b === "number") return a === b || Math.abs(a - b) <= 1e-9 * Math.max(Math.abs(a), Math.abs(b));
  if (Array.isArray(a) || Array.isArray(b)) return Array.isArray(a) && Array.isArray(b) && a.length === b.length && a.every((x, i) => close(x, b[i]));
  if (a && b && typeof a === "object" && typeof b === "object") {
    const ka = Object.keys(a);
    return ka.length === Object.keys(b).length && ka.every((k) => close(a[k], b[k]));
  }
  return a === b;
}

const cases = readdirSync(join(root, "bench/cases"))
  .filter((f) => f.endsWith(".json") && (!filter || f.includes(filter)))
  .sort()
  .map((f) => JSON.parse(readFileSync(join(root, "bench/cases", f), "utf8")));

const labels = new Map(); // mitata name -> { case, phase }
for (const c of cases) {
  const text = JSON.stringify(c.program);
  const inputs = scaled(c);
  const program = new Program(text);
  const got = program.evaluate(inputs);
  if (!close(got, c.outputs)) throw new Error(`${c.name}: outputs differ from the case file:\n  got  ${JSON.stringify(got)}\n  want ${JSON.stringify(c.outputs)}`);

  const add = (phase, fn) => {
    const name = `${c.name} ${phase}`;
    labels.set(name, { case: c.name, phase });
    bench(name, fn).gc("inner");
  };
  add("load", () => do_not_optimize(new Program(text)));
  add("evaluate", () => do_not_optimize(program.evaluate(inputs)));
}

const report = await run({ format: process.env.CI ? "markdown" : "mitata" });
if (args.json) {
  const results = [];
  for (const b of report.benchmarks) {
    const stats = b.runs[0]?.stats;
    const label = labels.get(b.alias);
    if (!stats || !label) continue;
    results.push({ ...label, ns: stats.avg, p50_ns: stats.p50, heap_bytes: stats.heap?.avg ?? null });
  }
  writeFileSync(args.json, JSON.stringify({ runtime: "js", node: process.version, results }, null, 2) + "\n");
}
