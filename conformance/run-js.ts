// Runs the conformance suite against the compiler, the JS runtime and the JS generator.
// Usage: node conformance/run-js.ts [filter]
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { compile } from "../compiler/src/compile.ts";
import { evaluate } from "../targets/js/runtime.js";
import { generateJs } from "../targets/js/generator.ts";
import { loadSuites, Report, same, type Suite } from "./suite.ts";

const report = new Report();
const dir = mkdtempSync(join(tmpdir(), "jet-js-"));

try {
  for (const suite of loadSuites(process.argv[2])) await runSuite(suite);
} finally {
  rmSync(dir, { recursive: true, force: true });
}
process.exit(report.print("js"));

async function runSuite(suite: Suite) {
  let ir;
  try {
    ir = compile(suite.program);
  } catch (e) {
    const msg = (e as Error).message;
    if (suite.compile_error && msg.includes(suite.compile_error)) return report.ok();
    return report.fail(`${suite.file}: compile: ${msg}`);
  }
  if (suite.compile_error) return report.fail(`${suite.file}: expected compile error '${suite.compile_error}'`);

  // Round-trip through JSON so runtimes see exactly what they would receive over the wire.
  const wireIr = JSON.parse(JSON.stringify(ir));
  const modPath = join(dir, suite.file.replace(/\.json$/, ".mjs"));
  writeFileSync(modPath, generateJs(ir, { name: suite.file }));
  const generated = await import(pathToFileURL(modPath).href);

  const engines: [string, (inputs: Record<string, unknown>) => unknown][] = [
    ["runtime", (inputs) => evaluate(wireIr, inputs)],
    ["generated", (inputs) => generated.evaluate(inputs)],
  ];
  for (const c of suite.cases ?? []) {
    for (const [engine, run] of engines) {
      const where = `${suite.file} [${c.name}] (${engine})`;
      let out;
      try {
        out = run(structuredClone(c.inputs));
      } catch (e) {
        if (c.error && (e as Error).name === "JetRuntimeError") report.ok();
        else report.fail(`${where}: threw ${(e as Error).name}: ${(e as Error).message}`);
        continue;
      }
      if (c.error) report.fail(`${where}: expected an error, got ${JSON.stringify(out)}`);
      else if (!same(out, c.outputs)) report.fail(`${where}: expected ${JSON.stringify(c.outputs)}, got ${JSON.stringify(out)}`);
      else report.ok();
    }
  }
}
