// Validates a Jet rule, evaluates it on sample inputs and prints a sandbox link.
//
// Usage (from the repository root):
//   node .claude/skills/jet-rules/scripts/check.mjs RULE.json [INPUTS.json] [options]
//
// RULE.json is a Jet program, or a sandbox example ({ "program": ..., "inputs": ... }).
// Options:
//   --sandbox-functions   register the sandbox host functions (matches, fetch)
//   --functions FILE      register host functions by signature only, from a JSON
//                         object such as { "lookup": "string -> json" }; enough to
//                         validate, but calling one while evaluating is an error
//
// Exit code 0 when the rule loads (and evaluates, if inputs were given), 1 otherwise.
import { existsSync, readFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const root = resolve(import.meta.dirname, "../../../..");
const SANDBOX = "https://hansbinderup.github.io/jet/";

const args = process.argv.slice(2);
const files = [];
let sandboxFunctions = false;
let sigFile = null;
for (let i = 0; i < args.length; i++) {
  if (args[i] === "--sandbox-functions") sandboxFunctions = true;
  else if (args[i] === "--functions") sigFile = args[++i];
  else files.push(args[i]);
}
if (files.length < 1 || files.length > 2) {
  console.error("usage: check.mjs RULE.json [INPUTS.json] [--sandbox-functions] [--functions FILE]");
  process.exit(2);
}

const runtime = join(root, "dist/js/jet.js");
if (!existsSync(runtime)) {
  execFileSync("python3", [join(root, "generator/generate.py"), "js"], { stdio: "inherit" });
}
const { Program, Functions, validate, JetRuntimeError } = await import(pathToFileURL(runtime).href);

const readJson = (path) => JSON.parse(readFileSync(path, "utf8"));
let program = readJson(files[0]);
let inputs = files[1] ? readJson(files[1]) : undefined;
if (program.program) {
  inputs ??= program.inputs;
  program = program.program;
}

const functions = new Functions();
if (sandboxFunctions) {
  const { SANDBOX_FUNCTIONS } = await import(pathToFileURL(join(root, "demo/functions.js")).href);
  for (const [name, { sig, fn }] of Object.entries(SANDBOX_FUNCTIONS)) functions.add(name, sig, fn);
}
if (sigFile) {
  for (const [name, sig] of Object.entries(readJson(sigFile))) {
    functions.add(name, sig, () => { throw new Error(`host function '${name}' is only declared, not implemented`); });
  }
}

const problems = validate(program, { functions });
if (problems.length) {
  console.log("Load problems:");
  for (const p of problems) {
    const at = p.line ? `${p.path}, line ${p.line}, column ${p.column}` : p.path;
    console.log(`  [${p.code}] ${at}: ${p.message}${p.hint ? ` (${p.hint})` : ""}`);
  }
  process.exit(1);
}
console.log("Loads: no problems.");

let failed = false;
if (inputs !== undefined) {
  try {
    const out = new Program(program, { functions }).evaluate(inputs);
    console.log("Outputs:\n" + JSON.stringify(out, null, 2));
  } catch (e) {
    if (!(e instanceof JetRuntimeError)) throw e;
    console.log(`Runtime error: ${e.message}`);
    failed = true;
  }
}

// The sandbox shares the editor text, so the program and inputs go in as JSON strings.
const text = (v) => JSON.stringify(v, null, 2);
const hash = Buffer.from(JSON.stringify({ p: text(program), i: text(inputs ?? {}) }), "utf8").toString("base64url");
console.log(`Sandbox: ${SANDBOX}#s=${hash}`);
process.exit(failed ? 1 : 0);
