import { check, type Scope } from "./checker.ts";
import { JetError } from "./errors.ts";
import { type Field, IR_VERSION, type Program } from "./ir.ts";
import { KEYWORDS } from "./lexer.ts";
import { parseExpression } from "./parser.ts";
import { isRecord, parseType, type Type } from "./types.ts";

export const LANGUAGE_VERSION = "0.1";
const NAME = /^[A-Za-z_][A-Za-z0-9_]*$/;
const TOP_KEYS = new Set(["jet", "types", "inputs", "steps", "outputs", "description"]);

/** Compile a Jet program (parsed JSON) to IR. Throws JetError on the first problem. */
export function compile(program: unknown): Program {
  const p = asObject(program, "program");
  for (const k of Object.keys(p)) {
    if (!TOP_KEYS.has(k)) throw new JetError(`unknown key '${k}'`).at("program");
  }
  if (p.jet !== LANGUAGE_VERSION) {
    throw new JetError(`expected "jet": "${LANGUAGE_VERSION}"`).at("program");
  }

  const names = new Set<string>();
  const declare = (name: string, where: string) => {
    if (!NAME.test(name) || KEYWORDS.has(name)) throw new JetError(`invalid name '${name}'`).at(where);
    if (names.has(name)) throw new JetError(`'${name}' is declared more than once`).at(where);
    names.add(name);
  };

  // Records: declare all names first so records can refer to each other.
  const typesObj = p.types === undefined ? {} : asObject(p.types, "types");
  const recordNames = new Set(Object.keys(typesObj));
  for (const name of recordNames) declare(name, `types.${name}`);
  const records: Record<string, Field[]> = {};
  for (const [name, fields] of Object.entries(typesObj)) {
    const where = `types.${name}`;
    records[name] = Object.entries(asObject(fields, where)).map(([f, ts]) => {
      if (!NAME.test(f) || KEYWORDS.has(f)) throw new JetError(`invalid field name '${f}'`).at(where);
      return { name: f, type: typeAt(ts, recordNames, `${where}.${f}`) };
    });
  }
  checkRecordCycles(records);

  const scope: Scope = { records, inputs: new Map(), steps: new Map() };
  const inputs: Program["inputs"] = [];
  for (const [name, spec] of Object.entries(p.inputs === undefined ? {} : asObject(p.inputs, "inputs"))) {
    const where = `inputs.${name}`;
    declare(name, where);
    if (typeof spec !== "string") throw new JetError("expected a type string, e.g. \"int\" or \"bool = false\"").at(where);
    const eq = spec.indexOf("=");
    const type = typeAt(eq < 0 ? spec : spec.slice(0, eq), recordNames, where);
    const input: Program["inputs"][number] = { name, type };
    if (eq >= 0) {
      const src = spec.slice(eq + 1);
      const offset = eq + 1;
      try {
        input.default = check(parseExpression(src), { ...scope, constantOnly: true }, type);
      } catch (e) {
        if (e instanceof JetError && e.pos !== undefined) e.pos += offset;
        throw wrap(e, where);
      }
    }
    scope.inputs.set(name, type);
    inputs.push(input);
  }

  const steps: Program["steps"] = [];
  const stepsObj = asObject(p.steps, "steps");
  for (const [name, src] of Object.entries(stepsObj)) {
    const where = `steps.${name}`;
    declare(name, where);
    if (typeof src !== "string") throw new JetError("expected an expression string").at(where);
    let expr;
    try {
      expr = check(parseExpression(src), scope);
    } catch (e) {
      throw wrap(e, where);
    }
    scope.steps.set(name, expr.t);
    steps.push({ name, type: expr.t, expr });
  }

  if (!Array.isArray(p.outputs)) throw new JetError("expected a list of names").at("outputs");
  const seen = new Set<string>();
  const outputs = p.outputs.map((o, i) => {
    const where = `outputs[${i}]`;
    if (typeof o !== "string") throw new JetError("expected a name").at(where);
    if (seen.has(o)) throw new JetError(`'${o}' is listed twice`).at(where);
    seen.add(o);
    const type = scope.steps.get(o) ?? scope.inputs.get(o);
    if (!type) throw new JetError(`unknown name '${o}'`).at(where);
    return { name: o, type };
  });

  return { jet_ir: IR_VERSION, records, inputs, steps, outputs };
}

function typeAt(src: unknown, records: Set<string>, where: string): Type {
  if (typeof src !== "string") throw new JetError("expected a type string").at(where);
  try {
    return parseType(src, records);
  } catch (e) {
    throw wrap(e, where);
  }
}

/** A record containing itself (directly or through other records) could never be constructed. */
function checkRecordCycles(records: Record<string, Field[]>) {
  const state = new Map<string, "visiting" | "done">();
  const visit = (name: string, path: string[]) => {
    if (state.get(name) === "done") return;
    if (state.get(name) === "visiting") {
      throw new JetError(`record cycle: ${[...path, name].join(" -> ")}`).at(`types.${name}`);
    }
    state.set(name, "visiting");
    for (const f of records[name]) if (isRecord(f.type)) visit(f.type.record, [...path, name]);
    state.set(name, "done");
  };
  for (const name of Object.keys(records)) visit(name, []);
}

function asObject(v: unknown, where: string): Record<string, unknown> {
  if (typeof v !== "object" || v === null || Array.isArray(v)) {
    throw new JetError("expected an object").at(where);
  }
  return v as Record<string, unknown>;
}

function wrap(e: unknown, where: string): unknown {
  return e instanceof JetError ? e.at(where) : e;
}
