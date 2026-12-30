// Shared helpers: DOM, JSON formatting, syntax highlighting, sharing, toasts.

const $ = (id) => document.getElementById(id);
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
const fmtMs = (ms) => (ms < 0.01 ? `${(ms * 1000).toFixed(1)} µs` : ms < 1 ? `${(ms * 1000).toFixed(0)} µs` : `${ms.toFixed(2)} ms`);
const icon = (name) => `<svg class="icon" aria-hidden="true"><use href="#i-${name}"/></svg>`;

/** The runtime's Functions for a table like SANDBOX_FUNCTIONS. */
function hostFunctions(table) {
  const functions = new Functions();
  for (const [name, { sig, fn }] of Object.entries(table)) functions.add(name, sig, fn);
  return functions;
}
const HOST_FUNCTIONS = hostFunctions(SANDBOX_FUNCTIONS);

/** JSON with short arrays/objects kept on one line; "steps" always one per line. */
function fmt(v, ind = 0, key = "") {
  const flat = JSON.stringify(v);
  if (v === null || typeof v !== "object") return flat;
  const nestedBig = !Array.isArray(v) && Object.values(v).some((x) => x && typeof x === "object" && JSON.stringify(x).length > 30);
  const alwaysOpen = ind === 2 && key === "steps";
  if (flat.length + ind + key.length <= 76 && !nestedBig && !alwaysOpen) {
    if (Array.isArray(v)) return "[" + v.map((x) => fmt(x)).join(", ") + "]";
    const ks = Object.keys(v);
    return ks.length ? "{ " + ks.map((k) => JSON.stringify(k) + ": " + fmt(v[k])).join(", ") + " }" : "{}";
  }
  const pad = " ".repeat(ind + 2);
  if (Array.isArray(v)) return "[\n" + v.map((x) => pad + fmt(x, ind + 2)).join(",\n") + "\n" + " ".repeat(ind) + "]";
  return "{\n" + Object.keys(v).map((k) => pad + JSON.stringify(k) + ": " + fmt(v[k], ind + 2, k)).join(",\n") + "\n" + " ".repeat(ind) + "}";
}

// ---------- syntax highlighting ----------
const JSON_TOKEN = /("(?:[^"\\\n]|\\.)*")(\s*:)?|(-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)|\b(true|false|null)\b|([{}\[\],:])/g;
const EXPR_TOKEN = /('(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*")|\b(if|then|else|true|false|in)\b|(\.?)([A-Za-z_]\w*)(?=\s*\()|(=>|&&|\|\||[=!<>]=|[<>?:!+\-*\/%])|(\b\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\b)/g;

/** Highlights a Jet expression. `errAt` (0-based column) gets a red underline. */
function highlightExpr(src, errAt = -1) {
  const mark = (s, from) => {
    if (errAt < from || errAt >= from + s.length) return esc(s);
    const i = errAt - from;
    return esc(s.slice(0, i)) + `<span class="t-err">${esc(s[i])}</span>` + esc(s.slice(i + 1));
  };
  let out = "", last = 0;
  for (const m of src.matchAll(EXPR_TOKEN)) {
    out += mark(src.slice(last, m.index), last);
    const at = m.index;
    const tok = (cls, text, off = 0) => `<span class="${cls}">${mark(text, at + off)}</span>`;
    if (m[1]) out += tok("t-exstr", m[1]);
    else if (m[2]) out += tok("t-kw", m[2]);
    else if (m[4]) out += mark(m[3], at) + tok("t-method", m[4], m[3].length);
    else if (m[5]) out += tok("t-op", m[5]);
    else if (m[6]) out += tok("t-num", m[6]);
    last = at + m[0].length;
  }
  out += mark(src.slice(last), last);
  if (errAt >= src.length) out += `<span class="t-err"> </span>`;
  return out;
}

/** Highlights JSON; with exprKeys, string values inside "steps" are highlighted as Jet expressions. */
function highlightJson(src, exprKeys = false) {
  let out = "", last = 0, depth = 0, stepsDepth = -1, pendingKey = null;
  for (const m of src.matchAll(JSON_TOKEN)) {
    out += esc(src.slice(last, m.index));
    last = m.index + m[0].length;
    if (m[1] && m[2]) {
      pendingKey = m[1];
      out += `<span class="t-key">${esc(m[1])}</span><span class="t-punc">${m[2]}</span>`;
    } else if (m[1]) {
      if (exprKeys && stepsDepth >= 0 && depth === stepsDepth + 1) {
        let inner = m[1].slice(1, -1);
        try { inner = JSON.parse(m[1]); } catch { /* show as typed */ }
        out += `<span class="t-punc">"</span>${highlightExpr(inner)}<span class="t-punc">"</span>`;
      } else out += `<span class="t-str">${esc(m[1])}</span>`;
    } else if (m[3]) out += `<span class="t-num">${m[3]}</span>`;
    else if (m[4]) out += `<span class="t-lit">${m[4]}</span>`;
    else {
      const c = m[5];
      if (c === "{" || c === "[") {
        if (pendingKey === '"steps"' && depth === 1) stepsDepth = depth;
        depth++;
      } else if (c === "}" || c === "]") {
        depth--;
        if (depth === stepsDepth) stepsDepth = -1;
      }
      if (c !== ":") pendingKey = null;
      out += `<span class="t-punc">${c}</span>`;
    }
  }
  return out + esc(src.slice(last));
}

/** Highlights a type such as list<Order> or "double = 0.5". */
function highlightType(t) {
  return esc(t).replace(/\b(bool|int|double|string|json|list|fn)\b/g, '<span class="t-type">$1</span>')
    .replace(/\b([A-Z]\w*)\b/g, '<span class="t-rec">$1</span>');
}

// ---------- sharing ----------
const b64 = {
  enc: (s) => {
    const bytes = new TextEncoder().encode(s);
    let bin = "";
    for (const b of bytes) bin += String.fromCharCode(b);
    return btoa(bin).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
  },
  dec: (s) => new TextDecoder().decode(Uint8Array.from(atob(s.replace(/-/g, "+").replace(/_/g, "/")), (c) => c.charCodeAt(0))),
};

function toast(msg) {
  const t = $("toast");
  t.textContent = msg;
  t.classList.add("on");
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => t.classList.remove("on"), 1800);
}

async function copyText(text, what = "Copied") {
  try { await navigator.clipboard.writeText(text); toast(what); }
  catch { toast("Copy failed: your browser blocked the clipboard"); }
}

/** Replaces the hash without adding history entries or firing hashchange. */
function setHash(h) {
  const url = h ? `#${h}` : location.pathname + location.search;
  history.replaceState(null, "", url);
}

// ---------- preferences ----------
const prefs = {
  get(k, d) { try { return localStorage.getItem(`jet-sandbox:${k}`) ?? d; } catch { return d; } },
  set(k, v) { try { localStorage.setItem(`jet-sandbox:${k}`, v); } catch { /* private mode */ } },
};

// ---------- multi-line code editor (textarea over a highlighted <pre>) ----------
class Editor {
  constructor(host, { exprKeys = false, label, onChange, complete = null }) {
    this.exprKeys = exprKeys;
    this.errLines = new Set();
    host.innerHTML = `<div class="gutter" aria-hidden="true"></div><div class="code"><pre aria-hidden="true"></pre><textarea spellcheck="false" autocorrect="off" autocapitalize="off" autocomplete="off" aria-label="${esc(label)}"></textarea></div>`;
    this.gutter = host.querySelector(".gutter");
    this.pre = host.querySelector("pre");
    this.ta = host.querySelector("textarea");
    this.ta.addEventListener("input", () => { this.render(); onChange(); });
    this.ta.addEventListener("scroll", () => this.sync());
    this.ta.addEventListener("keydown", (e) => this.key(e));
    if (complete) attachCompletion(host, "textarea", complete);
  }
  get value() { return this.ta.value; }
  set value(v) { this.ta.value = v; this.errLines = new Set(); this.render(); this.ta.scrollTop = 0; this.ta.scrollLeft = 0; this.sync(); }
  markLine(n) { this.markLines(n >= 0 ? [n] : []); }
  /** Highlights every listed line (0-based); an empty list clears the marks. */
  markLines(ns) {
    const next = new Set(ns.filter((n) => n >= 0));
    if (next.size === this.errLines.size && [...next].every((n) => this.errLines.has(n))) return;
    this.errLines = next;
    this.render();
  }
  render() {
    const html = highlightJson(this.ta.value, this.exprKeys).split("\n");
    for (const n of this.errLines) if (n < html.length) html[n] = `<span class="line-err">${html[n] || " "}</span>`;
    this.pre.innerHTML = html.join("\n") + "\n";
    let g = "";
    for (let i = 0; i < html.length; i++) g += `<div${this.errLines.has(i) ? ' class="err"' : ""}>${i + 1}</div>`;
    this.gutter.innerHTML = g;
    this.sync();
  }
  sync() {
    this.pre.scrollTop = this.ta.scrollTop;
    this.pre.scrollLeft = this.ta.scrollLeft;
    this.gutter.scrollTop = this.ta.scrollTop;
  }
  key(e) {
    const ta = this.ta;
    if (e.isComposing || e.keyCode === 229) return; // a phone keyboard is still building a word
    if (e.key === "Escape") { this.escaped = true; return; }
    const escaped = this.escaped;
    this.escaped = false;
    // Tab indents; press Escape first to move focus out with Tab instead.
    if (e.key === "Tab" && !escaped && !e.shiftKey && !e.ctrlKey && !e.metaKey && !e.altKey) {
      e.preventDefault();
      document.execCommand("insertText", false, "  ");
    } else if (e.key === "Enter" && !e.ctrlKey && !e.metaKey && !e.shiftKey) {
      const start = ta.value.lastIndexOf("\n", ta.selectionStart - 1) + 1;
      const indent = /^ */.exec(ta.value.slice(start))[0];
      const before = ta.value[ta.selectionStart - 1];
      e.preventDefault();
      document.execCommand("insertText", false, "\n" + indent + (before === "{" || before === "[" ? "  " : ""));
    }
  }
}

/** Splits "type = default" the way the runtime does. */
function splitInputSpec(spec) {
  const eq = spec.indexOf("=");
  return eq < 0 ? { type: spec.trim(), def: "" } : { type: spec.slice(0, eq).trim(), def: spec.slice(eq + 1).trim() };
}

/** Names a Jet expression refers to (ignores string literals and member names). */
function referencedNames(expr) {
  const names = new Set();
  const src = expr.replace(/'(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*"/g, "''");
  for (const m of src.matchAll(/(\.)?\b([A-Za-z_]\w*)\b/g)) if (!m[1]) names.add(m[2]);
  return names;
}
