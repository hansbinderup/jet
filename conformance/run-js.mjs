// Runs the conformance suite against the generated JavaScript runtime.
// Usage: node conformance/run-js.mjs [path/to/jet.js] [filter] [--write-bytecode DIR] [--target PRESET]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const root = resolve(import.meta.dirname, "..");
const args = process.argv.slice(2);
const flag = (name) => {
  const i = args.indexOf(name);
  return i < 0 ? undefined : args.splice(i, 2)[1];
};
const writeDir = flag("--write-bytecode");
const targetName = flag("--target") ?? "full";
const runtime = resolve(args[0] ?? join(root, "dist/js/jet.js"));
const filter = args[1];
const { Program, JetError, JetRuntimeError, validate } = await import(pathToFileURL(runtime).href);
const { toBytecode, TARGETS } = await import(pathToFileURL(join(runtime, "../bytecode.js")).href);
const target = TARGETS[targetName];
if (!target) throw new Error(`--target: expected full, numeric or minimal, got ${targetName}`);
if (writeDir) mkdirSync(writeDir, { recursive: true });
let compiled = 0;
const notCompiled = [];

const FETCH_URL = "https://api.example/items";
const FETCH_RESPONSE = {
  data: {
    items: [{ name: "apple", price: 10.5, tags: ["fruit"] }, { name: "bread", price: 2, tags: [] }],
    count: 2,
    next: null,
  },
};

// Test host functions; see conformance/README.md.
const TEST_FUNCTIONS = {
  matches: { sig: "string, string -> bool", fn: ([s, re]) => new RegExp(re).test(s) },
  limit: { sig: "double, double, double -> double", fn: ([x, lo, hi]) => Math.min(Math.max(x, lo), hi) },
  total_qty: { sig: "list<Item> -> int", fn: ([items]) => items.reduce((s, i) => s + i.qty, 0) },
  point: { sig: "int, int -> Point", fn: ([x, y]) => ({ x, y }) },
  bad_result: { sig: "int -> int", fn: () => "oops" },
  boom: { sig: "int -> int", fn: () => { throw new Error("boom"); } },
  fetch: { sig: "string -> json", fn: ([url]) => (url === FETCH_URL ? structuredClone(FETCH_RESPONSE) : { error: "not found" }) },
  count_keys: { sig: "json -> int", fn: ([j]) => (Array.isArray(j) ? j.length : Object.keys(j).length) },
};

/** Deep equality where numbers compare by value (3 == 3.0). */
function same(a, b) {
  if (Array.isArray(a) || Array.isArray(b)) {
    return Array.isArray(a) && Array.isArray(b) && a.length === b.length && a.every((x, i) => same(x, b[i]));
  }
  if (a && b && typeof a === "object" && typeof b === "object") {
    const ka = Object.keys(a), kb = Object.keys(b);
    return ka.length === kb.length && ka.every((k) => same(a[k], b[k]));
  }
  return a === b;
}

/** Compares validate() output with the suite's expectation; returns a reason, or undefined if it matches. */
function checkProblems(suite, problems) {
  const show = JSON.stringify(problems);
  if (suite.problems) {
    if (problems.length !== suite.problems.length) return `expected ${suite.problems.length} problems, got ${show}`;
    for (const [i, want] of suite.problems.entries()) {
      const got = problems[i];
      for (const key of ["code", "path", "line", "column", "hint"]) {
        if (got[key] !== want[key]) return `problem ${i}: expected ${key} ${JSON.stringify(want[key])}, got ${show}`;
      }
      if (want.message !== undefined && !got.message.includes(want.message)) return `problem ${i}: expected message containing '${want.message}', got ${show}`;
    }
    return undefined;
  }
  if (suite.compile_error) {
    const hit = problems.some((p) => `${p.path}: ${p.message}`.includes(suite.compile_error) || p.message.includes(suite.compile_error));
    return hit ? undefined : `expected a problem containing '${suite.compile_error}', got ${show}`;
  }
  return problems.length ? `expected no problems, got ${show}` : undefined;
}

let passed = 0;
const failures = [];
const dir = join(root, "conformance/cases");
for (const file of readdirSync(dir).filter((f) => f.endsWith(".json") && (!filter || f.includes(filter))).sort()) {
  const suite = JSON.parse(readFileSync(join(dir, file), "utf8"));
  const functions = Object.fromEntries((suite.functions ?? []).map((f) => [f, TEST_FUNCTIONS[f]]));
  const source = suite.source ?? suite.program;  // "source": raw text, for invalid JSON

  // validate() must agree with loading: no problems for a good program, the listed ones otherwise.
  const problems = validate(source, { functions });
  const vproblem = checkProblems(suite, problems);
  if (vproblem) {
    failures.push(`${file}: validate: ${vproblem}`);
    continue;
  }
  if (suite.problems) {
    passed++;
    continue;
  }

  let program;
  try {
    program = new Program(source, { functions });
  } catch (e) {
    if (suite.compile_error && e instanceof JetError && e.message.includes(suite.compile_error)) passed++;
    else failures.push(`${file}: load: ${e.name}: ${e.message}`);
    continue;
  }
  if (suite.compile_error) {
    failures.push(`${file}: expected load error containing '${suite.compile_error}'`);
    continue;
  }
  if (writeDir) {
    try {
      writeFileSync(join(writeDir, file.replace(/\.json$/, ".jetb")), toBytecode(source, { functions, target }));
      compiled++;
    } catch (e) {
      if (e instanceof JetError && e.code === "unsupported") notCompiled.push(`${file}: ${e.message}`);
      else failures.push(`${file}: toBytecode: ${e.code ?? e.name}: ${e.message}`);
    }
  }
  for (const c of suite.cases) {
    const where = `${file} [${c.name}]`;
    let out;
    try {
      out = program.evaluate(structuredClone(c.inputs));
    } catch (e) {
      if (c.error && e instanceof JetRuntimeError) passed++;
      else failures.push(`${where}: threw ${e.name}: ${e.message}`);
      continue;
    }
    if (c.error) failures.push(`${where}: expected an error, got ${JSON.stringify(out)}`);
    else if (!same(out, c.outputs)) failures.push(`${where}: expected ${JSON.stringify(c.outputs)}, got ${JSON.stringify(out)}`);
    else passed++;
  }
}
for (const f of failures) console.log(`FAIL ${f}`);
console.log(`js: ${passed} passed, ${failures.length} failed`);
if (writeDir) console.log(`bytecode: ${compiled} programs compiled to ${writeDir}, ${notCompiled.length} not supported by micro-jet`);
process.exit(failures.length ? 1 : 0);
