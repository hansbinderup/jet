// The sandbox: one rule at a time, edited either as a guided form (builder.js)
// or as raw JSON (playground.js). Both modes edit the same rule: switching
// converts it, so nothing is lost. The explorer on the left opens your draft
// (kept in this browser), an example, or a rule from a link or the docs.

const BLANK_RULE = { types: [], inputs: [], steps: [] };

const sandbox = {
  mode: prefs.get("mode", "json") === "form" ? "form" : "json",
  doc: null, // { kind: "draft" } | { kind: "example", ex } | { kind: "custom", program, inputs, state, title, summary }
  edited: false,

  init() {
    for (const b of document.querySelectorAll("[data-mode]")) b.addEventListener("click", () => this.setMode(b.dataset.mode));
    for (const b of document.querySelectorAll("[data-mode-to]")) b.addEventListener("click", () => this.setMode(b.dataset.modeTo));
    $("reset").addEventListener("click", () => this.doc?.kind === "example" && this.open(this.doc));
    $("save-draft").addEventListener("click", () => this.saveAsDraft());
    builder.changed = () => this.markEdited();
    this.paintMode();
  },

  /** Opens a rule. `mode` forces Form or JSON (e.g. for #build links). */
  open(doc, { mode } = {}) {
    this.doc = doc;
    this.edited = false;
    if (mode) this.remember(mode);
    let title, summary;
    if (doc.kind === "draft") {
      builder.state = builder.savedDraft();
      title = "Your draft";
      summary = "Saved in this browser as you type. Open an example and press Save as draft to start from it.";
    } else if (doc.kind === "example") {
      title = doc.ex.title;
      summary = doc.ex.summary;
    } else {
      if (doc.state) builder.state = builder.normalize(doc.state);
      title = doc.title ?? "Shared rule";
      summary = doc.summary ?? "Opened from a link. Edit it, then share it again.";
    }
    if (doc.kind === "example") {
      rules.value = fmt(doc.ex.program);
      inputs.value = fmt(doc.ex.inputs ?? {});
    } else if (doc.kind === "draft" || doc.state) this.formToJson();
    else {
      rules.value = doc.program;
      inputs.value = doc.inputs;
    }

    $("title").textContent = title;
    $("summary").textContent = summary;
    $("reset").hidden = doc.kind !== "example";
    $("save-draft").hidden = doc.kind === "draft";
    for (const b of document.querySelectorAll(".ex-btn")) b.setAttribute("aria-current", String(b.dataset.id === this.id()));
    this.paintEdited();

    // The form needs a rule that parses; a broken shared rule opens as JSON.
    if (this.mode === "form" && (doc.kind === "draft" || doc.state)) builder.set(builder.state);
    else if (this.mode === "form" && !this.jsonToForm()) this.mode = "json";
    this.paintMode();
    if (this.mode === "json") playRun();
  },

  /** The explorer id of the open rule ("@draft", an example id, or ""). */
  id() {
    return this.doc?.kind === "draft" ? "@draft" : this.doc?.kind === "example" ? this.doc.ex.id : "";
  },

  /** The hash that reopens this rule. */
  hash() {
    if (this.doc?.kind === "draft") return "draft";
    if (this.doc?.kind === "example") return this.doc.ex.id;
    return this.shareHash();
  },

  shareHash() {
    return this.mode === "form" ? builder.shareHash() : playShareHash();
  },

  run() {
    this.mode === "form" ? builder.run() : playRun();
  },

  setMode(mode) {
    if (mode === this.mode) return;
    if (mode === "form" && !this.jsonToForm()) return toast("Fix the JSON first: the form needs a rule that parses");
    if (mode === "json") { this.formToJson(); playRun(); }
    this.remember(mode);
    this.paintMode();
    $(mode === "form" ? "builder" : "ws-json").querySelector("input, textarea")?.focus({ preventScroll: true });
  },

  remember(mode) {
    this.mode = mode;
    prefs.set("mode", mode);
  },

  /** Loads the JSON editors into the form. False if the JSON doesn't parse. */
  jsonToForm() {
    let program, data;
    try { program = JSON.parse(rules.value); data = JSON.parse(inputs.value || "{}"); } catch { return false; }
    if (!program || typeof program !== "object" || Array.isArray(program)) return false;
    builder.fromProgram(program, data && typeof data === "object" ? data : {});
    return true;
  },

  formToJson() {
    rules.value = fmt(builder.program());
    inputs.value = fmt(builder.data().data);
  },

  paintMode() {
    document.body.dataset.mode = this.mode;
    $("ws-json").hidden = this.mode !== "json";
    $("builder").hidden = this.mode !== "form";
    for (const b of document.querySelectorAll("[data-mode]")) b.setAttribute("aria-pressed", String(b.dataset.mode === this.mode));
  },

  markEdited() {
    if (this.doc?.kind === "draft" && this.mode === "json") {
      // The form saves the draft on every run; in JSON mode save it whenever it parses.
      try { prefs.set("builder", JSON.stringify(builder.stateFrom(JSON.parse(rules.value), JSON.parse(inputs.value || "{}")))); } catch { /* keep the last good draft */ }
    }
    if (!this.edited) { this.edited = true; this.paintEdited(); }
  },

  paintEdited() {
    $("modified").classList.toggle("on", this.edited && this.doc?.kind === "example");
  },

  /** Whether the saved draft has anything worth asking about before replacing it. */
  draftHasWork() {
    const d = builder.savedDraft();
    return JSON.stringify(d) !== JSON.stringify(builder.normalize(STARTER)) && JSON.stringify(d) !== JSON.stringify(builder.normalize(BLANK_RULE));
  },

  saveAsDraft() {
    let state;
    if (this.mode === "form") state = builder.state;
    else {
      try { state = builder.stateFrom(JSON.parse(rules.value), JSON.parse(inputs.value || "{}")); } catch { return toast("Fix the JSON first, then save it"); }
    }
    if (this.draftHasWork() && !confirm("Replace your draft with this rule?")) return;
    prefs.set("builder", JSON.stringify(state));
    this.open({ kind: "draft" });
    setHash(this.hash());
    toast("Saved as your draft");
  },

  newRule() {
    if (this.draftHasWork() && !confirm("Start a blank rule? This replaces your draft.")) return;
    prefs.set("builder", JSON.stringify(BLANK_RULE));
    this.open({ kind: "draft" }, { mode: "form" });
    setHash(this.hash());
    $("builder").querySelector('[data-act="add-input"]')?.focus();
  },
};
