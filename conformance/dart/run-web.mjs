// Runs the conformance suite against the generated Dart runtime compiled to JavaScript and to
// WebAssembly, in Node.js, from the repository root. Flutter web compiles apps in these two ways.
//
//     node conformance/dart/run-web.mjs [--write-bytecode DIR]
//
// The bytecode goes to DIR/js and DIR/wasm.
import { execFileSync } from "node:child_process";
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { createRequire } from "node:module";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const at = process.argv.indexOf("--write-bytecode");
const bytecode = at < 0 ? null : process.argv[at + 1];
const build = resolve("build/dart-web");
mkdirSync(build, { recursive: true });

const cases = {};
for (const f of readdirSync("conformance/cases").filter((f) => f.endsWith(".json")).sort()) {
  cases[f] = readFileSync(join("conformance/cases", f), "utf8");
}
globalThis.self ??= globalThis;
globalThis.jetCases = JSON.stringify(cases);

const run = {
  // -O4 as `flutter build web` uses: it leaves out type checks, which the runtime must not rely on.
  js() {
    const out = join(build, "suite.cjs");
    execFileSync("dart", ["compile", "js", "-O4", "--no-source-maps", "-o", out, "conformance/dart/web.dart"]);
    createRequire(import.meta.url)(out);
  },
  async wasm() {
    const out = join(build, "suite.wasm");
    execFileSync("dart", ["compile", "wasm", "-o", out, "conformance/dart/web.dart"]);
    const { compile } = await import(pathToFileURL(join(build, "suite.mjs")).href);
    const app = await compile(readFileSync(out));
    (await app.instantiate({})).invokeMain();
  },
};

for (const [how, start] of Object.entries(run)) {
  const dir = bytecode && join(bytecode, how);
  if (dir) mkdirSync(dir, { recursive: true });
  globalThis.jetBytecode = (name, bytes) => { if (dir) writeFileSync(join(dir, `${name}.jetb`), bytes); };
  const done = new Promise((r) => { globalThis.jetDone = r; });
  await start();
  if (!(await done)) process.exitCode = 1;
}
