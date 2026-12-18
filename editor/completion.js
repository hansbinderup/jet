// Code completion for Jet rules, for any editor.
//
// Give it the text of a rule file and a cursor offset; it returns what can be typed
// there, with signatures and docs taken from spec/jet.spec.json. It knows nothing
// about a particular editor: the docs sandbox shows the items in its own popup, and
// a VS Code extension or a language server can map them onto CompletionItems.
// No dependencies and no runtime needed; plain JavaScript (ES2020).
//
//   import { createCompleter } from "./completion.js";
//   const completer = createCompleter(spec, { functions });   // spec = parsed jet.spec.json
//   const result = completer.complete(ruleText, cursorOffset);
//   // result: null, or { from, to, items: [{ label, kind, detail, doc, insert, caret }] }
//   // Replace text[from, to) with item.insert and put the cursor at from + item.caret.
//
// `functions` are the app's host functions ({ name: { sig, doc? } }), so they are
// offered as methods too. For a single expression outside a rule file (a form field,
// say) use completer.completeExpression(expr, cursor, { types, inputs, steps, step }).
//
// Completion is best effort: it reads half-typed JSON and expressions without
// complaining and offers less when it can't work out a type. It never throws for
// anything in the text.

const PRIMITIVES = ["bool", "int", "double", "string", "json"];
const TOP_KEYS = ["jet", "description", "types", "inputs", "steps", "outputs"];
const KEYWORD_DOCS = {
  if: "if c then a else b: a when c is true, otherwise b.",
  then: "Part of if c then a else b.",
  else: "Part of if c then a else b.",
  true: "The bool literal true.",
  false: "The bool literal false.",
  in: "x in list: true if the list contains x.",
};
const IDENT = /[A-Za-z0-9_]/;

// ---------- types ----------
// A type is { n: name, a: [args] } or { alt: [types] } for "int|double|string".
// Single capital letters are type variables; "?" is an unknown element type ([]).

function parseType(src) {
  let i = 0;
  const ws = () => { while (src[i] === " ") i++; };
  const one = () => {
    ws();
    const m = /^[A-Za-z_?][A-Za-z0-9_]*|^\?/.exec(src.slice(i));
    if (!m) throw new Error("type");
    i += m[0].length;
    const t = { n: m[0], a: [] };
    ws();
    if (src[i] === "<") {
      i++;
      t.a.push(alts());
      while ((ws(), src[i] === ",")) { i++; t.a.push(alts()); }
      ws();
      if (src[i] !== ">") throw new Error("type");
      i++;
    }
    return t;
  };
  const alts = () => {
    const list = [one()];
    while ((ws(), src[i] === "|")) { i++; list.push(one()); }
    return list.length === 1 ? list[0] : { alt: list };
  };
  try {
    const t = alts();
    ws();
    return i === src.length ? t : null;
  } catch {
    return null;
  }
}

const typeStr = (t) => !t ? "?" : t.alt ? t.alt.map(typeStr).join("|") : t.a.length ? `${t.n}<${t.a.map(typeStr).join(", ")}>` : t.n;
const isVar = (t) => !t.alt && /^[A-Z]$/.test(t.n) && !t.a.length;
const T = (s) => parseType(s);

/** Matches a signature type against an actual type, binding type variables in b. */
function unify(pat, act, b) {
  if (!act || act.n === "?") return true;
  if (pat.alt) return pat.alt.some((p) => unify(p, act, { ...b }));
  if (isVar(pat)) {
    if (b[pat.n]) return unify(b[pat.n], act, b) || (b[pat.n].n === "?" && ((b[pat.n] = act), true));
    b[pat.n] = act;
    return true;
  }
  if (pat.n === "double" && act.n === "int") return true;  // int to double promotion
  if (pat.n !== act.n || pat.a.length !== act.a.length) return false;
  return pat.a.every((p, k) => unify(p, act.a[k], b));
}

function subst(t, b) {
  if (t.alt) return { alt: t.alt.map((x) => subst(x, b)) };
  if (isVar(t)) return b[t.n] ?? { n: "?", a: [] };
  return { n: t.n, a: t.a.map((x) => subst(x, b)) };
}

/** The common type of two branches (if/else, list items), or null. */
function join(a, b) {
  if (!a) return b;
  if (!b) return a;
  if (a.n === "?") return b;
  if (b.n === "?") return a;
  if ((a.n === "int" && b.n === "double") || (a.n === "double" && b.n === "int")) return T("double");
  if (a.n === "list" && b.n === "list") return { n: "list", a: [join(a.a[0], b.a[0])] };
  return typeStr(a) === typeStr(b) ? a : a;
}

/** "A, B -> R" as { params, result } (type trees). */
function parseSig(sig) {
  const arrow = sig.lastIndexOf("->");
  const params = [];
  let depth = 0, cur = "";
  for (const c of sig.slice(0, arrow)) {
    if (c === "<") depth++;
    if (c === ">") depth--;
    if (c === "," && depth === 0) { params.push(cur); cur = ""; } else cur += c;
  }
  if (cur.trim()) params.push(cur);
  return { params: params.map((p) => parseType(p.trim())), result: parseType(sig.slice(arrow + 2).trim()) };
}

// ---------- expression lexer ----------

const OPS = ["=>", "??", "&&", "||", "==", "!=", "<=", ">=", "<", ">", "+", "-", "*", "/", "%", "!", "?", ":", "(", ")", "[", "]", ",", "."];

/** Tokens of an expression: { t: "id"|"num"|"str"|"op", v, s, e }. Unknown characters are skipped. */
function lex(src) {
  const toks = [];
  let i = 0;
  while (i < src.length) {
    const c = src[i];
    if (/\s/.test(c)) { i++; continue; }
    const s = i;
    if (c === "'" || c === '"') {
      i++;
      while (i < src.length && src[i] !== c) i += src[i] === "\\" ? 2 : 1;
      const closed = i < src.length;
      if (closed) i++;
      toks.push({ t: "str", v: src.slice(s, i), s, e: Math.min(i, src.length), open: !closed });
    } else if (/[0-9]/.test(c)) {
      const m = /^\d+(\.\d+)?([eE][+-]?\d+)?/.exec(src.slice(i));
      i += m[0].length;
      toks.push({ t: "num", v: m[0], s, e: i });
    } else if (/[A-Za-z_]/.test(c)) {
      while (i < src.length && IDENT.test(src[i])) i++;
      toks.push({ t: "id", v: src.slice(s, i), s, e: i });
    } else {
      const op = OPS.find((o) => src.startsWith(o, i));
      if (!op) { i++; continue; }
      i += op.length;
      toks.push({ t: "op", v: op, s, e: i });
    }
  }
  return toks;
}

const isOp = (tok, v) => tok && tok.t === "op" && tok.v === v;

// ---------- JSON scanner ----------

/** Decodes a JSON string body; map[k] is the raw offset of decoded character k. */
function decode(raw) {
  let text = "";
  const map = [];
  for (let i = 0; i < raw.length;) {
    map.push(i);
    if (raw[i] === "\\" && i + 1 < raw.length) {
      const c = raw[i + 1];
      if (c === "u" && /^[0-9a-fA-F]{4}$/.test(raw.slice(i + 2, i + 6))) {
        text += String.fromCharCode(parseInt(raw.slice(i + 2, i + 6), 16));
        i += 6;
      } else {
        text += { n: "\n", t: "\t", r: "\r", b: "\b", f: "\f" }[c] ?? c;
        i += 2;
      }
    } else text += raw[i++];
  }
  map.push(raw.length);
  return { text, map };
}

/**
 * Reads possibly broken JSON. Returns every string value and object key with its path
 * (["steps", "total"], ["outputs", 0]) and, if `offset` is inside a string, where.
 */
function scanJson(text, offset) {
  const stack = [];
  const values = [], keys = [];
  let at = null;
  const path = () => stack.map((f) => (f.kind === "{" ? f.key : f.idx));
  for (let i = 0; i < text.length;) {
    const c = text[i];
    if (c === '"') {
      let j = i + 1;
      while (j < text.length && text[j] !== '"' && text[j] !== "\n") j += text[j] === "\\" ? 2 : 1;
      j = Math.min(j, text.length);
      const closed = text[j] === '"';
      const raw = text.slice(i + 1, j);
      const top = stack[stack.length - 1];
      const isKey = top && top.kind === "{" && top.expectKey;
      const p = path();
      if (isKey) p.pop();
      const inside = offset > i && offset <= j;
      const { text: value, map } = decode(raw);
      if (inside) at = { isKey, path: isKey ? p : p, start: i + 1, raw, value, map };
      if (isKey) {
        keys.push({ path: p, key: value });
        top.key = value;
        top.expectKey = false;
      } else values.push({ path: p, value });
      i = closed ? j + 1 : j;
      continue;
    }
    const top = stack[stack.length - 1];
    if (c === "{") stack.push({ kind: "{", expectKey: true, key: null });
    else if (c === "[") stack.push({ kind: "[", idx: 0 });
    else if (c === "}" || c === "]") stack.pop();
    else if (c === "," && top) {
      if (top.kind === "{") { top.expectKey = true; top.key = null; } else top.idx++;
    }
    i++;
  }
  return { values, keys, at };
}

/** The rule's names and types, from scanJson's output. */
function ruleInfo(scan) {
  const info = { types: {}, inputs: {}, steps: {}, outputs: [] };
  for (const { path, key } of scan.keys) {
    if (path.length === 1 && path[0] === "types") info.types[key] ??= {};
  }
  for (const { path, value } of scan.values) {
    if (path[0] === "types" && path.length === 3) (info.types[path[1]] ??= {})[path[2]] = value;
    else if (path[0] === "inputs" && path.length === 2) info.inputs[path[1]] = value;
    else if (path[0] === "steps" && path.length === 2) info.steps[path[1]] = value;
    else if (path[0] === "outputs" && path.length === 2) info.outputs.push(value);
  }
  return info;
}

// ---------- the completer ----------

/**
 * @param spec parsed spec/jet.spec.json
 * @param options.functions host functions, { name: { sig, doc? } } (fn is ignored)
 */
export function createCompleter(spec, options = {}) {
  // Methods by name: [{ name, sig, params, result, doc, example, host }]
  const methods = new Map();
  const addMethod = (name, sig, doc, example, host) => {
    const parsed = parseSig(sig);
    if (!parsed.result || parsed.params.some((p) => !p)) return;
    if (!methods.has(name)) methods.set(name, []);
    methods.get(name).push({ name, sig, ...parsed, doc, example, host });
  };
  for (const m of spec.methods ?? []) {
    const ex = m.examples?.[0];
    for (const o of m.overloads) addMethod(m.name, o.sig, o.doc ?? "", ex ? `${ex.expr}  → ${JSON.stringify(ex.result)}` : "", false);
  }
  for (const [name, def] of Object.entries(options.functions ?? {})) {
    if (def && typeof def.sig === "string" && !methods.has(name)) addMethod(name, def.sig, def.doc ?? "", "", true);
  }
  const binary = new Map();
  for (const b of spec.binary ?? []) binary.set(b.token, { prec: b.prec, overloads: b.overloads.map((o) => parseSig(o.sig)) });
  const unary = new Map();
  for (const u of spec.unary ?? []) unary.set(u.token, u.overloads.map((o) => parseSig(o.sig)));
  const indexOverloads = (spec.index?.overloads ?? []).map((o) => parseSig(o.sig));
  const keywords = spec.keywords ?? Object.keys(KEYWORD_DOCS);

  /** Picks the first overload whose parameters accept these argument types. */
  function resolve(overloads, args) {
    for (const o of overloads) {
      if (o.params.length !== args.length) continue;
      const b = {};
      if (o.params.every((p, k) => unify(p, args[k], b))) return subst(o.result, b);
    }
    // Unknown arguments: still useful if every candidate agrees on the result (comparisons are bool).
    const results = new Set(overloads.filter((o) => o.params.length === args.length).map((o) => typeStr(o.result)));
    return results.size === 1 && !/\b[A-Z]\b/.test([...results][0]) ? T([...results][0]) : null;
  }

  // ----- typing expressions (a small parser that only computes types) -----

  /** Types an expression's tokens; env maps names to types. Returns a type or null. */
  function typeOf(toks, env, ctx) {
    let i = 0;
    const peek = () => toks[i];
    const next = () => toks[i++];
    const expect = (v) => { if (!isOp(peek(), v) && !(peek()?.t === "id" && peek().v === v)) throw 0; i++; };

    const expr = (minPrec = 0) => {
      let left;
      const t = peek();
      if (t?.t === "id" && t.v === "if") {
        next();
        expr();
        expect("then");
        const a = expr();
        expect("else");
        return join(a, expr());
      }
      left = unaryExpr();
      for (;;) {
        const op = peek();
        const tok = op && (op.t === "op" || (op.t === "id" && op.v === "in")) ? op.v : null;
        if (tok === "?" && minPrec <= 0) {
          next();
          const a = expr();
          expect(":");
          return join(a, expr());
        }
        const b = tok && binary.get(tok);
        if (!b || b.prec < minPrec) return left;
        next();
        const right = expr(b.prec + 1);
        left = resolve(b.overloads, [left, right]);
      }
    };

    const unaryExpr = () => {
      const t = peek();
      if (t?.t === "op" && unary.has(t.v)) {
        next();
        return resolve(unary.get(t.v), [unaryExpr()]);
      }
      return postfix(primary());
    };

    const primary = () => {
      const t = next();
      if (!t) throw 0;
      if (t.t === "num") return T(/[.eE]/.test(t.v) ? "double" : "int");
      if (t.t === "str") return T("string");
      if (t.t === "id") {
        if (t.v === "true" || t.v === "false") return T("bool");
        if (isOp(peek(), "(")) return call(t.v, null);
        return env.get(t.v) ?? null;
      }
      if (isOp(t, "(")) {
        const v = expr();
        expect(")");
        return v;
      }
      if (isOp(t, "[")) {
        let el = { n: "?", a: [] };
        if (!isOp(peek(), "]")) {
          el = expr() ?? null;
          while (isOp(peek(), ",")) { next(); el = join(el, expr()); }
        }
        expect("]");
        return { n: "list", a: [el ?? { n: "?", a: [] }] };
      }
      throw 0;
    };

    const postfix = (v) => {
      for (;;) {
        if (isOp(peek(), ".")) {
          next();
          const name = next();
          if (name?.t !== "id") throw 0;
          if (isOp(peek(), "(")) v = call(name.v, v);
          else v = member(v, name.v, ctx);
        } else if (isOp(peek(), "[")) {
          next();
          const idx = expr();
          expect("]");
          v = resolve(indexOverloads, [v, idx]);
        } else return v;
      }
    };

    // name(args) or recv.name(args). Lambda parameters get their type from the receiver.
    const call = (name, recv) => {
      expect("(");
      const cands = methods.get(name) ?? [];
      const args = recv === null ? [] : [recv];
      while (!isOp(peek(), ")")) {
        if (peek()?.t === "id" && isOp(toks[i + 1], "=>")) {
          const param = next().v;
          next();
          const pt = lambdaParam(cands, args, args.length);
          const inner = { get: (n) => (n === param ? pt : env.get(n)) };
          const start = i;
          const end = argEnd(start);
          const body = typeOf(toks.slice(start, end), inner, ctx);
          i = end;
          args.push({ n: "fn", a: [pt ?? { n: "?", a: [] }, body ?? { n: "?", a: [] }] });
        } else args.push(expr());
        if (isOp(peek(), ",")) next();
        else if (!isOp(peek(), ")")) throw 0;
      }
      next();
      if (args.some((a) => a === null)) return resolve(cands, args.map((a) => a ?? { n: "?", a: [] }));
      return resolve(cands, args);
    };

    // The token index where the argument starting at `start` ends (its top-level ',' or ')').
    const argEnd = (start) => {
      let depth = 0, k = start;
      for (; k < toks.length; k++) {
        const t = toks[k];
        if (isOp(t, "(") || isOp(t, "[")) depth++;
        else if (isOp(t, ")") || isOp(t, "]")) { if (depth === 0) break; depth--; }
        else if (isOp(t, ",") && depth === 0) break;
      }
      return k;
    };

    const v = expr();
    if (i !== toks.length) throw 0;
    return v;
  }

  /** The type a lambda parameter gets as argument `index` of one of these overloads. */
  function lambdaParam(cands, args, index) {
    for (const o of cands) {
      const p = o.params[index];
      if (!p || p.n !== "fn") continue;
      const b = {};
      if (args.every((a, k) => !o.params[k] || unify(o.params[k], a, b))) {
        const t = subst(p.a[0], b);
        if (t.n !== "?") return t;
      }
    }
    return null;
  }

  function member(v, name, ctx) {
    if (!v) return null;
    const fields = ctx.records[v.n];
    if (fields) return fields[name] ?? null;
    if (v.n === "json") return T("json");
    return null;
  }

  const safeType = (toks, env, ctx) => {
    try { return typeOf(toks, env, ctx); } catch { return null; }
  };

  // ----- rule context: records, names and their types -----

  function context(info, current) {
    const records = {};
    for (const [name, fields] of Object.entries(info.types ?? {})) {
      records[name] = {};
      for (const [f, t] of Object.entries(fields ?? {})) records[name][f] = typeof t === "string" ? parseType(t.trim()) : null;
    }
    const ctx = { records, info, current, names: new Map(), kinds: new Map() };
    for (const [name, spec] of Object.entries(info.inputs ?? {})) {
      const s = typeof spec === "string" ? spec : "";
      const eq = s.indexOf("=");
      ctx.names.set(name, parseType((eq < 0 ? s : s.slice(0, eq)).trim()));
      ctx.kinds.set(name, "input");
    }
    // Steps are typed on demand, in dependency order, guarding against cycles.
    const typing = new Set();
    const stepType = (name) => {
      if (ctx.names.has(name)) return ctx.names.get(name);
      if (typing.has(name)) return null;
      typing.add(name);
      const env = lazyEnv();
      const t = safeType(lex(String(info.steps[name] ?? "")), env, ctx);
      typing.delete(name);
      ctx.names.set(name, t);
      return t;
    };
    const lazyEnv = () => ({
      get: (n) => (ctx.kinds.get(n) === "input" ? ctx.names.get(n) : n in (info.steps ?? {}) && n !== current ? stepType(n) : undefined),
    });
    for (const name of Object.keys(info.steps ?? {})) if (!ctx.kinds.has(name)) ctx.kinds.set(name, "step");
    ctx.env = () => {
      const m = new Map();
      for (const [n, kind] of ctx.kinds) {
        if (n === current) continue;
        m.set(n, kind === "input" ? ctx.names.get(n) : stepType(n));
      }
      return m;
    };
    return ctx;
  }

  // ----- completing inside an expression -----

  /** Where the receiver chain that ends at token k starts (e.g. `a.b(c)[0]`), or -1. */
  function chainStart(toks, k) {
    const matchBack = (j) => {
      const close = toks[j].v, open = close === ")" ? "(" : "[";
      let depth = 0;
      for (let x = j; x >= 0; x--) {
        if (isOp(toks[x], close)) depth++;
        else if (isOp(toks[x], open) && --depth === 0) return x;
      }
      return -1;
    };
    let j = k;
    for (;;) {
      const t = toks[j];
      if (!t) return -1;
      let start;
      if (isOp(t, ")")) {
        const o = matchBack(j);
        if (o < 0) return -1;
        if (toks[o - 1]?.t === "id") start = o - 1;
        else return o;
      } else if (isOp(t, "]")) {
        const o = matchBack(j);
        if (o < 0) return -1;
        const prev = toks[o - 1];
        if (prev && (prev.t === "id" || prev.t === "str" || isOp(prev, ")") || isOp(prev, "]"))) { j = o - 1; continue; }
        start = o;
        return start;
      } else if (t.t === "id" || t.t === "num" || t.t === "str") start = j;
      else return -1;
      if (isOp(toks[start - 1], ".")) { j = start - 2; continue; }
      return start;
    }
  }

  /** Lambda parameters in scope at the end of these tokens, outermost first, with types. */
  function lambdaScope(toks, ctx) {
    const frames = [];
    for (let k = 0; k < toks.length; k++) {
      const t = toks[k];
      const top = frames[frames.length - 1];
      if (isOp(t, "(") || isOp(t, "[")) {
        const prev = toks[k - 1];
        frames.push({ open: t.v, at: k, callee: t.v === "(" && prev?.t === "id" ? k - 1 : -1, arg: 0, commas: [], lambda: null });
      } else if (isOp(t, ")") || isOp(t, "]")) frames.pop();
      else if (isOp(t, ",") && top) { top.arg++; top.commas.push(k); top.lambda = null; }
      else if (t.t === "id" && isOp(toks[k + 1], "=>") && top && top.callee >= 0) top.lambda = t.v;
    }
    const env = ctx.env();
    const scope = [];
    for (const f of frames) {
      if (!f.lambda) continue;
      const name = toks[f.callee].v;
      const isMethod = isOp(toks[f.callee - 1], ".");
      const args = [];
      if (isMethod) {
        const s = chainStart(toks, f.callee - 2);
        args.push(s < 0 ? null : safeType(toks.slice(s, f.callee - 1), env, ctx));
      }
      // Earlier arguments of the call (only the first matters for the built-ins).
      const bounds = [f.at, ...f.commas];
      for (let a = 0; a < f.arg; a++) args.push(safeType(toks.slice(bounds[a] + 1, bounds[a + 1]), env, ctx));
      const t = lambdaParam(methods.get(name) ?? [], args.map((a) => a ?? { n: "?", a: [] }), args.length);
      env.set(f.lambda, t);
      scope.push({ name: f.lambda, type: t });
    }
    return { env, scope };
  }

  function methodItems(recv, ctx) {
    const items = [];
    for (const [name, overloads] of methods) {
      let fits = recv ? overloads.filter((o) => o.params[0] && unify(o.params[0], recv, {})) : overloads.filter((o) => o.params.length);
      if (!fits.length) continue;
      const promoted = (o) => recv && o.params[0].n === "double" && recv.n === "int";
      const exact = fits.some((o) => !promoted(o));
      if (exact) fits = fits.filter((o) => !promoted(o));
      const shown = fits.map((o) => {
        const b = {};
        if (recv) unify(o.params[0], recv, b);
        const rest = o.params.slice(1).map((p) => typeStr(recv ? subst(p, b) : p).replace(/\?/g, "U"));
        return `${name}(${rest.join(", ")}) → ${typeStr(recv ? subst(o.result, b) : o.result).replace(/\?/g, "U")}`;
      }).filter((d, k, all) => all.indexOf(d) === k);
      const takesArgs = fits.some((o) => o.params.length > 1);
      const first = fits[0];
      items.push({
        label: name,
        kind: first.host ? "function" : "method",
        detail: shown.join("  ·  "),
        doc: [first.doc, first.example && `Example: ${first.example}`].filter(Boolean).join("\n"),
        insert: `${name}()`,
        caret: takesArgs ? name.length + 1 : name.length + 2,
        rank: exact ? 2 : 4,
      });
    }
    return items;
  }

  function fieldItems(recv, ctx) {
    const fields = recv && ctx.records[recv.n];
    if (!fields) return [];
    return Object.entries(fields).map(([f, t]) => ({
      label: f, kind: "field", detail: typeStr(t), doc: `Field of ${recv.n}.`, insert: f, caret: f.length, rank: 0,
    }));
  }

  function nameItems(ctx, env, scope) {
    const items = [];
    const seen = new Set();
    for (const { name, type } of [...scope].reverse()) {
      if (seen.has(name)) continue;
      seen.add(name);
      items.push({ label: name, kind: "variable", detail: typeStr(type), doc: "Lambda parameter.", insert: name, caret: name.length, rank: 0 });
    }
    for (const [name, kind] of ctx.kinds) {
      if (seen.has(name) || name === ctx.current) continue;
      seen.add(name);
      const src = kind === "input" ? ctx.info.inputs[name] : ctx.info.steps[name];
      items.push({
        label: name, kind, detail: typeStr(env.get(name)),
        doc: kind === "input" ? `Input${/=/.test(src) ? `, default ${String(src).split("=").slice(1).join("=").trim()}` : ""}.` : `Step: ${src}`,
        insert: name, caret: name.length, rank: 1,
      });
    }
    for (const kw of keywords) {
      items.push({ label: kw, kind: "keyword", detail: "keyword", doc: KEYWORD_DOCS[kw] ?? "", insert: kw, caret: kw.length, rank: 3 });
    }
    for (const it of methodItems(null, ctx)) items.push({ ...it, kind: it.kind === "method" ? "function" : it.kind, rank: 5, detail: it.detail });
    return items;
  }

  /** Completes inside one expression. Returns { from, to, items } with offsets into expr, or null. */
  function completeIn(expr, pos, ctx) {
    const toks = lex(expr.slice(0, pos));
    const last = toks[toks.length - 1];
    if (last && last.t === "str" && (last.open || last.e > pos)) return null;  // inside a string literal
    if (last && last.t === "num" && last.e === pos) return null;
    let from = pos, prefix = "";
    let k = toks.length;
    if (last && last.t === "id" && last.e === pos) { from = last.s; prefix = last.v; k--; }
    let to = pos;
    while (to < expr.length && IDENT.test(expr[to])) to++;
    const before = toks.slice(0, k);
    // A lambda parameter being named, or a number like `1.`: nothing to offer.
    if (prefix && isOp(toks[k + 1], "=>")) return null;
    const { env, scope } = lambdaScope(before, ctx);
    let items;
    if (isOp(before[before.length - 1], ".")) {
      const dot = before.length - 1;
      if (before[dot - 1]?.t === "num" && /^\d+$/.test(before[dot - 1].v) && !isOp(before[dot - 2], ".")) {
        // `2.` may become a double literal; still offer methods on int.
      }
      const s = chainStart(before, dot - 1);
      const recv = s < 0 ? null : safeType(before.slice(s, dot), env, ctx);
      items = [...fieldItems(recv, ctx), ...methodItems(recv, ctx)];
    } else {
      items = nameItems(ctx, env, scope);
    }
    return { from, to, items: rankItems(items, prefix) };
  }

  // ----- rule files -----

  function typeItems(ctx) {
    const items = PRIMITIVES.map((t) => ({ label: t, kind: "type", detail: "type", doc: "", insert: t, caret: t.length, rank: 0 }));
    items.push({ label: "list", kind: "type", detail: "list<T>", doc: "Ordered list of T.", insert: "list<>", caret: 5, rank: 0 });
    for (const r of Object.keys(ctx.records)) {
      const fields = Object.entries(ctx.info.types[r] ?? {}).map(([f, t]) => `${f}: ${t}`).join(", ");
      items.push({ label: r, kind: "record", detail: "record", doc: fields ? `{ ${fields} }` : "", insert: r, caret: r.length, rank: 1 });
    }
    return items;
  }

  /** Completes a type string such as "list<Or", from the word at pos. */
  function completeType(src, pos, ctx) {
    let from = pos;
    while (from > 0 && IDENT.test(src[from - 1])) from--;
    let to = pos;
    while (to < src.length && IDENT.test(src[to])) to++;
    return { from, to, items: rankItems(typeItems(ctx), src.slice(from, pos)) };
  }

  /** Completes a rule file (JSON text) at a character offset. */
  function complete(text, offset) {
    const scan = scanJson(text, offset);
    const at = scan.at;
    if (!at) return null;
    // Decoded position of the cursor inside the string.
    const rawPos = offset - at.start;
    let pos = at.map.findIndex((r) => r >= rawPos);
    if (pos < 0) pos = at.value.length;
    const info = ruleInfo(scan);
    const p = at.path;
    let res = null;
    if (at.isKey) {
      if (p.length !== 0) return null;
      const used = new Set(scan.keys.filter((k) => k.path.length === 0).map((k) => k.key));
      const items = TOP_KEYS.filter((k) => !used.has(k) || k === at.value).map((k) => ({ label: k, kind: "key", detail: "key", doc: "", insert: k, caret: k.length, rank: 0 }));
      res = { from: 0, to: at.value.length, items: rankItems(items, at.value.slice(0, pos)) };
    } else if (p[0] === "steps" && p.length === 2) {
      res = completeIn(at.value, pos, context(info, p[1]));
    } else if (p[0] === "inputs" && p.length === 2) {
      const eq = at.value.indexOf("=");
      if (eq >= 0 && pos > eq) return null;
      res = completeType(at.value, pos, context(info, null));
    } else if (p[0] === "types" && p.length === 3) {
      res = completeType(at.value, pos, context(info, null));
    } else if (p[0] === "outputs" && p.length === 2) {
      const ctx = context(info, null);
      const env = ctx.env();
      const listed = new Set(info.outputs);
      const items = [...ctx.kinds].filter(([n]) => !listed.has(n) || n === at.value).map(([n, kind]) => ({
        label: n, kind, detail: typeStr(env.get(n)), doc: "", insert: n, caret: n.length, rank: 0,
      }));
      res = { from: 0, to: at.value.length, items: rankItems(items, at.value.slice(0, pos)) };
    }
    if (!res || !res.items.length) return null;
    // Back to raw offsets in the JSON text; inserted text must be JSON-escaped.
    const raw = (k) => at.start + at.map[Math.min(k, at.map.length - 1)];
    return {
      from: raw(res.from),
      to: raw(res.to),
      items: res.items.map((it) => {
        const ins = JSON.stringify(it.insert).slice(1, -1);
        return { ...it, insert: ins, caret: JSON.stringify(it.insert.slice(0, it.caret)).length - 2 };
      }),
    };
  }

  /**
   * Completes one expression outside a rule file.
   * @param rule { types, inputs, steps } as in a rule (any may be missing); step = the step being edited
   */
  function completeExpression(expr, pos, rule = {}) {
    const ctx = context({ types: rule.types ?? {}, inputs: rule.inputs ?? {}, steps: rule.steps ?? {} }, rule.step ?? null);
    const res = completeIn(expr, pos, ctx);
    return res && res.items.length ? res : null;
  }

  return { complete, completeExpression };
}

/** Orders items by how well they match the typed prefix; drops the ones that don't. */
function rankItems(items, prefix) {
  const p = prefix.toLowerCase();
  const score = (label) => {
    const l = label.toLowerCase();
    if (!p) return 0;
    if (l.startsWith(p)) return l === p ? 0 : 1;
    // Word starts: "sb" matches sort_by, "dbt" matches days_between.
    const initials = l.split("_").map((w) => w[0]).join("");
    if (initials.startsWith(p)) return 2;
    if (p.length > 1 && l.includes(p)) return 3;
    return -1;
  };
  return items
    .map((it) => ({ it, s: score(it.label) }))
    .filter((x) => x.s >= 0 && !(x.it.label === prefix && x.it.kind === "keyword"))
    .sort((a, b) => a.s - b.s || a.it.rank - b.it.rank || a.it.label.localeCompare(b.it.label))
    .map((x) => {
      const { rank, ...rest } = x.it;
      return rest;
    });
}
