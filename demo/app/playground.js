// Examples view: pick an example, edit the raw rule and inputs, see the outputs.

const play = { example: null, tab: "out", timer: 0 };
const rules = new Editor($("rules-editor"), { exprKeys: true, label: "Rules (Jet program JSON)", onChange: playEdited, complete: (text, pos) => completer.complete(text, pos) });
const inputs = new Editor($("inputs-editor"), { label: "Inputs (JSON)", onChange: playEdited });

function playEdited() {
  const ex = play.example;
  $("modified").classList.toggle("on", !!ex && (rules.value !== fmt(ex.program) || inputs.value !== fmt(ex.inputs ?? {})));
  if ($("auto").checked) {
    clearTimeout(play.timer);
    play.timer = setTimeout(playRun, 250);
  }
}

/** Finds the editor line for an error location such as "steps.total" or "inputs.country". */
function lineOf(src, where) {
  if (!where) return -1;
  const parts = where.split(".");
  const lines = src.split("\n");
  let section = -1;
  for (let i = 0; i < lines.length; i++) {
    if (section < 0 && lines[i].includes(`"${parts[0]}"`)) {
      section = i;
      if (parts.length === 1) return i;
    }
    if (section >= 0 && parts[1] && lines[i].includes(`"${parts[1]}"`) && (i > section || lines[i].indexOf(`"${parts[1]}"`) > lines[i].indexOf(`"${parts[0]}"`))) return i;
  }
  return section;
}

function jsonError(text, err) {
  const m = /position (\d+)/.exec(err.message) ?? /line (\d+) column (\d+)/.exec(err.message);
  if (!m) return { msg: err.message, line: -1 };
  const line = m.length === 3 ? Number(m[1]) - 1 : text.slice(0, Number(m[1])).split("\n").length - 1;
  return { msg: err.message, line };
}

/** Times a batch, since one evaluation is often below the browser's timer resolution. */
function timeEval(loaded, data) {
  const t0 = performance.now();
  const out = loaded.evaluate(data);
  let runs = 1;
  while (performance.now() - t0 < 15 && runs < 5000) { loaded.evaluate(data); runs++; }
  return { out, ms: (performance.now() - t0) / runs };
}

function playRun() {
  clearTimeout(play.timer);
  rules.markLine(-1);
  inputs.markLine(-1);
  play.last = null;
  let program, data;
  try { program = JSON.parse(rules.value); } catch (e) {
    const j = jsonError(rules.value, e);
    rules.markLine(j.line);
    return playError("Rules are not valid JSON", j.msg, "Fix the JSON syntax first; Jet checks the rules once the JSON parses.");
  }
  try { data = JSON.parse(inputs.value || "{}"); } catch (e) {
    const j = jsonError(inputs.value, e);
    inputs.markLine(j.line);
    return playError("Inputs are not valid JSON", j.msg);
  }

  const wantSteps = play.tab === "steps" && program && typeof program === "object" && program.steps && typeof program.steps === "object";
  const outputs = Array.isArray(program?.outputs) ? program.outputs : [];
  let loaded, tLoad, src;
  const t0 = performance.now();
  try {
    src = wantSteps ? { ...program, outputs: [...new Set([...Object.keys(program.steps), ...outputs])] } : program;
    loaded = new Program(src, { functions: SANDBOX_FUNCTIONS });
    tLoad = performance.now() - t0;
  } catch (e) {
    if (!(e instanceof JetError)) return playError("Unexpected error", String(e?.stack ?? e));
    // validate() lists every problem, not just the first one that loading stopped at.
    const problems = validate(src, { functions: SANDBOX_FUNCTIONS });
    if (!problems.length) problems.push({ code: e.code, message: e.bare ?? e.message, path: e.path ?? "program" });
    rules.markLines(problems.map((p) => lineOf(rules.value, p.path.replace(/\[\d+\]$/, ""))));
    setStatus("err", "error");
    $("result").innerHTML = renderProblems(problems, "Found while loading. A device would reject this upload before running anything.");
    $("timing").innerHTML = "<span>not run</span>";
    return;
  }
  try {
    const { out, ms } = timeEval(loaded, data);
    play.last = { out, marked: wantSteps ? new Set(outputs) : null };
    setStatus("ok", "ok");
    renderPlayResult();
    $("timing").innerHTML = `<span>load ${fmtMs(tLoad)}</span><span>evaluate ${fmtMs(ms)}</span>`;
  } catch (e) {
    if (e instanceof JetRuntimeError) {
      const where = /^(steps\.\w+|inputs\.\w+)/.exec(e.message)?.[1];
      if (where?.startsWith("inputs")) inputs.markLine(lineOf(inputs.value, where.split(".")[1]));
      else rules.markLine(lineOf(rules.value, where));
      return playError("Runtime error", e.message, "The rules loaded fine, but these inputs make them fail.", tLoad);
    }
    if (e instanceof JetError) return playError("Input error", e.message, undefined, tLoad);
    return playError("Unexpected error", String(e?.stack ?? e));
  }
}

function renderPlayResult() {
  if (play.last) $("result").innerHTML = renderOutputs(play.last.out, play.last.marked);
}
outputFormat.listeners.push(renderPlayResult);

function setStatus(kind, text) {
  $("status").className = `status ${kind}`;
  $("status-text").textContent = text;
}

function playError(title, msg, hint, tLoad) {
  setStatus("err", "error");
  $("result").innerHTML = renderError(title, msg, hint);
  $("timing").innerHTML = tLoad !== undefined ? `<span>load ${fmtMs(tLoad)}</span>` : "<span>not run</span>";
}

function renderExampleList(filter = "") {
  const q = filter.trim().toLowerCase();
  const cats = new Map();
  for (const ex of EXAMPLES) {
    const hay = `${ex.title} ${ex.category} ${ex.summary} ${Object.values(ex.program.steps ?? {}).join(" ")}`.toLowerCase();
    if (q && !hay.includes(q)) continue;
    if (!cats.has(ex.category)) cats.set(ex.category, []);
    cats.get(ex.category).push(ex);
  }
  const nav = $("examples");
  nav.innerHTML = cats.size ? "" : `<p class="ex-empty">No examples match.</p>`;
  for (const [cat, list] of cats) {
    const sec = document.createElement("div");
    sec.className = "cat";
    sec.innerHTML = `<h2>${esc(cat)}</h2>`;
    for (const ex of list) {
      const a = document.createElement("a");
      a.className = "ex-btn";
      a.href = `#${ex.id}`;
      a.textContent = ex.title;
      a.title = ex.summary;
      a.dataset.id = ex.id;
      a.setAttribute("aria-current", String(ex === play.example));
      sec.append(a);
    }
    nav.append(sec);
  }
}

function loadExample(ex, custom) {
  play.example = ex;
  play.loaded = true;
  $("title").textContent = ex ? ex.title : custom.title ?? "Shared rule";
  $("summary").textContent = ex ? ex.summary : custom.summary ?? "Opened from a link. Edit it, then share it again.";
  $("reset").hidden = !ex;
  rules.value = custom ? custom.program : fmt(ex.program);
  inputs.value = custom ? custom.inputs : fmt(ex.inputs ?? {});
  $("modified").classList.toggle("on", false);
  for (const b of document.querySelectorAll(".ex-btn")) b.setAttribute("aria-current", String(b.dataset.id === ex?.id));
  playRun();
}

function setPlayTab(tab) {
  play.tab = tab;
  $("tab-out").setAttribute("aria-selected", String(tab === "out"));
  $("tab-steps").setAttribute("aria-selected", String(tab === "steps"));
  playRun();
}

function playShareHash() {
  return "s=" + b64.enc(JSON.stringify({ p: rules.value, i: inputs.value }));
}

function renderFunctionsBox() {
  $("functions").innerHTML = Object.entries(SANDBOX_FUNCTIONS).map(([name, f]) => {
    const [args, result] = f.sig.split("->").map((s) => s.trim());
    return `<div class="fn"><code>${esc(name)}<span>(${esc(args)}) → ${esc(result)}</span></code><div>${esc(f.doc ?? "")}</div></div>`;
  }).join("");
}

$("run").addEventListener("click", () => (view.current === "build" ? builder.run() : playRun()));
$("reset").addEventListener("click", () => play.example && loadExample(play.example));
$("tab-out").addEventListener("click", () => setPlayTab("out"));
$("tab-steps").addEventListener("click", () => setPlayTab("steps"));
$("filter").addEventListener("input", (e) => renderExampleList(e.target.value));
$("auto").addEventListener("change", (e) => e.target.checked && playRun());
$("remix").addEventListener("click", () => {
  let program, data;
  try { program = JSON.parse(rules.value); data = JSON.parse(inputs.value || "{}"); } catch {
    return toast("Fix the JSON first, then open it in the builder");
  }
  builder.fromProgram(program, data);
  go("build");
});
