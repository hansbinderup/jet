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
const { Program, JetError, JetRuntimeError, validate, VERSION } = await import(pathToFileURL(runtime).href);
const { toBytecode, Target } = await import(pathToFileURL(join(runtime, "../bytecode.js")).href);
const target = Target[targetName];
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

/** A JetError must carry the same problems as validate(), and be the first of them. */
function checkError(e, problems) {
  if (!(e instanceof JetError)) return `threw ${e.name}: ${e.message}`;
  const shape = ({ code, message, path, line, column, hint }) => ({ code, path, line, column, hint, message });
  const first = shape(e), want = shape(problems[0]);
  if (!first.message.endsWith(want.message)) return `threw '${first.message}', expected the first problem, '${want.message}'`;
  if (JSON.stringify({ ...first, message: "" }) !== JSON.stringify({ ...want, message: "" })) {
    return `threw ${JSON.stringify(first)}, expected the first problem, ${JSON.stringify(want)}`;
  }
  const all = e.problems.map((p) => `${p.path} ${p.code}`).join(), wanted = problems.map((p) => `${p.path} ${p.code}`).join();
  return all === wanted ? undefined : `threw the problems ${all}, expected ${wanted}`;
}

/** The names a program gives must be the ones it declares, in order. */
function checkNames(program, rules) {
  const got = JSON.stringify([program.inputNames, program.outputNames]);
  const want = JSON.stringify([Object.keys(rules.inputs ?? {}), rules.outputs]);
  return got === want ? undefined : `expected the names ${want}, got ${got}`;
}

/** "work" in a case: evaluating passes with that as its limit, and not with one less. */
function checkWork({ work }, inputs, load) {
  if (work === undefined) return undefined;
  try {
    load(work).evaluate(inputs);
  } catch (e) {
    return `with ${work} as its limit: ${e.message}`;
  }
  if (work === 0) return undefined;
  try {
    load(work - 1).evaluate(inputs);
  } catch (e) {
    return e instanceof JetRuntimeError && e.message.includes(`more work than its limit of ${work - 1}`) ? undefined : `with ${work - 1} as its limit: ${e.message}`;
  }
  return `passes with ${work - 1} as its limit too`;
}

let passed = 0;
const failures = [];
const dir = join(root, "conformance/cases");
for (const file of readdirSync(dir).filter((f) => f.endsWith(".json") && (!filter || f.includes(filter))).sort()) {
  const suite = JSON.parse(readFileSync(join(dir, file), "utf8"));
  const functions = Object.fromEntries((suite.functions ?? []).map((f) => [f, TEST_FUNCTIONS[f]]));
  for (const [name, { sig, returns }] of Object.entries(suite.fixed_functions ?? {})) functions[name] = { sig, fn: () => structuredClone(returns) };
  const source = suite.source ?? suite.program;  // "source": raw text, for invalid JSON

  for (const { name, sig, error } of suite.bad_functions ?? []) {
    try {
      new Program(source, { functions: { [name]: { sig, fn: () => null } } });
      failures.push(`${file}: function '${name}', '${sig}': expected a load error`);
    } catch (e) {
      const want = `function '${name}': ${error}`;
      if (e instanceof JetError && e.code === "invalid_function" && e.message.includes(want)) passed++;
      else failures.push(`${file}: function '${name}', '${sig}': expected invalid_function, ${want}, got ${e.code ?? e.name}, ${e.message}`);
    }
  }

  // validate() must agree with loading: no problems for a good program, the listed ones otherwise.
  const problems = validate(typeof source === "string" ? source : JSON.stringify(source), { functions });
  const vproblem = checkProblems(suite, problems) ?? checkProblems(suite, validate(source, { functions }));
  if (vproblem) {
    failures.push(`${file}: validate: ${vproblem}`);
    continue;
  }

  // Load from text and, unless the case is about the text, from the parsed program.
  let program;
  try {
    program = new Program(typeof source === "string" ? source : JSON.stringify(source), { functions });
    if (typeof source !== "string") program = new Program(source, { functions });
  } catch (e) {
    const why = problems.length ? checkError(e, problems) : `threw ${e.name}: ${e.message}`;
    if (why) failures.push(`${file}: load: ${why}`);
    else passed++;
    continue;
  }
  if (problems.length) {
    failures.push(`${file}: expected a load error, ${problems[0].message}`);
    continue;
  }
  const names = checkNames(program, suite.program);
  if (names) failures.push(`${file}: ${names}`);
  if (suite.program.jet !== VERSION) failures.push(`${file}: VERSION is ${VERSION}, the program says ${suite.program.jet}`);
  if (writeDir) {
    try {
      writeFileSync(join(writeDir, file.replace(/\.json$/, ".jetb")), toBytecode(source, { functions, target }));
      compiled++;
    } catch (e) {
      if (e instanceof JetError && e.code === "unsupported") notCompiled.push(`${file}: ${e.message}`);
      else failures.push(`${file}: toBytecode: ${e.code ?? e.name}: ${e.message}`);
    }
  }
  // Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
  const runs = suite.cases.flatMap((c) => (c.inputs_text !== undefined
    ? [[c, "text", c.inputs_text]]
    : [[c, "values", structuredClone(c.inputs)], [c, "text", JSON.stringify(c.inputs)]]));
  for (const [c, how, inputs] of runs) {
    const where = `${file} [${c.name}] (${how})`;
    let out;
    try {
      out = program.evaluate(inputs);
    } catch (e) {
      if (c.error && e instanceof JetRuntimeError) passed++;
      else failures.push(`${where}: threw ${e.name}: ${e.message}`);
      continue;
    }
    if (c.error) failures.push(`${where}: expected an error, got ${JSON.stringify(out)}`);
    else if (!same(out, c.outputs)) failures.push(`${where}: expected ${JSON.stringify(c.outputs)}, got ${JSON.stringify(out)}`);
    else {
      const why = checkWork(c, inputs, (maxWork) => new Program(source, { functions, maxWork }));
      if (why) failures.push(`${where}: ${why}`);
      else passed++;
    }
  }
}
for (const f of failures) console.log(`FAIL ${f}`);
console.log(`js: ${passed} passed, ${failures.length} failed`);
if (writeDir) console.log(`bytecode: ${compiled} programs compiled to ${writeDir}, ${notCompiled.length} not supported by micro-jet`);
process.exit(failures.length ? 1 : 0);
