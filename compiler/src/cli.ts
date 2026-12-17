#!/usr/bin/env node
import { readFileSync, writeFileSync } from "node:fs";
import { compile } from "./compile.ts";
import { JetError } from "./errors.ts";
import { generators } from "./generators.ts";

const USAGE = `usage:
  jet check <program.jet.json>                       type-check only
  jet compile <program.jet.json> [-o out.ir.json]    emit IR (for runtimes)
  jet gen <target> <program.jet.json> [-o file]      emit source; targets: ${Object.keys(generators).join(", ")}
  jet run <program.jet.json> <inputs.json>           evaluate with the JS runtime`;

async function main(argv: string[]): Promise<number> {
  const outIdx = argv.indexOf("-o");
  const out = outIdx >= 0 ? argv[outIdx + 1] : undefined;
  const args = outIdx >= 0 ? argv.filter((_, i) => i !== outIdx && i !== outIdx + 1) : argv;
  const [cmd, ...rest] = args;

  const load = (path: string | undefined) => {
    if (!path) throw new Error(USAGE);
    return compile(JSON.parse(readFileSync(path, "utf8")));
  };
  const emit = (text: string) => (out ? writeFileSync(out, text) : process.stdout.write(text));

  switch (cmd) {
    case "check":
      load(rest[0]);
      return 0;
    case "compile":
      emit(JSON.stringify(load(rest[0]), null, 2) + "\n");
      return 0;
    case "gen": {
      const gen = generators[rest[0]];
      if (!gen) throw new Error(`unknown target '${rest[0]}'\n${USAGE}`);
      emit(gen(load(rest[1]), { name: out ? baseName(out) : baseName(rest[1] ?? "program") }));
      return 0;
    }
    case "run": {
      const ir = load(rest[0]);
      if (!rest[1]) throw new Error(USAGE);
      const { evaluate } = await import("../../targets/js/runtime.js");
      emit(JSON.stringify(evaluate(ir, JSON.parse(readFileSync(rest[1], "utf8"))), null, 2) + "\n");
      return 0;
    }
    default:
      process.stderr.write(USAGE + "\n");
      return cmd === undefined || cmd === "help" || cmd === "--help" ? 0 : 2;
  }
}

/** `path/to/shipping.jet.json` -> `shipping` */
function baseName(path: string): string {
  return path.replace(/^.*[\\/]/, "").replace(/\..*$/, "") || "program";
}

main(process.argv.slice(2)).then(
  (code) => process.exit(code),
  (e) => {
    process.stderr.write((e instanceof JetError ? `error: ${e.message}` : String(e instanceof Error ? e.message : e)) + "\n");
    process.exit(1);
  },
);
