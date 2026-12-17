import type { Arg, Ast } from "./ast.ts";
import { JetError } from "./errors.ts";
import type { Expr, Field } from "./ir.ts";
import {
  EMPTY, isEmptyList, isList, isNumeric, isRecord, type Type, typeEq, typeName,
} from "./types.ts";

export interface Scope {
  records: Record<string, Field[]>;
  inputs: Map<string, Type>;
  steps: Map<string, Type>;
  /** When true, only literals are allowed (input defaults). */
  constantOnly?: boolean;
}

type Locals = Map<string, Type>;

const ARITH = new Set(["+", "-", "*", "/", "%"]);
const ORDER = new Set(["<", "<=", ">", ">="]);

/** Type-check an expression and lower it to IR. `expected`, if given, is the type the context needs. */
export function check(ast: Ast, scope: Scope, expected?: Type): Expr {
  const e = new Checker(scope).expr(ast, new Map(), expected);
  if (expected) return coerce(e, expected, posOf(ast));
  if (isEmptyList(e.t)) throw new JetError("cannot infer the element type of '[]' here", posOf(ast));
  return e;
}

const posOf = (a: Ast | Arg): number => a.pos;

/** Convert `e` to type `to`, inserting int-to-double promotion where needed. */
export function coerce(e: Expr, to: Type, pos: number): Expr {
  if (typeEq(e.t, to)) return e;
  if (e.t === "int" && to === "double") {
    if (e.k === "lit") return { k: "lit", t: "double", v: e.v };
    return { k: "to_double", t: "double", arg: e };
  }
  if (isList(e.t) && isList(to)) {
    if (isEmptyList(e.t)) return { ...e, t: to } as Expr;
    if (e.k === "list") {
      return { k: "list", t: to, items: e.items.map((it) => coerce(it, to.list, pos)) };
    }
    if (canCoerce(e.t.list, to.list)) {
      const v = "__x";
      return {
        k: "map", t: to, src: e, var: v,
        body: coerce({ k: "local", t: e.t.list, name: v }, to.list, pos),
      };
    }
  }
  throw new JetError(`expected ${typeName(to)} but got ${typeName(e.t)}`, pos);
}

function canCoerce(from: Type, to: Type): boolean {
  if (typeEq(from, to)) return true;
  if (from === "int" && to === "double") return true;
  if (isList(from) && isList(to)) return isEmptyList(from) || canCoerce(from.list, to.list);
  return false;
}

/** Common type of two branches/operands, or undefined if there is none. */
function unify(a: Type, b: Type): Type | undefined {
  if (typeEq(a, b)) return a;
  if (isNumeric(a) && isNumeric(b)) return "double";
  if (isList(a) && isList(b)) {
    if (isEmptyList(a)) return b;
    if (isEmptyList(b)) return a;
    const el = unify(a.list, b.list);
    return el && { list: el };
  }
  return undefined;
}

class Checker {
  private readonly scope: Scope;
  constructor(scope: Scope) {
    this.scope = scope;
  }

  expr(a: Ast, locals: Locals, expected?: Type): Expr {
    switch (a.k) {
      case "int": return { k: "lit", t: "int", v: a.v };
      case "double": return { k: "lit", t: "double", v: a.v };
      case "string": return { k: "lit", t: "string", v: a.v };
      case "bool": return { k: "lit", t: "bool", v: a.v };

      case "list": {
        if (a.items.length === 0) {
          return { k: "list", t: expected && isList(expected) ? expected : EMPTY, items: [] };
        }
        const elExpected = expected && isList(expected) ? expected.list : undefined;
        const items = a.items.map((it) => this.expr(it, locals, elExpected));
        let el = items[0].t;
        for (let i = 1; i < items.length; i++) {
          const u = unify(el, items[i].t);
          if (!u) throw new JetError(`list items have different types: ${typeName(el)} and ${typeName(items[i].t)}`, a.items[i].pos);
          el = u;
        }
        if (elExpected && canCoerce(el, elExpected)) el = elExpected;
        return { k: "list", t: { list: el }, items: items.map((it, i) => coerce(it, el, a.items[i].pos)) };
      }

      case "name": {
        if (this.scope.constantOnly) throw new JetError(`a default value must be a literal, but uses '${a.name}'`, a.pos);
        const local = locals.get(a.name);
        if (local) return { k: "local", t: local, name: a.name };
        const step = this.scope.steps.get(a.name);
        if (step) return { k: "step", t: step, name: a.name };
        const input = this.scope.inputs.get(a.name);
        if (input) return { k: "input", t: input, name: a.name };
        throw new JetError(`unknown name '${a.name}'`, a.pos);
      }

      case "member": {
        const obj = this.expr(a.obj, locals);
        if (!isRecord(obj.t)) throw new JetError(`${typeName(obj.t)} has no field '${a.name}'`, a.pos);
        const f = this.scope.records[obj.t.record].find((x) => x.name === a.name);
        if (!f) throw new JetError(`${obj.t.record} has no field '${a.name}'`, a.pos);
        return { k: "field", t: f.type, obj, name: a.name };
      }

      case "index": {
        const obj = this.expr(a.obj, locals);
        if (!isList(obj.t) || isEmptyList(obj.t)) throw new JetError(`cannot index ${typeName(obj.t)}`, a.pos);
        const index = this.expr(a.index, locals);
        if (index.t !== "int") throw new JetError(`list index must be int, got ${typeName(index.t)}`, a.index.pos);
        return { k: "index", t: obj.t.list, obj, index };
      }

      case "call": return this.call(a, locals);

      case "unary": {
        const arg = this.expr(a.arg, locals);
        if (a.op === "!") {
          if (arg.t !== "bool") throw new JetError(`'!' needs bool, got ${typeName(arg.t)}`, a.pos);
          return { k: "unary", t: "bool", op: "!", arg };
        }
        if (!isNumeric(arg.t)) throw new JetError(`'-' needs a number, got ${typeName(arg.t)}`, a.pos);
        if (arg.k === "lit") return { k: "lit", t: arg.t, v: -(arg.v as number) };
        return { k: "unary", t: arg.t, op: "neg", arg };
      }

      case "binary": return this.binary(a, locals, expected);

      case "cond": {
        const c = this.expr(a.c, locals);
        if (c.t !== "bool") throw new JetError(`condition must be bool, got ${typeName(c.t)}`, a.c.pos);
        let x = this.expr(a.a, locals, expected);
        let y = this.expr(a.b, locals, expected ?? (isEmptyList(x.t) ? undefined : x.t));
        if (isEmptyList(x.t) && !expected) x = this.expr(a.a, locals, y.t);
        const t = unify(x.t, y.t);
        if (!t) throw new JetError(`'then' and 'else' have different types: ${typeName(x.t)} and ${typeName(y.t)}`, a.pos);
        return { k: "cond", t, c, a: coerce(x, t, a.a.pos), b: coerce(y, t, a.b.pos) };
      }
    }
  }

  private binary(a: Extract<Ast, { k: "binary" }>, locals: Locals, expected?: Type): Expr {
    if (a.op === "&&" || a.op === "||") {
      const l = this.expr(a.l, locals);
      const r = this.expr(a.r, locals);
      if (l.t !== "bool") throw new JetError(`'${a.op}' needs bool, got ${typeName(l.t)}`, a.l.pos);
      if (r.t !== "bool") throw new JetError(`'${a.op}' needs bool, got ${typeName(r.t)}`, a.r.pos);
      return { k: a.op === "&&" ? "and" : "or", t: "bool", l, r };
    }

    if (a.op === "in") {
      const r = this.expr(a.r, locals);
      if (!isList(r.t)) throw new JetError(`right side of 'in' must be a list, got ${typeName(r.t)}`, a.r.pos);
      const l = this.expr(a.l, locals);
      if (isEmptyList(r.t)) return { k: "in", t: "bool", l, r: { ...r, t: { list: l.t } } as Expr };
      const el = unify(l.t, r.t.list);
      if (!el || !isComparable(el)) throw new JetError(`cannot look for ${typeName(l.t)} in ${typeName(r.t)}`, a.pos);
      return { k: "in", t: "bool", l: coerce(l, el, a.l.pos), r: coerce(r, { list: el }, a.r.pos) };
    }

    // List concatenation may need the type of one side to type an empty literal on the other.
    let l = this.expr(a.l, locals, a.op === "+" ? expected : undefined);
    let r = this.expr(a.r, locals, a.op === "+" && isList(l.t) && !isEmptyList(l.t) ? l.t : undefined);
    if (a.op === "+" && isEmptyList(l.t) && isList(r.t)) l = this.expr(a.l, locals, r.t);

    const t = unify(l.t, r.t);
    const bad = () => new JetError(`cannot apply '${a.op}' to ${typeName(l.t)} and ${typeName(r.t)}`, a.pos);
    if (!t) throw bad();

    if (ARITH.has(a.op)) {
      const ok = isNumeric(t) || (a.op === "+" && (t === "string" || (isList(t) && !isEmptyList(t))));
      if (!ok) throw bad();
      return { k: "binary", t, op: a.op as "+", l: coerce(l, t, a.l.pos), r: coerce(r, t, a.r.pos) };
    }
    if (ORDER.has(a.op)) {
      if (!isNumeric(t) && t !== "string") throw bad();
    } else if (!isComparable(t)) {
      throw bad();
    }
    return { k: "binary", t: "bool", op: a.op as "<", l: coerce(l, t, a.l.pos), r: coerce(r, t, a.r.pos) };
  }

  private call(a: Extract<Ast, { k: "call" }>, locals: Locals): Expr {
    const src = this.expr(a.obj, locals);
    if (!isList(src.t)) throw new JetError(`${typeName(src.t)} has no method '${a.name}'`, a.pos);
    if (isEmptyList(src.t)) throw new JetError(`cannot infer the element type of '[]' here`, a.obj.pos);
    const el = src.t.list;

    switch (a.name) {
      case "size":
      case "sum": {
        if (a.args.length !== 0) throw new JetError(`'${a.name}()' takes no arguments`, a.pos);
        if (a.name === "size") return { k: "size", t: "int", src };
        if (!isNumeric(el)) throw new JetError(`'sum()' needs a list of numbers, got ${typeName(src.t)}`, a.pos);
        return { k: "sum", t: el, src };
      }
      case "map":
      case "filter":
      case "all":
      case "any": {
        const lam = a.args[0];
        if (a.args.length !== 1 || lam.k !== "lambda") {
          throw new JetError(`'${a.name}' takes one lambda, e.g. ${a.name}(x => ...)`, a.pos);
        }
        if (this.scope.steps.has(lam.param) || this.scope.inputs.has(lam.param) || locals.has(lam.param)) {
          throw new JetError(`lambda parameter '${lam.param}' shadows an existing name`, lam.pos);
        }
        const inner = new Map(locals).set(lam.param, el);
        const body = this.expr(lam.body, inner);
        if (a.name === "map") {
          if (isEmptyList(body.t)) throw new JetError(`cannot infer the element type of '[]' here`, lam.body.pos);
          return { k: "map", t: { list: body.t }, src, var: lam.param, body };
        }
        if (body.t !== "bool") throw new JetError(`'${a.name}' needs a bool condition, got ${typeName(body.t)}`, lam.body.pos);
        return { k: a.name, t: a.name === "filter" ? src.t : "bool", src, var: lam.param, body };
      }
    }
    throw new JetError(`unknown list method '${a.name}'`, a.pos);
  }
}

function isComparable(t: Type): boolean {
  return t === "bool" || t === "int" || t === "double" || t === "string";
}
