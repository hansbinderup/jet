import { JetError } from "./errors.ts";

/** A Jet type, in the same shape the IR uses (SPEC.md section 7.1). */
export type Type =
  | "bool" | "int" | "double" | "string"
  | { list: Type }
  | { record: string };

/** Placeholder element type of an empty list literal, resolved from context. */
export const EMPTY: Type = { list: { record: "<empty>" } };

export const isList = (t: Type): t is { list: Type } => typeof t === "object" && "list" in t;
export const isRecord = (t: Type): t is { record: string } => typeof t === "object" && "record" in t;
export const isNumeric = (t: Type): boolean => t === "int" || t === "double";
export const isEmptyList = (t: Type): boolean => isList(t) && isRecord(t.list) && t.list.record === "<empty>";

export function typeEq(a: Type, b: Type): boolean {
  if (typeof a === "string" || typeof b === "string") return a === b;
  if (isList(a) && isList(b)) return typeEq(a.list, b.list);
  if (isRecord(a) && isRecord(b)) return a.record === b.record;
  return false;
}

export function typeName(t: Type): string {
  if (typeof t === "string") return t;
  if (isList(t)) return isEmptyList(t) ? "list<?>" : `list<${typeName(t.list)}>`;
  return t.record;
}

/** Parse a type string such as `list<Order>`. `records` is the set of declared record names. */
export function parseType(src: string, records: Set<string>): Type {
  const s = src.replace(/\s+/g, "");
  let i = 0;
  const parse = (): Type => {
    const m = /^[A-Za-z_][A-Za-z0-9_]*/.exec(s.slice(i));
    if (!m) throw new JetError(`invalid type '${src}'`);
    i += m[0].length;
    const name = m[0];
    if (name === "list") {
      if (s[i] !== "<") throw new JetError(`'list' needs an element type, e.g. list<int>`);
      i++;
      const el = parse();
      if (s[i] !== ">") throw new JetError(`invalid type '${src}'`);
      i++;
      return { list: el };
    }
    if (name === "bool" || name === "int" || name === "double" || name === "string") return name;
    if (records.has(name)) return { record: name };
    throw new JetError(`unknown type '${name}'`);
  };
  const t = parse();
  if (i !== s.length) throw new JetError(`invalid type '${src}'`);
  return t;
}
