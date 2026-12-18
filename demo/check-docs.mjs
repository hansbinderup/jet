// Loads every Jet rule in the docs pages (demo/docs.json) with the generated jet.js, so the
// docs can't show a rule that doesn't work. A ```json block with "steps" is a rule; a
// following ```json inputs block is evaluated with it. Mark a rule that is meant to fail
// to load with ```json load-error.
// Usage: node demo/check-docs.mjs [path/to/jet.js]
import { readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const root = resolve(import.meta.dirname, "..");
const runtime = resolve(process.argv[2] ?? join(root, "dist/js/jet.js"));
const { Program, JetError } = await import(pathToFileURL(runtime).href);

const config = JSON.parse(readFileSync(join(root, "demo/docs.json"), "utf8"));
const files = [...new Set(config.sections.flatMap((s) => s.pages.map((p) => p.file)))];
const failures = [];
let count = 0;
for (const file of files) {
  const text = readFileSync(join(root, file), "utf8");
  const blocks = [...text.matchAll(/^```json[ \t]*([\w-]*)[ \t]*\n([\s\S]*?)^```/gm)].map((m) => ({ meta: m[1], src: m[2], line: text.slice(0, m.index).split("\n").length }));
  for (const [k, b] of blocks.entries()) {
    let program;
    try { program = JSON.parse(b.src); } catch { continue; }      // a fragment, not a whole rule
    if (!program || typeof program !== "object" || !program.steps) continue;
    count++;
    const where = `${file}:${b.line}`;
    const next = blocks[k + 1];
    const inputs = next?.meta === "inputs" ? JSON.parse(next.src) : null;
    try {
      const p = new Program(program);
      if (b.meta === "load-error") { failures.push(`${where}: marked load-error, but it loads`); continue; }
      if (inputs) console.log(`${where}: ${JSON.stringify(p.evaluate(inputs))}`);
      else console.log(`${where}: loads`);
    } catch (e) {
      if (b.meta === "load-error" && e instanceof JetError) console.log(`${where}: expected load error: ${e.message}`);
      else failures.push(`${where}: ${e.name}: ${e.message}`);
    }
  }
}
console.log(`\n${count - failures.length}/${count} docs rules behave as expected`);
for (const f of failures) console.log(`FAIL ${f}`);
process.exit(failures.length ? 1 : 0);
