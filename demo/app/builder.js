// The sandbox's Form mode: a guided form that writes the Jet JSON for you and
// shows every step's value (or error) as you type. demo/app/sandbox.js keeps it
// in step with the JSON mode.

const PRIMITIVE_TYPES = ["bool", "int", "double", "string", "json"];
const STARTER = {
  types: [],
  inputs: [
    { name: "price", type: "double", def: "", sample: "120", out: false },
    { name: "country", type: "string", def: "'DK'", sample: "SE", out: false },
  ],
  steps: [
    { name: "vat_rate", expr: "if country in ['DK', 'SE', 'NO'] then 0.25 else 0.2", out: false },
    { name: "with_vat", expr: "round(price * (1 + vat_rate), 2)", out: true },
  ],
};
const SNIPPETS = [
  { label: "if … then … else …", text: "if cond then a else b" },
  { label: "x in [..]", text: " in ['a', 'b']" },
  { label: ".map(x => …)", text: ".map(x => x)" },
  { label: ".filter(x => …)", text: ".filter(x => true)" },
  { label: ".any(x => …)", text: ".any(x => true)" },
  { label: ".sum()", text: ".sum()" },
  { label: ".size()", text: ".size()" },
];

const builder = {
  state: null,
  results: null,
  focusStep: -1,
  timer: 0,

  /** Called after every edit (set by demo/app/sandbox.js). */
  changed: () => {},

  /** The draft this browser keeps: the form state saved under "builder". */
  savedDraft() {
    let saved = null;
    try { saved = JSON.parse(prefs.get("builder", "null")); } catch { /* ignore */ }
    return this.normalize(saved ?? structuredClone(STARTER));
  },

  init() {
    this.state = this.savedDraft();
    $("builder").addEventListener("input", (e) => this.onInput(e));
    $("builder").addEventListener("change", (e) => this.onInput(e, true));
    $("builder").addEventListener("click", (e) => this.onClick(e));
    $("builder").addEventListener("keydown", (e) => this.onKey(e));
    attachCompletion($("builder"), ".expr-in", (text, pos, field) => {
      const step = this.state.steps[Number(field.dataset.f.split(".")[1])];
      return completer.completeExpression(text, pos, { ...this.program(), step: step?.name.trim() });
    });
    $("builder").addEventListener("focusin", (e) => {
      const row = e.target.closest("[data-step]");
      if (row && Number(row.dataset.step) !== this.focusStep) {
        this.focusStep = Number(row.dataset.step);
        this.renderHelpers();
      }
    });
    $("build-copy").addEventListener("click", () => copyText(this.programTab === "inputs" ? fmt(this.data().data) : fmt(this.program()), "JSON copied"));
    for (const b of document.querySelectorAll("[data-ptab]")) {
      b.addEventListener("click", () => { this.programTab = b.dataset.ptab; this.renderProgram(); });
    }
    this.programTab = "rules";
    outputFormat.listeners.push(() => this.renderOutputs());
  },

  normalize(s) {
    const str = (v) => (typeof v === "string" ? v : "");
    return {
      description: str(s.description),
      order: Array.isArray(s.order) ? s.order.filter((n) => typeof n === "string") : [],
      types: (s.types ?? []).map((t) => ({ name: str(t.name), fields: (t.fields ?? []).map((f) => ({ name: str(f.name), type: str(f.type) })) })),
      inputs: (s.inputs ?? []).map((i) => ({ name: str(i.name), type: str(i.type), def: str(i.def), sample: str(i.sample), out: !!i.out })),
      steps: (s.steps ?? []).map((st) => ({ name: str(st.name), expr: str(st.expr), out: !!st.out })),
    };
  },

  set(state) {
    this.state = this.normalize(state);
    this.focusStep = -1;
    this.render();
  },

  /** Loads any Jet program (and sample inputs) into the form. */
  fromProgram(p, data = {}) {
    this.set(this.stateFrom(p, data));
  },

  /** The form state for a Jet program and its sample inputs. */
  stateFrom(p, data = {}) {
    const outs = new Set(Array.isArray(p.outputs) ? p.outputs : []);
    const sample = (type, v) => (v === undefined ? "" : type === "string" && typeof v === "string" ? v : fmt(v));
    return this.normalize({
      description: typeof p.description === "string" ? p.description : "",
      order: [...outs],
      types: Object.entries(p.types ?? {}).map(([name, fields]) => ({ name, fields: Object.entries(fields ?? {}).map(([n, t]) => ({ name: n, type: String(t) })) })),
      inputs: Object.entries(p.inputs ?? {}).map(([name, spec]) => {
        const { type, def } = splitInputSpec(String(spec));
        return { name, type, def, sample: sample(type, data[name]), out: outs.has(name) };
      }),
      steps: Object.entries(p.steps ?? {}).map(([name, expr]) => ({ name, expr: String(expr), out: outs.has(name) })),
    });
  },

  // ---------- program assembly ----------
  program(stepsSubset = null, outputs = null) {
    const s = this.state;
    const p = { jet: VERSION };
    if (s.description) p.description = s.description;
    const types = s.types.filter((t) => t.name.trim());
    if (types.length) p.types = Object.fromEntries(types.map((t) => [t.name.trim(), Object.fromEntries(t.fields.filter((f) => f.name.trim()).map((f) => [f.name.trim(), f.type.trim()]))]));
    const ins = s.inputs.filter((i) => i.name.trim());
    if (ins.length) p.inputs = Object.fromEntries(ins.map((i) => [i.name.trim(), i.type.trim() + (i.def.trim() ? ` = ${i.def.trim()}` : "")]));
    const steps = s.steps.filter((st) => st.name.trim() && (!stepsSubset || stepsSubset.has(st.name.trim())));
    p.steps = Object.fromEntries(steps.map((st) => [st.name.trim(), st.expr]));
    // Outputs keep the order the rule was loaded with; new ones go at the end.
    const rank = (n) => { const k = s.order.indexOf(n); return k < 0 ? Infinity : k; };
    p.outputs = outputs ?? [...ins.filter((i) => i.out), ...s.steps.filter((st) => st.out && st.name.trim())].map((x) => x.name.trim())
      .map((n, k) => [n, k]).sort((a, b) => rank(a[0]) - rank(b[0]) || a[1] - b[1]).map(([n]) => n);
    return p;
  },

  /** Test inputs from the sample fields. A string input takes its text as typed. */
  data() {
    const data = {}, errors = new Map();
    this.state.inputs.forEach((inp, i) => {
      const name = inp.name.trim(), text = inp.sample.trim();
      if (!name || !text) return;
      if (inp.type.trim() === "string" && !text.startsWith('"')) { data[name] = inp.sample; return; }
      try { data[name] = JSON.parse(text); } catch {
        errors.set(i, inp.type.trim() === "string" ? "not valid JSON" : `not valid JSON; e.g. ${placeholderFor(inp.type.trim(), this.state.types)}`);
      }
    });
    return { data, errors };
  },

  // ---------- analysis ----------
  run() {
    clearTimeout(this.timer);
    if (sandbox.doc?.kind === "draft") prefs.set("builder", JSON.stringify(this.state));
    const s = this.state;
    const r = { steps: new Map(), inputs: new Map(), types: new Map(), global: null, out: null };
    this.results = r;
    const { data, errors } = this.data();
    for (const [i, msg] of errors) r.inputs.set(i, { error: `Test value is ${msg}` });
    s.steps.forEach((st, i) => { if (!st.name.trim() && st.expr.trim()) r.steps.set(i, { error: "Give this step a name" }); });

    const stepNames = s.steps.map((st) => st.name.trim());
    const fns = { functions: HOST_FUNCTIONS };
    const bare = (e) => e.problems[0].message;  // without the location
    // Where the error's line and column are in the expression, as highlightExpr counts.
    const offset = (e, expr) => {
      if (e.line === undefined) return undefined;
      const lines = expr.split("\n");
      return [...lines.slice(0, e.line - 1), [...lines[e.line - 1]].slice(0, e.column - 1).join("")].join("\n").length;
    };
    const placeError = (e) => {
      const [kind, name] = e.path.split(".");
      const idx = kind === "inputs" ? s.inputs.findIndex((x) => x.name.trim() === name)
        : kind === "types" ? s.types.findIndex((x) => x.name.trim() === name) : -1;
      if (idx >= 0) r[kind].set(idx, { error: bare(e) });
      r.global = { title: "Load error", msg: e.message };
    };

    // Fast path: the whole rule loads and runs.
    const all = this.program(null, [...new Set([...stepNames.filter(Boolean), ...this.program().outputs])]);
    let full = null;
    try { full = new Program(all, fns); } catch (e) {
      if (!(e instanceof JetError)) { r.global = { title: "Unexpected error", msg: String(e) }; return this.renderResults(); }
      if (!e.path.startsWith("steps.")) { placeError(e); return this.renderResults(); }
    }
    if (full && !errors.size) {
      try {
        const out = full.evaluate(data);
        s.steps.forEach((st, i) => { if (st.name.trim() in out && !r.steps.has(i)) r.steps.set(i, { value: out[st.name.trim()] }); });
        r.out = Object.fromEntries(this.program().outputs.map((n) => [n, out[n]]));
        return this.renderResults();
      } catch (e) {
        if (!(e instanceof JetRuntimeError)) { r.global = { title: "Unexpected error", msg: String(e) }; return this.renderResults(); }
        const name = /missing input '(\w+)'/.exec(e.message)?.[1];
        if (name) {
          const idx = s.inputs.findIndex((x) => x.name.trim() === name);
          if (idx >= 0) r.inputs.set(idx, { error: "Needs a test value (or a default)" });
          r.global = { title: "Missing test value", msg: e.message };
          return this.renderResults();
        }
      }
    }

    // Slow path: check each step on its own, with only the steps it depends on,
    // so one broken step doesn't hide the values of the others.
    const deps = new Map(s.steps.map((st) => [st.name.trim(), [...referencedNames(st.expr)].filter((n) => stepNames.includes(n))]));
    const closure = (name, acc = new Set()) => {
      if (acc.has(name)) return acc;
      acc.add(name);
      for (const d of deps.get(name) ?? []) closure(d, acc);
      return acc;
    };
    const status = new Map();
    const analyze = (i, visiting = new Set()) => {
      if (status.has(i)) return status.get(i);
      const name = stepNames[i];
      visiting.add(i);
      let res = null;
      for (const d of deps.get(name) ?? []) {
        const j = stepNames.indexOf(d);
        if (j === i || visiting.has(j)) continue;
        const dr = analyze(j, visiting);
        if (dr.error || dr.blocked) { res = { blocked: d }; break; }
      }
      if (!res) {
        try {
          const prog = new Program(this.program(closure(name), [name]), fns);
          if (errors.size) res = { pending: true };
          else {
            try { res = { value: prog.evaluate(data)[name] }; } catch (e) {
              res = e instanceof JetRuntimeError ? { error: e.message, runtime: true } : { error: String(e) };
            }
          }
        } catch (e) {
          if (!(e instanceof JetError)) res = { error: String(e) };
          else if (e.path === `steps.${name}`) res = { error: bare(e), pos: offset(e, s.steps[i].expr) };
          else if (e.path.startsWith("steps.")) res = { blocked: e.path.slice(6) };
          else { placeError(e); res = { pending: true }; }
        }
      }
      visiting.delete(i);
      status.set(i, res);
      return res;
    };
    s.steps.forEach((st, i) => { if (st.name.trim() && !r.steps.has(i)) r.steps.set(i, analyze(i)); });
    if (!r.global) {
      const bad = [...r.steps.entries()].find(([, v]) => v.error);
      r.global = bad
        ? { title: bad[1].runtime ? "Runtime error" : "Load error", msg: `steps.${stepNames[bad[0]] || "?"}: ${bad[1].error}` }
        : errors.size ? { title: "Fix the test values", msg: "Some test values are not valid JSON." } : { title: "Error", msg: "The rule does not run yet." };
    }
    this.renderResults();
  },

  schedule() {
    clearTimeout(this.timer);
    this.timer = setTimeout(() => this.run(), 150);
  },

  // ---------- events ----------
  onInput(e, isChange = false) {
    const el = e.target;
    const f = el.dataset.f;
    if (!f) return;
    const [kind, i, prop, j, sub] = f.split(".");
    const s = this.state;
    if (kind === "types" && prop === "fields") s.types[i].fields[j][sub] = el.value;
    else s[kind][i][prop] = el.type === "checkbox" ? el.checked : el.value;
    if (el.classList.contains("expr-in")) this.paintExpr(el);
    if (isChange && (kind === "types" || prop === "name")) this.renderHelpers();
    this.updateProgress();
    if (!isChange) this.changed();
    this.schedule();
  },

  onClick(e) {
    const b = e.target.closest("[data-act]");
    if (!b) return;
    const s = this.state;
    const [act, a, c] = b.dataset.act.split(":");
    const i = Number(a), j = Number(c);
    let focus = null;
    if (act === "add-input") { s.inputs.push({ name: freeName("input", s), type: "int", def: "", sample: "", out: false }); focus = `inputs.${s.inputs.length - 1}.name`; }
    else if (act === "add-step") {
      const at = Number.isFinite(i) ? i + 1 : s.steps.length;
      s.steps.splice(at, 0, { name: freeName("step", s), expr: "", out: false });
      focus = `steps.${at}.expr`;
    } else if (act === "add-type") { s.types.push({ name: freeName("Item", s), fields: [{ name: "id", type: "string" }] }); focus = `types.${s.types.length - 1}.name`; $("types-card").open = true; }
    else if (act === "add-field") { s.types[i].fields.push({ name: "", type: "int" }); focus = `types.${i}.fields.${s.types[i].fields.length - 1}.name`; }
    else if (act === "del-input") s.inputs.splice(i, 1);
    else if (act === "del-step") s.steps.splice(i, 1);
    else if (act === "del-type") s.types.splice(i, 1);
    else if (act === "del-field") s.types[i].fields.splice(j, 1);
    else if (act === "out") { const row = s[a][j]; row.out = !row.out; b.setAttribute("aria-pressed", String(row.out)); this.updateProgress(); this.changed(); return this.run(); }
    else if (act === "up" || act === "down") {
      const k = act === "up" ? i - 1 : i + 1;
      if (k < 0 || k >= s.steps.length) return;
      [s.steps[i], s.steps[k]] = [s.steps[k], s.steps[i]];
      focus = `steps.${k}.expr`;
    } else if (act === "insert") return this.insert(b.dataset.text);
    else if (act === "fill") {
      const inp = s.inputs[i];
      inp.sample = placeholderFor(inp.type.trim(), s.types);
      focus = `inputs.${i}.sample`;
    } else return;
    this.changed();
    this.render();
    if (focus) {
      const el = $("builder").querySelector(`[data-f="${focus}"]`);
      el?.focus();
      el?.select?.();
    }
  },

  onKey(e) {
    const el = e.target;
    if (e.key !== "Enter" || e.isComposing || e.ctrlKey || e.metaKey || !el.dataset.f) return;
    const [kind, i, prop] = el.dataset.f.split(".");
    if (kind === "steps" && prop === "name") { e.preventDefault(); $("builder").querySelector(`[data-f="steps.${i}.expr"]`)?.focus(); }
    else if (kind === "steps" && prop === "expr") {
      // Enter on an expression adds the next step, like a new line in a list.
      e.preventDefault();
      this.state.steps.splice(Number(i) + 1, 0, { name: freeName("step", this.state), expr: "", out: false });
      this.changed();
      this.render();
      const name = $("builder").querySelector(`[data-f="steps.${Number(i) + 1}.name"]`);
      name?.focus();
      name?.select();
    }
  },

  /** Inserts text at the cursor of the focused (or last) step expression. */
  insert(text) {
    const idx = this.focusStep >= 0 ? this.focusStep : this.state.steps.length - 1;
    const el = $("builder").querySelector(`[data-f="steps.${idx}.expr"]`);
    if (!el) return;
    el.focus();
    const start = el.selectionStart ?? el.value.length, end = el.selectionEnd ?? start;
    el.setRangeText(text, start, end, "end");
    el.dispatchEvent(new Event("input", { bubbles: true }));
  },

  paintExpr(el) {
    const hl = el.previousElementSibling;
    const i = Number(el.dataset.f.split(".")[1]);
    const res = this.results?.steps.get(i);
    const pos = res?.pos !== undefined && this.results?.exprs?.[i] === el.value ? res.pos : -1;
    hl.innerHTML = highlightExpr(el.value, pos) + " ";
    hl.scrollLeft = el.scrollLeft;
  },

  // ---------- rendering ----------
  render() {
    const s = this.state;
    const typeOpts = typeSuggestions(s.types);
    $("type-list").innerHTML = typeOpts.map((t) => `<option value="${esc(t)}">`).join("");
    $("types-count").textContent = s.types.length ? `${s.types.length}` : "optional";
    $("types-body").innerHTML = s.types.map((t, i) => `
      <div class="type-card">
        <div class="row">
          <label class="field grow"><span>Record name</span><input data-f="types.${i}.name" value="${esc(t.name)}" spellcheck="false" autocorrect="off" autocapitalize="off" placeholder="Order" class="mono"></label>
          <button type="button" class="icon-btn" data-act="del-type:${i}" aria-label="Remove type ${esc(t.name)}">${icon("trash")}</button>
        </div>
        ${t.fields.map((f, j) => `
          <div class="row sub">
            <input data-f="types.${i}.fields.${j}.name" value="${esc(f.name)}" aria-label="Field name" placeholder="field" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono">
            <input data-f="types.${i}.fields.${j}.type" value="${esc(f.type)}" aria-label="Field type" list="type-list" placeholder="int" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono">
            <button type="button" class="icon-btn" data-act="del-field:${i}:${j}" aria-label="Remove field ${esc(f.name)}">${icon("x")}</button>
          </div>`).join("")}
        <button type="button" class="btn btn-ghost btn-xs" data-act="add-field:${i}">${icon("plus")}Field</button>
      </div>`).join("") || `<p class="muted small">Records give a list of objects a shape, e.g. <code>Order { price: double, qty: int }</code>, so steps can write <code>o.price</code>.</p>`;

    const inputRows = s.inputs.map((inp, i) => `
      <div class="b-row" data-input="${i}">
        <div class="b-grid inputs-grid">
          <input data-f="inputs.${i}.name" value="${esc(inp.name)}" aria-label="Input name" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono step-name" placeholder="name">
          <input data-f="inputs.${i}.type" value="${esc(inp.type)}" aria-label="Type" list="type-list" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono" placeholder="type, e.g. int">
          <input data-f="inputs.${i}.def" value="${esc(inp.def)}" aria-label="Default (optional)" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono" placeholder="no default">
          <div class="sample">
            <input data-f="inputs.${i}.sample" value="${esc(inp.sample)}" aria-label="Test value" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono" placeholder="${esc(placeholderFor(inp.type.trim(), s.types))}">
            ${inp.sample ? "" : `<button type="button" class="link-btn fill" data-act="fill:${i}" title="Fill in an example value">example</button>`}
          </div>
          <div class="row-actions">
            <button type="button" class="out-btn" data-act="out:inputs:${i}" aria-pressed="${inp.out}" title="Return this input as an output">Output</button>
            <button type="button" class="icon-btn" data-act="del-input:${i}" aria-label="Remove input ${esc(inp.name)}">${icon("trash")}</button>
          </div>
        </div>
        <div class="b-msg" data-msg="inputs.${i}"></div>
      </div>`).join("");
    $("inputs-body").innerHTML = inputRows
      ? `<div class="b-head inputs-grid" aria-hidden="true"><span>Name</span><span>Type</span><span>Default <em>optional</em></span><span>Test value</span><span></span></div>${inputRows}`
      : `<p class="muted small">No inputs yet. Inputs are the data a device passes in, e.g. a temperature or a list of orders.</p>`;

    $("steps-body").innerHTML = s.steps.map((st, i) => `
      <div class="b-row step" data-step="${i}">
        <div class="b-grid steps-grid">
          <input data-f="steps.${i}.name" value="${esc(st.name)}" aria-label="Step name" spellcheck="false" autocorrect="off" autocapitalize="off" class="mono step-name" placeholder="name">
          <span class="eq" aria-hidden="true">=</span>
          <div class="expr"><pre class="expr-hl" aria-hidden="true"></pre><input data-f="steps.${i}.expr" class="expr-in" value="${esc(st.expr)}" aria-label="Expression for ${esc(st.name || "step")}" spellcheck="false" autocorrect="off" autocapitalize="off" autocomplete="off" placeholder="an expression, e.g. price * 2"></div>
          <div class="row-actions">
            <button type="button" class="out-btn" data-act="out:steps:${i}" aria-pressed="${st.out}" title="Return this step as an output">Output</button>
            <button type="button" class="icon-btn" data-act="up:${i}" aria-label="Move up" ${i === 0 ? "disabled" : ""}>${icon("up")}</button>
            <button type="button" class="icon-btn" data-act="down:${i}" aria-label="Move down" ${i === s.steps.length - 1 ? "disabled" : ""}>${icon("down")}</button>
            <button type="button" class="icon-btn" data-act="del-step:${i}" aria-label="Remove step ${esc(st.name)}">${icon("trash")}</button>
          </div>
        </div>
        <div class="b-msg" data-msg="steps.${i}"></div>
      </div>`).join("") || `<p class="muted small">No steps yet. A step is a named expression such as <code>total = price * qty</code>. Steps can use inputs and other steps.</p>`;

    for (const el of $("builder").querySelectorAll(".expr-in")) {
      el.addEventListener("scroll", () => { el.previousElementSibling.scrollLeft = el.scrollLeft; });
      el.addEventListener("keyup", () => { el.previousElementSibling.scrollLeft = el.scrollLeft; });
      this.paintExpr(el);
    }
    this.renderHelpers();
    this.updateProgress();
    this.run();
  },

  renderHelpers() {
    const s = this.state;
    const idx = this.focusStep >= 0 && this.focusStep < s.steps.length ? this.focusStep : s.steps.length - 1;
    const self = s.steps[idx]?.name.trim();
    const names = [...s.inputs.map((i) => i.name.trim()), ...s.steps.map((st) => st.name.trim())].filter((n) => n && n !== self);
    $("helpers").innerHTML = idx < 0 ? "" : `
      <span class="helpers-label">Insert into <code>${esc(self || "step")}</code></span>
      ${names.map((n) => `<button type="button" class="ins name" data-act="insert" data-text="${esc(n)}">${esc(n)}</button>`).join("")}
      ${SNIPPETS.map((sn) => `<button type="button" class="ins" data-act="insert" data-text="${esc(sn.text)}">${esc(sn.label)}</button>`).join("")}
      <a class="ins link" href="#reference">${icon("book")}All functions</a>`;
  },

  updateProgress() {
    const s = this.state;
    const has = {
      inputs: s.inputs.some((i) => i.name.trim()),
      steps: s.steps.some((st) => st.name.trim() && st.expr.trim()),
      outputs: s.inputs.some((i) => i.out) || s.steps.some((st) => st.out),
    };
    for (const k of Object.keys(has)) $(`prog-${k}`).classList.toggle("done", has[k]);
    $("build-hint").textContent = !has.inputs ? "Start with an input: the data a device passes in."
      : !has.steps ? "Now add a step: an expression that uses your inputs."
      : !has.outputs ? "Mark at least one step as an output. That's what the rule returns."
      : "Looking good. Share it with a link, or switch to JSON to see the raw rule.";
  },

  renderResults() {
    const r = this.results, s = this.state;
    r.exprs = s.steps.map((st) => st.expr);
    for (const el of $("builder").querySelectorAll("[data-msg]")) {
      const [kind, i] = el.dataset.msg.split(".");
      const res = r[kind].get(Number(i));
      let html = "", cls = "";
      if (res?.error) { html = `${icon("alert")}<span>${esc(res.error)}</span>`; cls = "err"; }
      else if (res?.blocked) { html = `<span>Waits for <code>${esc(res.blocked)}</code>, which has an error</span>`; cls = "wait"; }
      else if (res && "value" in res) { html = `<span class="arrow" aria-hidden="true">→</span>${prettyValue(res.value)}`; cls = "ok"; }
      el.className = `b-msg ${cls}`;
      el.innerHTML = html;
      el.closest(".b-row")?.classList.toggle("has-err", cls === "err");
    }
    for (const el of $("builder").querySelectorAll(".expr-in")) this.paintExpr(el);
    const st = $("build-status");
    st.className = `status ${r.out ? "ok" : "err"}`;
    st.querySelector("span:last-child").textContent = r.out ? "ok" : "error";
    this.renderOutputs();
    this.renderProgram();
  },

  renderOutputs() {
    const r = this.results;
    if (!r) return;
    $("build-result").innerHTML = r.out ? renderOutputs(r.out) : renderError(r.global?.title ?? "Error", r.global?.msg ?? "", "The rows marked in red show where.");
  },

  renderProgram() {
    for (const b of document.querySelectorAll("[data-ptab]")) b.setAttribute("aria-pressed", String(b.dataset.ptab === this.programTab));
    $("build-json").innerHTML = this.programTab === "inputs" ? highlightJson(fmt(this.data().data)) : highlightJson(fmt(this.program()), true);
  },

  shareHash() {
    return "build=" + b64.enc(JSON.stringify(this.state));
  },
};

function freeName(base, s) {
  const taken = new Set([...s.inputs, ...s.steps, ...s.types].map((x) => x.name.trim()));
  if (!taken.has(base)) return base;
  for (let i = 2; ; i++) if (!taken.has(`${base}${i}`)) return `${base}${i}`;
}

function typeSuggestions(types) {
  const recs = types.map((t) => t.name.trim()).filter(Boolean);
  return [...PRIMITIVE_TYPES, ...recs, ...["int", "double", "string", "bool", "json", ...recs].map((t) => `list<${t}>`)];
}

/** An example value for a type, e.g. [1, 2, 3] for list<int>. */
function placeholderFor(type, types, depth = 0) {
  const list = /^list<(.+)>$/.exec(type);
  if (list) {
    const inner = placeholderFor(list[1].trim(), types, depth + 1);
    return `[${inner}, ${list[1].trim() === "int" ? "2" : list[1].trim() === "double" ? "2.5" : inner}]`;
  }
  const rec = types.find((t) => t.name.trim() === type);
  if (rec && depth < 3) return `{ ${rec.fields.filter((f) => f.name.trim()).map((f) => `"${f.name.trim()}": ${placeholderFor(f.type.trim(), types, depth + 1)}`).join(", ")} }`;
  return { bool: "true", int: "1", double: "1.5", string: depth ? '"text"' : "text", json: '{ "key": "value" }' }[type] ?? "";
}
