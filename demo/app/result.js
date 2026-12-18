// Output rendering, shared by the sandbox's JSON and Form modes. The user picks
// between a readable table ("Pretty") and the raw JSON a runtime returns.

const outputFormat = {
  value: prefs.get("format", "pretty"),
  listeners: [],
  set(v) {
    this.value = v;
    prefs.set("format", v);
    for (const b of document.querySelectorAll("[data-format]")) b.setAttribute("aria-pressed", String(b.dataset.format === v));
    for (const f of this.listeners) f();
  },
};

/** A Pretty / JSON segmented control. */
function formatToggle() {
  return `<div class="seg seg-sm" role="group" aria-label="Output format">
    <button type="button" data-format="pretty" aria-pressed="${outputFormat.value === "pretty"}">Pretty</button>
    <button type="button" data-format="json" aria-pressed="${outputFormat.value === "json"}">JSON</button>
  </div>`;
}

/** Every problem validate() found, each with where it is, its code and any hint. */
function renderProblems(problems, hint) {
  const title = problems.length === 1 ? "1 problem found while loading" : `${problems.length} problems found while loading`;
  const items = problems.map((p) => {
    const at = p.line ? `${p.path}, line ${p.line}, column ${p.column}` : p.path;
    return `<li><span class="problem-at">${esc(at)}</span> <span class="err-chip">${esc(p.code)}</span><div>${esc(p.message)}</div>` +
      `${p.hint ? `<div class="problem-hint">${esc(p.hint)}</div>` : ""}</li>`;
  }).join("");
  return `<div class="error-box"><h3>${icon("alert")}${esc(title)}</h3><ul class="problems">${items}</ul>${hint ? `<p>${esc(hint)}</p>` : ""}</div>`;
}

document.addEventListener("click", (e) => {
  const b = e.target.closest("[data-format]");
  if (b) outputFormat.set(b.dataset.format);
});

/** Renders one value readably: scalars inline, lists of records as a small table. */
function prettyValue(v) {
  if (v === null) return `<span class="t-lit">null</span>`;
  if (typeof v === "boolean") return `<span class="pill ${v ? "pill-true" : "pill-false"}">${v}</span>`;
  if (typeof v === "number") return `<span class="t-num">${esc(String(v))}</span>`;
  if (typeof v === "string") return v === "" ? `<span class="muted">(empty string)</span>` : `<span class="t-strv">${esc(v)}</span>`;
  if (Array.isArray(v)) {
    if (!v.length) return `<span class="muted">(empty list)</span>`;
    const recs = v.every((x) => x && typeof x === "object" && !Array.isArray(x));
    if (recs) {
      const cols = [...new Set(v.flatMap((x) => Object.keys(x)))];
      return `<table class="mini"><thead><tr>${cols.map((c) => `<th>${esc(c)}</th>`).join("")}</tr></thead><tbody>${
        v.map((x) => `<tr>${cols.map((c) => `<td>${c in x ? prettyValue(x[c]) : ""}</td>`).join("")}</tr>`).join("")
      }</tbody></table>`;
    }
    if (v.every((x) => x === null || typeof x !== "object")) {
      return `<span class="chips">${v.map((x) => `<span class="chip">${prettyValue(x)}</span>`).join("")}</span>`;
    }
  }
  return `<code class="inline-json">${highlightJson(fmt(v))}</code>`;
}

/**
 * Renders evaluation outputs.
 * @param out      output object from Program.evaluate
 * @param marked   names to badge as program outputs (used by "All steps")
 */
function renderOutputs(out, marked = null) {
  const names = Object.keys(out);
  if (!names.length) return `<p class="muted">No outputs. Mark a step as an output to see it here.</p>`;
  if (outputFormat.value === "json") {
    const text = JSON.stringify(out, null, 2);
    return `<div class="json-out"><button type="button" class="btn btn-ghost btn-xs copy-json" data-copy="${esc(text)}">${icon("copy")}Copy</button><pre>${highlightJson(text)}</pre></div>`;
  }
  return `<table class="rows">${names.map((k) =>
    `<tr><td class="name${marked?.has(k) ? " is-out" : ""}">${esc(k)}</td><td class="val">${prettyValue(out[k])}</td></tr>`).join("")}</table>`;
}

function renderError(title, msg, hint) {
  return `<div class="error-box"><h3>${icon("alert")}${esc(title)}</h3><pre>${esc(msg)}</pre>${hint ? `<p>${esc(hint)}</p>` : ""}</div>`;
}

document.addEventListener("click", (e) => {
  const b = e.target.closest("[data-copy]");
  if (b) copyText(b.dataset.copy);
});
