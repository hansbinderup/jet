// micro-jet view: Jet on microcontrollers. The programs come from demo/micro/ (inlined by build.py
// as MICRO), in C++ and C, as Zephyr apps; demo/check-micro.mjs builds and runs every one on
// a Cortex-M3 in QEMU in CI, and checks that they print what the other runtimes print for the same rules.

const micro = {
  built: false,
  lang: "cpp",

  build() {
    if (this.built) return;
    this.built = true;
    const saved = prefs.get("microLang", "cpp");
    this.lang = MICRO.languages.some((l) => l.id === saved) ? saved : MICRO.languages[0].id;

    $("micro-toc").innerHTML = `
      <a href="#micro/overview">Overview</a>
      <a href="#micro/install">Install</a>
      <a href="#micro/memory">Memory: buffer or pool</a>
      ${MICRO.scenarios.map((s) => `<a href="#micro/${esc(s.id)}">${esc(s.title)}</a>`).join("")}
      <a href="#micro/bytecode">Compile to bytecode</a>
      <a href="#micro/presets">Features and size</a>
      <span class="toc-label">Guide</span>
      <a href="#docs/micro">The micro-jet guide</a>
      <a href="#docs/bytecode">Bytecode</a>`;

    $("micro-langs").innerHTML = MICRO.languages
      .map((l) => `<button type="button" data-lang="${esc(l.id)}" aria-pressed="false">${esc(l.name)}</button>`).join("");
    $("micro-langs").addEventListener("click", (e) => {
      const b = e.target.closest("[data-lang]");
      if (b) { this.setLang(b.dataset.lang); setHash(`micro/${b.dataset.lang}`); }
    });

    const scenario = (id) => MICRO.scenarios.find((s) => s.id === id);
    const ruleFile = (r) => `
      <div class="snippet">
        <div class="snippet-head"><span class="file">${esc(r.name)}</span>
          <button type="button" class="btn btn-ghost btn-xs" data-copy-rule="${esc(r.name)}">${icon("copy")}Copy</button></div>
        <pre class="code-block">${highlightJson(r.text.trimEnd(), true)}</pre>
      </div>`;
    const presets = MICRO.presets;

    $("micro-content").innerHTML = `
      <section id="micro-overview" class="ref-sec">
        <h2>Overview</h2>
        <p class="lead">micro-jet runs Jet rules on devices such as the ESP32 and Cortex-M chips. A rule written and
          tested in the sandbox runs on the device unchanged, and gives the same answer as on the server.</p>
        <div class="micro-facts">
          ${MICRO.facts.map((f) => `<div class="micro-fact"><h3>${esc(f.title)}</h3><p>${esc(f.text)}</p></div>`).join("")}
        </div>
      </section>

      <section id="micro-install" class="ref-sec">
        <h2>Install</h2>
        <p class="lead">On Zephyr, Jet is a West module: add it to your manifest and turn it on in Kconfig. Elsewhere,
          a CMake package with one target, <code>microjet::microjet</code>, or, as in ESP-IDF, <code>microjet.h</code>
          (and <code>microjet.hpp</code> for C++) copied into a component.</p>
        <div class="use-stack">
          ${[["zephyr", "Zephyr: west.yml and prj.conf"], ["cmake", "CMakeLists.txt"], ["espidf", "ESP-IDF: components/microjet/CMakeLists.txt"]].map(([k, file]) => `
          <div class="snippet">
            <div class="snippet-head"><span class="file">${esc(file)}</span>
              <button type="button" class="btn btn-ghost btn-xs" data-copy-install="${k}">${icon("copy")}Copy</button></div>
            <pre class="code-block">${esc(MICRO.install[k])}</pre>
          </div>`).join("")}
        </div>
      </section>

      <section id="micro-memory" class="ref-sec">
        <h2>Memory: a fixed buffer or a pool</h2>
        <p class="lead">micro-jet never calls malloc. You choose where its memory comes from, for each program, and
          both give the same results: start with a buffer, move to a pool when a device keeps more rules.</p>
        <div class="micro-memory">
          ${MICRO.memory.map((m) => `
            <a class="micro-card" href="#micro/${esc(m.scenario)}">
              <h3>${esc(m.title)}</h3>
              <p class="for">${esc(m.for)}</p>
              <ul>${m.points.map((p) => `<li>${esc(p)}</li>`).join("")}</ul>
              <span class="more">${esc(scenario(m.scenario).title)} ${icon("right")}</span>
            </a>`).join("")}
        </div>
      </section>

      ${MICRO.scenarios.map((s) => `
        <section id="micro-${esc(s.id)}" class="ref-sec">
          <h2>${esc(s.title)}</h2>
          <p class="lead">${esc(s.summary)}${s.same_as ? ` The other runtimes print the same: <a class="link" href="#use/${esc(s.same_as)}">compare</a>.` : ""}</p>
          <div class="use-stack">
            ${MICRO.languages.map((l) => `
              <div class="snippet lang-only" data-for="${esc(l.id)}">
                <div class="snippet-head"><span class="file">${esc(s.id)}.${esc(l.ext)}</span>
                  <button type="button" class="btn btn-ghost btn-xs" data-copy-code="${esc(s.id)}">${icon("copy")}Copy</button></div>
                <pre class="code-block">${highlightCode(s.code[l.id].trimEnd(), l.id)}</pre>
                <div class="snippet-head sub"><span class="file">prints</span></div>
                <pre class="code-block prints">${esc(s.prints.join("\n"))}</pre>
              </div>`).join("")}
            ${s.rules.map(ruleFile).join("")}
          </div>
        </section>`).join("")}

      ${this.bytecodeSection()}

      <section id="micro-presets" class="ref-sec">
        <h2>Features and size</h2>
        <p class="lead">Pick a preset with <code>MICROJET_PRESET</code>, then switch single features on or off. A rule that needs
          a feature the build leaves out fails to load with the code <code>unsupported</code>, so a device never runs a
          rule differently from the server. Flash for micro-jet's own code at <code>-Os</code>:</p>
        <div class="table-wrap">
          <table class="ops">
            <thead><tr><th>Preset</th><th>Builds in</th>${presets.targets.map((t) => `<th class="kb">${esc(t)}</th>`).join("")}</tr></thead>
            <tbody>${presets.rows.map((r) => `<tr><td><code>${esc(r.name)}</code></td><td>${esc(r.has)}</td>${r.kb.map((k) => `<td class="kb">${k} KB</td>`).join("")}</tr>`).join("")}</tbody>
          </table>
        </div>
        <p class="note">Flags, each 1 or 0 on top of the preset:</p>
        <div class="table-wrap">
          <table class="ops">
            <tbody>${presets.flags.map(([flag, what]) => `<tr><td><code>${esc(flag)}</code></td><td>${esc(what)}</td></tr>`).join("")}</tbody>
          </table>
        </div>
      </section>
      <p class="muted small ref-foot">Every program on this page is a Zephyr app, built and run in C and C++ on a Cortex-M3 (in QEMU) by CI, from <a class="link" href="https://github.com/hansbinderup/jet/tree/main/demo/micro" target="_blank" rel="noopener">demo/micro</a>.</p>`;

    $("micro-content").addEventListener("click", (e) => {
      const b = e.target.closest("button");
      if (!b) return;
      if (b.dataset.copyCode) copyText(scenario(b.dataset.copyCode).code[this.lang], "Code copied");
      else if (b.dataset.copyInstall) copyText(MICRO.install[b.dataset.copyInstall], "Copied");
      else if (b.dataset.copyRule) copyText(MICRO.rules[b.dataset.copyRule], "Rule copied");
      else if (b.dataset.copyLoad) copyText(BYTECODE_LOAD[this.lang], "Code copied");
      else if (b.dataset.bcTarget) this.setTarget(b.dataset.bcTarget);
      else if (b.dataset.bcAction) this.bytecodeAction(b.dataset.bcAction);
    });
    this.bindBytecode();
    this.setLang(this.lang);
  },

  // ---------- Compile to bytecode: the JavaScript runtime's toBytecode, live in the page ----------

  bc: { editor: null, target: "full", bytes: null, name: "rule" },

  bytecodeSection() {
    const ruleOptions = [
      ...Object.keys(MICRO.rules).map((name) => `<option value="micro:${esc(name)}">${esc(name)}</option>`),
      `<optgroup label="Sandbox examples">${EXAMPLES.map((ex) => `<option value="example:${esc(ex.id)}">${esc(ex.title)}</option>`).join("")}</optgroup>`,
    ].join("");
    return `
      <section id="micro-bytecode" class="ref-sec">
        <h2>Compile to bytecode</h2>
        <p class="lead">A device can load a rule compiled ahead of time instead of its JSON: no parser and no type checker
          on the device, so it loads 50 to 150 times faster in less than half the memory, and a bytecode-only build needs
          less than half the flash. Compile on your server with <a class="link" href="#use/compile-for-micro">any runtime</a>
          or with <code>jet-cli</code>; here the JavaScript runtime compiles in your browser. Pick or edit a rule and the
          build of micro-jet it is for. <a class="link" href="#docs/bytecode">More in the Bytecode guide</a>.</p>
        <div class="bc-bar">
          <label class="field"><span>Rule</span><select class="select" id="bc-rule" aria-label="Rule to compile">${ruleOptions}</select></label>
          <div class="field"><span>Device build</span>
            <div class="seg" id="bc-target" role="group" aria-label="micro-jet preset">
              ${[["full", "Full"], ["numeric", "Numeric"], ["minimal", "Minimal"]].map(([id, label]) => `<button type="button" data-bc-target="${id}" aria-pressed="false">${label}</button>`).join("")}
            </div>
          </div>
        </div>
        <div class="bc-grid">
          <div class="panel">
            <div class="panel-head">Rule (JSON)<span class="hint">edit to recompile</span></div>
            <div class="editor" id="bc-editor"></div>
          </div>
          <div class="panel">
            <div class="panel-head">Bytecode<span class="hint" id="bc-size"></span></div>
            <div class="bc-out" id="bc-out"></div>
            <div class="bc-actions">
              <button type="button" class="btn btn-ghost btn-xs" data-bc-action="download">${icon("down")}Download .jetb</button>
              <button type="button" class="btn btn-ghost btn-xs" data-bc-action="c-array">${icon("copy")}Copy as a C array</button>
              <button type="button" class="btn btn-ghost btn-xs" data-bc-action="hex">${icon("copy")}Copy hex</button>
            </div>
          </div>
        </div>
        <div class="use-stack">
          <div class="snippet">
            <div class="snippet-head"><span class="file">the same from the command line</span>
              <button type="button" class="btn btn-ghost btn-xs" data-copy-install="jetcli">${icon("copy")}Copy</button></div>
            <pre class="code-block">${esc(MICRO.install.jetcli)}</pre>
          </div>
          ${MICRO.languages.map((l) => `
            <div class="snippet lang-only" data-for="${esc(l.id)}">
              <div class="snippet-head"><span class="file">load it on the device (${esc(l.name)})</span>
                <button type="button" class="btn btn-ghost btn-xs" data-copy-load="1">${icon("copy")}Copy</button></div>
              <pre class="code-block">${highlightCode(BYTECODE_LOAD[l.id], l.id)}</pre>
            </div>`).join("")}
        </div>
      </section>`;
  },

  bindBytecode() {
    this.bc.editor = new Editor($("bc-editor"), { exprKeys: true, label: "Rule to compile (Jet program JSON)", onChange: () => this.compileSoon() });
    $("bc-rule").addEventListener("change", () => this.pickRule($("bc-rule").value));
    this.setTarget(prefs.get("bytecodeTarget", "full"), false);
    this.pickRule($("bc-rule").value);
  },

  pickRule(value) {
    const [kind, id] = [value.slice(0, value.indexOf(":")), value.slice(value.indexOf(":") + 1)];
    if (kind === "micro") {
      this.bc.name = id.replace(/\.jet\.json$/, "");
      this.bc.editor.value = MICRO.rules[id].trimEnd();
    } else {
      const ex = EXAMPLES.find((e) => e.id === id);
      this.bc.name = id;
      this.bc.editor.value = JSON.stringify(ex.program, null, 2);
    }
    this.compile();
  },

  setTarget(id, recompile = true) {
    if (!["full", "numeric", "minimal"].includes(id)) id = "full";
    this.bc.target = id;
    prefs.set("bytecodeTarget", id);
    for (const b of $("bc-target").querySelectorAll("button")) b.setAttribute("aria-pressed", String(b.dataset.bcTarget === id));
    if (recompile) this.compile();
  },

  compileSoon() {
    clearTimeout(this.bc.timer);
    this.bc.timer = setTimeout(() => this.compile(), 150);
  },

  compile() {
    const text = this.bc.editor.value;
    let bytes;
    try {
      bytes = JetBytecode.toBytecode(text, { functions: DEVICE_FUNCTIONS, target: JetBytecode.Target[this.bc.target] });
    } catch (e) {
      this.bc.bytes = null;
      this.bc.editor.markLine(e.line ? e.line - 1 : -1);
      $("bc-size").textContent = "";
      const why = e.code === "unsupported"
        ? "This build of micro-jet can't run the rule, so it would refuse the bytecode. Pick a larger build, or change the rule."
        : "The rule has a problem, so it doesn't compile. Fix it here or in the sandbox.";
      $("bc-out").innerHTML = `<div class="error-box"><h3>${icon("alert")}${esc(e.code || "error")}</h3><pre>${esc(e.message)}</pre><p>${esc(why)}</p></div>`;
      this.setActions(false);
      return;
    }
    this.bc.bytes = bytes;
    this.bc.editor.markLine(-1);
    $("bc-size").textContent = `${bytes.length} bytes, JSON ${new TextEncoder().encode(text).length}`;
    $("bc-out").innerHTML = `${bytecodeFacts(bytes)}<pre class="code-block bc-hex">${esc(hexDump(bytes))}</pre>`;
    this.setActions(true);
  },

  setActions(on) {
    for (const b of $("micro-bytecode").querySelectorAll("[data-bc-action]")) b.disabled = !on;
  },

  bytecodeAction(what) {
    const bytes = this.bc.bytes;
    if (!bytes) return;
    if (what === "download") {
      const url = URL.createObjectURL(new Blob([bytes], { type: "application/octet-stream" }));
      const a = Object.assign(document.createElement("a"), { href: url, download: `${this.bc.name}.jetb` });
      document.body.append(a);
      a.click();
      a.remove();
      setTimeout(() => URL.revokeObjectURL(url), 1000);
    } else if (what === "c-array") {
      const ident = this.bc.name.replace(/[^A-Za-z0-9_]/g, "_").replace(/^(?=\d)/, "_");
      const rows = [];
      for (let i = 0; i < bytes.length; i += 12) rows.push("    " + [...bytes.slice(i, i + 12)].map((b) => `0x${b.toString(16).padStart(2, "0")}`).join(", ") + ",");
      copyText(`static const unsigned char ${ident}_jetb[${bytes.length}] = {\n${rows.join("\n")}\n};\n`, "C array copied");
    } else if (what === "hex") {
      copyText([...bytes].map((b) => b.toString(16).padStart(2, "0")).join(""), "Hex copied");
    }
  },

  setLang(id) {
    if (!MICRO.languages.some((l) => l.id === id)) return;
    this.lang = id;
    prefs.set("microLang", id);
    for (const b of $("micro-langs").querySelectorAll("button")) b.setAttribute("aria-pressed", String(b.dataset.lang === id));
    for (const el of $("micro-content").querySelectorAll(".lang-only")) el.hidden = el.dataset.for !== id;
  },

  /** `route` is what follows #micro/: a language id, a section id, or "<lang>/<section>". */
  show(route) {
    this.build();
    let section = "";
    for (const part of route.split("/").filter(Boolean)) {
      if (MICRO.languages.some((l) => l.id === part)) this.setLang(part);
      else section = part;
    }
    for (const a of $("micro-toc").querySelectorAll("a")) a.classList.toggle("on", a.getAttribute("href") === `#micro/${section}`);
    const el = section && $(`micro-${section}`);
    if (el) { el.scrollIntoView({ block: "start" }); el.classList.add("flash"); setTimeout(() => el.classList.remove("flash"), 1200); }
    else $("view-micro").querySelector(".ref-main").scrollTop = 0;
  },
};

/** Host functions the converter compiles with: the sandbox's, and reading() from the micro-jet
 * "Your own functions" program. Compiling records their names and signatures; it never calls them. */
const DEVICE_FUNCTIONS = { ...SANDBOX_FUNCTIONS, reading: { sig: "string -> double", fn: () => 0 } };

/** How each language loads the bytes on the device; shown under the converter. */
const BYTECODE_LOAD = {
  cpp: `#include <microjet/microjet.hpp>

static unsigned char buf[4096];

// bytes: a .jetb file, received over the air or built in as a C array
auto rules = microjet::from_bytecode(bytes, len, buf);
if (!rules) {
    printk("%s\\n", rules.problem().message);   // keep the rule you have
}`,
  c: `#include <microjet/microjet.h>

static unsigned char buf[4096];
static microjet_program prog;

/* bytes: a .jetb file, received over the air or built in as a C array */
microjet_problem problem;
if (microjet_load_bytecode(&prog, bytes, len, buf, sizeof buf, &problem) != MICROJET_OK) {
    printk("%s\\n", problem.message);   /* keep the rule you have */
}`,
};

/** The header of a .jetb file (SPEC.md, Bytecode), as a short list. */
function bytecodeFacts(b) {
  const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const hex = (n, w) => n.toString(16).padStart(w, "0");
  const verLen = b[20];
  const version = new TextDecoder().decode(b.slice(21, 21 + verLen));
  const p = 21 + verLen;
  const [records, inputs, outputs] = [0, 1, 2].map((k) => dv.getUint16(p + 2 * k, true));
  const facts = [
    ["format", `${b[4]}, Jet ${version}`],
    ["source hash", hex(dv.getBigUint64(12, true), 16)],
    ["tables", `${records} record type${records === 1 ? "" : "s"}, ${inputs} input${inputs === 1 ? "" : "s"}, ${outputs} output${outputs === 1 ? "" : "s"}`],
    ["CRC-32", hex(dv.getUint32(b.length - 4, true), 8)],
  ];
  return `<table class="rows bc-facts"><tbody>${facts.map(([k, v]) => `<tr><td class="name">${esc(k)}</td><td class="val">${esc(v)}</td></tr>`).join("")}</tbody></table>`;
}

/** Offset, 8 bytes in hex, and the printable ones as text. */
function hexDump(b) {
  const lines = [];
  for (let i = 0; i < b.length; i += 8) {
    const row = [...b.slice(i, i + 8)];
    const hexes = row.map((x) => x.toString(16).padStart(2, "0")).join(" ").padEnd(23, " ");
    lines.push(`${i.toString(16).padStart(4, "0")}  ${hexes}  ${row.map((x) => (x >= 32 && x < 127 ? String.fromCharCode(x) : ".")).join("")}`);
  }
  return lines.join("\n");
}
