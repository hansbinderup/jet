// Reference view: the language, rendered from spec/jet.spec.json at build time
// so it always matches the runtime on this page.

const GROUPS = [
  { id: "lists", title: "Lists", blurb: "The for family and other list helpers. Lambdas (x => …) can read every name in scope." },
  { id: "strings", title: "Strings", blurb: "Text helpers." },
  { id: "json", title: "JSON values", blurb: "Work with untyped json data: read members, then convert with as_*. Everything else stays typed." },
  { id: "math", title: "Math", blurb: "Numbers. An int argument is promoted to double where a double is expected." },
  { id: "dates", title: "Dates", blurb: "A time is an int of Unix seconds, always read in UTC. There is no now(): pass the current time as an input." },
  { id: "conversions", title: "Conversions", blurb: "Convert between int, double and string explicitly; Jet never converts implicitly (except int to double)." },
  { id: "other", title: "Other", blurb: "" },
];

function params(sig) {
  const arrow = sig.lastIndexOf("->");
  const out = [];
  let depth = 0, cur = "";
  for (const c of sig.slice(0, arrow)) {
    if (c === "<") depth++;
    if (c === ">") depth--;
    if (c === "," && depth === 0) { out.push(cur.trim()); cur = ""; } else cur += c;
  }
  if (cur.trim()) out.push(cur.trim());
  return { params: out, result: sig.slice(arrow + 2).trim() };
}

const DATE_FUNCTIONS = ["time", "date", "datetime", "year", "month", "day", "hour", "minute", "second", "weekday", "add_days", "add_months", "days_between"];

function groupOf(m) {
  if (DATE_FUNCTIONS.includes(m.name)) return "dates";
  if (["int", "double", "string"].includes(m.name)) return "conversions";
  const first = params(m.overloads[0].sig).params[0] ?? "";
  if (first.startsWith("list")) return "lists";
  if (first === "json") return "json";
  if (first === "string") return "strings";
  if (first === "int" || first === "double") return "math";
  return "other";
}

/** A readable call such as xs.take(n) or a.max(b), naming arguments by type. */
function usage(name, sig) {
  const { params: ps } = params(sig);
  const used = {};
  const pick = (t) => {
    const pool = t.startsWith("list") ? ["xs", "ys", "zs"] : t.startsWith("fn") ? null
      : { int: ["n", "m", "k"], double: ["x", "y", "z"], string: ["s", "t", "u"], json: ["j", "key"], bool: ["b", "c"] }[t] ?? ["r", "q"];
    if (!pool) {
      const inner = params(t.slice(3, -1) + " -> x").params;
      return `x => ${/bool$/.test(inner[1] ?? "") ? "cond" : "…"}`;
    }
    const k = t.startsWith("list") ? "list" : t;
    used[k] = (used[k] ?? -1) + 1;
    return pool[used[k]] ?? `${pool[0]}${used[k]}`;
  };
  const same = ps.length >= 2 && ps.every((p) => p === ps[0]) && ["int", "double"].includes(ps[0]);
  const names = same ? ["a", "b", "c", "d"].slice(0, ps.length) : ps.map(pick);
  if (name === "string" && ps[0] === "string") names[0] = "s";
  return `${names[0]}.${name}(${names.slice(1).join(", ")})`;
}

/** Overloads that read the same (same call shape, doc and errors) are shown once. */
function groupOverloads(m) {
  const groups = [];
  for (const o of m.overloads) {
    const call = usage(m.name, o.sig), doc = o.doc ?? "", errors = o.errors ?? [];
    const key = `${call}|${doc}|${errors.join(",")}`;
    const g = groups.find((x) => x.key === key);
    if (g) g.sigs.push(o.sig);
    else groups.push({ key, call, doc, errors, sigs: [o.sig] });
  }
  return groups;
}

/** Example rows ("expr → result"), checked by conformance/cases/spec-examples.json. Each opens in the sandbox. */
const refExamples = [];
function exampleRows(examples, cls = "") {
  if (!examples?.length) return "";
  return `<div class="ex-list ${cls}">${examples.map((ex) => {
    refExamples.push(ex);
    return `<button type="button" class="ex-row" data-ex="${refExamples.length - 1}" title="Open in the sandbox">
      <code class="ex-expr">${highlightExpr(ex.expr)}</code><span class="ex-out"><span class="ex-arrow" aria-label="gives">→</span><code class="ex-result">${highlightExpr(ex.shown ?? JSON.stringify(ex.result))}</code></span>
      <span class="ex-try">${icon("play")}Try</span></button>`;
  }).join("")}</div>`;
}

function tryExample(ex) {
  const data = Object.fromEntries(Object.entries(SPEC.example_inputs ?? {}).filter(([k]) => !k.startsWith("$") && new RegExp(`\\b${k}\\b`).test(ex.expr)));
  const program = { jet: SPEC.version, inputs: Object.fromEntries(Object.keys(data).map((k) => [k, "json"])), steps: { result: ex.expr }, outputs: ["result"] };
  if (!Object.keys(data).length) delete program.inputs;
  loadExample(null, { program: fmt(program), inputs: fmt(data), title: `Example: ${ex.expr}`, summary: "An example from the Reference. Change the expression and the output updates." });
  history.pushState(null, "", `#${playShareHash()}`);
  go("play", { keepHash: true });
}

const reference = {
  built: false,

  build() {
    if (this.built) return;
    this.built = true;
    const groups = new Map(GROUPS.map((g) => [g.id, []]));
    for (const m of SPEC.methods) groups.get(groupOf(m)).push(m);
    const usedGroups = GROUPS.filter((g) => groups.get(g.id).length);

    $("ref-toc").innerHTML = `
      <a href="#reference/program">Program format</a>
      <a href="#reference/types">Types</a>
      <a href="#reference/syntax">Syntax</a>
      <a href="#reference/operators">Operators</a>
      <span class="toc-label">Functions</span>
      ${usedGroups.map((g) => `<a href="#reference/${g.id}">${g.title} <span class="count">${groups.get(g.id).length}</span></a>`).join("")}
      <a href="#reference/host">Host functions</a>
      <a href="#reference/errors">Errors</a>`;

    const fnCard = (m) => `
      <article class="fn-card" id="ref-${esc(m.name)}" data-search="${esc([m.name, ...m.overloads.flatMap((o) => [o.sig, o.doc ?? ""]), ...(m.examples ?? []).map((x) => x.expr)].join(" ").toLowerCase())}">
        <header>
          <h4><a href="#reference/${esc(m.name)}" class="anchor">${esc(m.name)}</a></h4>
          <button type="button" class="btn btn-ghost btn-xs" data-copy="${esc(usage(m.name, m.overloads[0].sig))}" title="Copy an example call">${icon("copy")}Copy</button>
        </header>
        <ul class="overloads">${groupOverloads(m).map((g) => `<li>
            <div class="sig"><code class="call">${highlightExpr(g.call)}</code>${g.sigs.map((sig) => {
              const { params: ps, result } = params(sig);
              return `<code class="types">${ps.map(highlightType).join('<span class="t-punc">, </span>')} <span class="t-punc">→</span> ${highlightType(result)}</code>`;
            }).join("")}</div>
            ${g.doc ? `<p>${esc(g.doc)}</p>` : ""}
            ${g.errors.length ? `<p class="errs">${g.errors.map((e) => `<span class="err-chip">${esc(e)}</span>`).join("")}</p>` : ""}
          </li>`).join("")}</ul>
        ${exampleRows(m.examples)}
      </article>`;
    const orderNote = SPEC.example_inputs?.order ? `<div class="ex-note"><p class="note">Examples that read <code>order</code> use this json input. Press an example to open it in the sandbox.</p><pre class="code-block">${highlightJson(fmt(SPEC.example_inputs.order))}</pre></div>` : "";

    const opRows = [];
    const exCell = (k, op) => k === 0 ? `<td class="ex-cell" rowspan="${op.overloads.length}">${exampleRows(op.examples, "compact")}</td>` : "";
    for (const b of [...SPEC.binary].sort((x, y) => y.prec - x.prec)) {
      for (const [k, o] of b.overloads.entries()) {
        const { params: ps, result } = params(o.sig);
        opRows.push(`<tr data-search="${esc(`${b.token} ${o.sig} ${o.doc ?? ""}`.toLowerCase())}"${k === 0 ? ' class="op-first"' : ""}>
          <td class="tok">${k === 0 ? `<code>${esc(b.token)}</code>` : ""}</td>
          <td class="prec">${k === 0 ? b.prec : ""}</td>
          <td><code>${highlightType(ps[0])} <span class="t-op">${esc(b.token)}</span> ${highlightType(ps[1])}</code></td>
          <td><code>${highlightType(result)}</code></td>
          <td>${esc(o.doc ?? "")}${o.errors?.length ? ` ${o.errors.map((e) => `<span class="err-chip">${esc(e)}</span>`).join("")}` : ""}</td>${exCell(k, b)}</tr>`);
      }
    }
    for (const u of SPEC.unary) for (const [k, o] of u.overloads.entries()) {
      const { params: ps, result } = params(o.sig);
      opRows.push(`<tr data-search="${esc(`${u.token} ${o.sig}`.toLowerCase())}"${k === 0 ? ' class="op-first"' : ""}><td class="tok">${k === 0 ? `<code>${esc(u.token)}x</code>` : ""}</td><td class="prec">${k === 0 ? "unary" : ""}</td><td><code><span class="t-op">${esc(u.token)}</span>${highlightType(ps[0])}</code></td><td><code>${highlightType(result)}</code></td><td>${esc(o.doc ?? "")}${o.errors?.length ? ` ${o.errors.map((e) => `<span class="err-chip">${esc(e)}</span>`).join("")}` : ""}</td>${exCell(k, u)}</tr>`);
    }
    for (const [k, o] of SPEC.index.overloads.entries()) {
      const { params: ps, result } = params(o.sig);
      opRows.push(`<tr data-search="${esc(`[] index ${o.sig} ${o.doc ?? ""}`.toLowerCase())}"${k === 0 ? ' class="op-first"' : ""}><td class="tok">${k === 0 ? "<code>x[i]</code>" : ""}</td><td class="prec">${k === 0 ? "postfix" : ""}</td><td><code>${highlightType(ps[0])}<span class="t-punc">[</span>${highlightType(ps[1])}<span class="t-punc">]</span></code></td><td><code>${highlightType(result)}</code></td><td>${esc(o.doc ?? "")}${o.errors?.length ? ` ${o.errors.map((e) => `<span class="err-chip">${esc(e)}</span>`).join("")}` : ""}</td>${exCell(k, SPEC.index)}</tr>`);
    }

    const sample = EXAMPLES[0]?.program;
    $("ref-content").innerHTML = `
      <section id="ref-program" class="ref-sec">
        <h2>Program format</h2>
        <p class="lead">A rule is one JSON object. Steps are expressions that can use inputs and other steps, in any order: the runtime works out the order and rejects cycles.</p>
        <div class="anatomy">
          <pre class="code-block">${highlightJson(fmt(sample), true)}</pre>
          <dl>
            <dt><code>jet</code> <span class="req">required</span></dt><dd>Language version, <code>"${esc(SPEC.version)}"</code>.</dd>
            <dt><code>types</code></dt><dd>Record types: name → <code>{ field: type }</code>.</dd>
            <dt><code>inputs</code></dt><dd>Name → type, optionally with a default: <code>"bool = false"</code>. Inputs without a default are required.</dd>
            <dt><code>steps</code> <span class="req">required</span></dt><dd>Name → expression.</dd>
            <dt><code>outputs</code> <span class="req">required</span></dt><dd>The inputs and steps to return.</dd>
            <dt><code>description</code></dt><dd>Free text, ignored by the runtime.</dd>
          </dl>
        </div>
        <p class="note">Names match <code>[A-Za-z_][A-Za-z0-9_]*</code>, share one namespace, and can't be keywords: ${SPEC.keywords.map((k) => `<code>${esc(k)}</code>`).join(" ")}. ${SPEC.reserved.map((k) => `<code>${esc(k)}</code>`).join(" ")} are reserved for later: only record fields and JSON keys may use them.</p>
      </section>

      <section id="ref-types" class="ref-sec">
        <h2>Types</h2>
        <div class="type-grid">
          ${[["bool", "true, false", ""], ["int", "64-bit integer", "exact up to 2^53 in JavaScript"], ["double", "IEEE-754 number", "an int is accepted where a double is expected"], ["string", "UTF-8 text", "'single' or \"double\" quoted"], ["json", "any JSON value", "untyped data; read it with .key and convert with as_*"], ["list<T>", "ordered list", "[1, 2, 3]; [] takes its type from context"], ["Name", "a record from types", "fields are read with r.field"]]
            .map(([t, what, note]) => `<div class="type-tile"><code>${highlightType(t)}</code><strong>${esc(what)}</strong><span>${esc(note)}</span></div>`).join("")}
        </div>
        <p class="note">There is no null (outside <code>json</code>) and no implicit conversion except int → double.</p>
      </section>

      <section id="ref-syntax" class="ref-sec">
        <h2>Syntax</h2>
        <div class="syntax-grid">
          ${[["Conditionals", "if total > 100 then 'big' else 'small'", "c ? a : b is the same. Both branches must have the same type."],
             ["Lambdas", "orders.filter(o => o.qty > 0)", "Only as arguments to list methods; they can read every name in scope."],
             ["Methods or functions", "max(a, b) == a.max(b)", "Every method can also be called as a function with the receiver first."],
             ["Members and indexes", "orders[0].price", "Zero-based; out of range is a runtime error."],
             ["Lists", "country in ['DK', 'SE', 'NO']", "Literals with [..]; + concatenates lists of the same type."],
             ["Comparisons don't chain", "lo <= x && x <= hi", "a < b < c is a load error."]]
            .map(([t, code, note]) => `<div class="syntax-card"><h3>${esc(t)}</h3><code class="code-line">${highlightExpr(code)}</code><p>${esc(note)}</p></div>`).join("")}
        </div>
      </section>

      <section id="ref-operators" class="ref-sec">
        <h2>Operators</h2>
        <p class="lead">From loosest to tightest binding. Higher precedence binds tighter; <code>&&</code> and <code>||</code> only evaluate their right side when needed.</p>
        <div class="table-wrap"><table class="ops"><thead><tr><th>Operator</th><th>Prec.</th><th>Operands</th><th>Result</th><th>Notes</th><th>Examples</th></tr></thead><tbody>${opRows.join("")}</tbody></table></div>
        ${orderNote}
      </section>

      ${usedGroups.map((g) => `
        <section id="ref-${g.id}" class="ref-sec">
          <h2>${g.title}</h2>
          ${g.blurb ? `<p class="lead">${esc(g.blurb)}</p>` : ""}
          ${g.id === "json" ? orderNote : ""}
          <div class="fn-grid">${groups.get(g.id).map(fnCard).join("")}</div>
        </section>`).join("")}

      <section id="ref-host" class="ref-sec">
        <h2>Host functions</h2>
        <p class="lead">Apps can register their own functions with a signature; rules call them like methods and they are type-checked at load. These are the ones this page registers:</p>
        <div class="fn-grid">${Object.entries(SANDBOX_FUNCTIONS).map(([name, f]) => fnCard({ name, overloads: [{ sig: f.sig, doc: f.doc }] })).join("")}</div>
      </section>

      <section id="ref-errors" class="ref-sec">
        <h2>Errors</h2>
        <div class="syntax-grid">
          <div class="syntax-card"><h3>Load errors</h3><p>Bad syntax, unknown names, type mismatches and cycles are found when the rule is loaded, before anything runs. Messages name the place: <code>steps.total, column 12: unknown name 'qty'</code>.</p><a class="link" href="#load-error">See an example</a></div>
          <div class="syntax-card"><h3>Runtime errors</h3><p>Some problems depend on the inputs: integer division by zero, an index out of range, a missing json key. Those stop evaluation with a message.</p><a class="link" href="#runtime-error">See an example</a></div>
        </div>
      </section>
      <p class="muted small ref-foot">Generated from <code>spec/jet.spec.json</code>. The full text is in <a class="link" href="#docs/spec">the specification</a>.</p>`;

    $("ref-search").addEventListener("input", (e) => this.filter(e.target.value));
    $("ref-content").addEventListener("click", (e) => {
      const row = e.target.closest(".ex-row");
      if (row) tryExample(refExamples[+row.dataset.ex]);
    });
  },

  filter(q) {
    q = q.trim().toLowerCase();
    let shown = 0;
    for (const el of $("ref-content").querySelectorAll("[data-search]")) {
      const hit = !q || el.dataset.search.includes(q);
      el.hidden = !hit;
      if (hit) shown++;
    }
    for (const sec of $("ref-content").querySelectorAll(".ref-sec")) {
      const items = sec.querySelectorAll("[data-search]");
      sec.hidden = !!q && (items.length === 0 || [...items].every((i) => i.hidden));
    }
    $("ref-empty").hidden = !q || shown > 0;
  },

  scrollTo(id) {
    this.build();
    const el = id && ($(`ref-${id}`) ?? null);
    for (const a of $("ref-toc").querySelectorAll("a")) a.classList.toggle("on", a.getAttribute("href") === `#reference/${id}`);
    if (el) { el.scrollIntoView({ block: "start" }); el.classList.add("flash"); setTimeout(() => el.classList.remove("flash"), 1200); }
    else $("view-ref").querySelector(".ref-main").scrollTop = 0;
  },
};
