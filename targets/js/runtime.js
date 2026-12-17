// Jet runtime for JavaScript: evaluates compiled Jet IR (SPEC.md section 7).
// No dependencies and no parser. Use it for rules pushed live; use the
// generator (generator.ts) when the rules ship with the app.

export class JetRuntimeError extends Error {
  constructor(message) {
    super(message);
    this.name = "JetRuntimeError";
  }
}

const fail = (msg) => { throw new JetRuntimeError(msg); };

/** Evaluate `ir` (a parsed IR object) with `inputs` (a plain object). Returns the outputs object. */
export function evaluate(ir, inputs) {
  if (!ir || ir.jet_ir !== 1) fail(`unsupported IR version ${ir && ir.jet_ir}`);
  if (typeof inputs !== "object" || inputs === null || Array.isArray(inputs)) fail("inputs must be an object");

  const env = new Map();
  for (const inp of ir.inputs) {
    if (Object.prototype.hasOwnProperty.call(inputs, inp.name) && inputs[inp.name] !== undefined) {
      env.set(inp.name, validate(inp.type, inputs[inp.name], inp.name, ir.records));
    } else if (inp.default) {
      env.set(inp.name, ev(inp.default, env, new Map()));
    } else {
      fail(`missing input '${inp.name}'`);
    }
  }
  for (const step of ir.steps) env.set(step.name, ev(step.expr, env, new Map()));

  const out = {};
  for (const o of ir.outputs) out[o.name] = env.get(o.name);
  return out;
}

/** Check that `v` has type `t`; returns `v`. */
export function validate(t, v, path, records) {
  switch (t) {
    case "bool":
      if (typeof v !== "boolean") fail(`${path}: expected bool`);
      return v;
    case "int":
      if (!Number.isSafeInteger(v)) fail(`${path}: expected int`);
      return v;
    case "double":
      if (typeof v !== "number") fail(`${path}: expected double`);
      return v;
    case "string":
      if (typeof v !== "string") fail(`${path}: expected string`);
      return v;
  }
  if (t.list !== undefined) {
    if (!Array.isArray(v)) fail(`${path}: expected list`);
    v.forEach((x, i) => validate(t.list, x, `${path}[${i}]`, records));
    return v;
  }
  if (typeof v !== "object" || v === null || Array.isArray(v)) fail(`${path}: expected ${t.record}`);
  for (const f of records[t.record]) {
    if (!Object.prototype.hasOwnProperty.call(v, f.name)) fail(`${path}: missing field '${f.name}'`);
    validate(f.type, v[f.name], `${path}.${f.name}`, records);
  }
  return v;
}

function ev(e, env, locals) {
  switch (e.k) {
    case "lit": return e.v;
    case "list": return e.items.map((x) => ev(x, env, locals));
    case "input":
    case "step": return env.get(e.name);
    case "local": return locals.get(e.name);
    case "field": return ev(e.obj, env, locals)[e.name];
    case "index": {
      const xs = ev(e.obj, env, locals);
      const i = ev(e.index, env, locals);
      if (i < 0 || i >= xs.length) fail(`index ${i} out of range for list of size ${xs.length}`);
      return xs[i];
    }
    case "to_double": return ev(e.arg, env, locals);
    case "unary": {
      const x = ev(e.arg, env, locals);
      if (e.op === "!") return !x;
      return e.t === "int" ? checkInt(-x) : -x;
    }
    case "binary": return binary(e.op, e.l.t, ev(e.l, env, locals), ev(e.r, env, locals));
    case "and": return ev(e.l, env, locals) && ev(e.r, env, locals);
    case "or": return ev(e.l, env, locals) || ev(e.r, env, locals);
    case "cond": return ev(e.c, env, locals) ? ev(e.a, env, locals) : ev(e.b, env, locals);
    case "in": {
      const x = ev(e.l, env, locals);
      return ev(e.r, env, locals).includes(x);
    }
    case "map":
    case "filter":
    case "all":
    case "any": {
      const xs = ev(e.src, env, locals);
      const inner = new Map(locals);
      const body = (x) => { inner.set(e.var, x); return ev(e.body, env, inner); };
      if (e.k === "map") return xs.map(body);
      if (e.k === "filter") return xs.filter(body);
      if (e.k === "all") return xs.every(body);
      return xs.some(body);
    }
    case "sum": {
      const xs = ev(e.src, env, locals);
      let s = 0;
      for (const x of xs) s = e.t === "int" ? checkInt(s + x) : s + x;
      return s;
    }
    case "size": return ev(e.src, env, locals).length;
  }
  fail(`unknown IR node '${e.k}'`);
}

function binary(op, t, a, b) {
  const isInt = t === "int";
  switch (op) {
    case "+":
      if (Array.isArray(a)) return a.concat(b);
      return isInt ? checkInt(a + b) : a + b;
    case "-": return isInt ? checkInt(a - b) : a - b;
    case "*": return isInt ? checkInt(a * b) : a * b;
    case "/":
      if (!isInt) return a / b;
      if (b === 0) fail("division by zero");
      return checkInt(Math.trunc(a / b));
    case "%":
      if (!isInt) return a % b;
      if (b === 0) fail("modulo by zero");
      return a % b;
    case "==": return a === b;
    case "!=": return a !== b;
    case "<": return compare(t, a, b) < 0;
    case "<=": return compare(t, a, b) <= 0;
    case ">": return compare(t, a, b) > 0;
    case ">=": return compare(t, a, b) >= 0;
  }
  fail(`unknown operator '${op}'`);
}

/** Strings compare by Unicode code point (not UTF-16 unit), as the spec requires. */
export function compare(t, a, b) {
  if (t !== "string") return a < b ? -1 : a > b ? 1 : a === b ? 0 : NaN;
  const x = [...a], y = [...b];
  const n = Math.min(x.length, y.length);
  for (let i = 0; i < n; i++) {
    const d = x[i].codePointAt(0) - y[i].codePointAt(0);
    if (d !== 0) return d;
  }
  return x.length - y.length;
}

function checkInt(v) {
  if (!Number.isSafeInteger(v)) fail("integer overflow");
  return Object.is(v, -0) ? 0 : v;
}
