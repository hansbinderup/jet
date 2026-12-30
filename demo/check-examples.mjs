// Loads and evaluates every sandbox example with the generated jet.js, so a
// language change that breaks an example fails CI.
// Usage: node demo/check-examples.mjs [path/to/jet.js]
import { readdirSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { SANDBOX_FUNCTIONS } from "./functions.js";

const root = resolve(import.meta.dirname, "..");
const runtime = resolve(process.argv[2] ?? join(root, "dist/js/jet.js"));
const { Program, Functions, JetError, JetRuntimeError } = await import(pathToFileURL(runtime).href);
const functions = new Functions();
for (const [name, { sig, fn }] of Object.entries(SANDBOX_FUNCTIONS)) functions.add(name, sig, fn);

const dir = join(root, "demo/examples");
const failures = [];
const files = readdirSync(dir).filter((f) => f.endsWith(".json")).sort();
for (const file of files) {
  const ex = JSON.parse(readFileSync(join(dir, file), "utf8"));
  // Examples in the "Errors" category are meant to fail; the rest must evaluate.
  const expect = ex.category === "Errors" ? (file.includes("load") ? "load" : "runtime") : "ok";
  let got;
  try {
    for (const f of ex.functions ?? []) if (!SANDBOX_FUNCTIONS[f]) throw new Error(`unknown sandbox function '${f}'`);
    const out = new Program(ex.program, { functions }).evaluate(ex.inputs);
    got = "ok";
    if (expect === "ok") console.log(`${file}: ${JSON.stringify(out)}`);
  } catch (e) {
    got = e instanceof JetError ? "load" : e instanceof JetRuntimeError ? "runtime" : "crash";
    if (got !== expect) failures.push(`${file}: ${e.name}: ${e.message}`);
    else console.log(`${file}: expected ${got} error: ${e.message}`);
    continue;
  }
  if (got !== expect) failures.push(`${file}: expected a ${expect} error, but it evaluated`);
}
console.log(`\n${files.length - failures.length}/${files.length} examples behave as expected`);
for (const f of failures) console.log(`FAIL ${f}`);
process.exit(failures.length ? 1 : 0);
