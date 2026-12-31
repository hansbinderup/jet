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
      <span class="toc-label first">Start</span>
      <a href="#micro/overview">Overview</a>
      <a href="#micro/install">Install</a>
      <a href="#micro/memory">Memory: buffer or pool</a>
      <span class="toc-label">Programs</span>
      ${MICRO.scenarios.map((s) => `<a href="#micro/${esc(s.id)}">${esc(s.title)}</a>`).join("")}
      <span class="toc-label">Bytecode</span>
      <a href="#micro/bytecode">Compile in your browser</a>
      <span class="toc-label">Build</span>
      <a href="#micro/presets">Features and size</a>
      <span class="toc-label">Guides</span>
      <a href="#docs/micro">The micro-jet guide</a>
      <a href="#docs/bytecode">Bytecode</a>
      <a href="#docs/jet-cli">jet-cli, the command line</a>`;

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
        <figure class="micro-paths">
          <div class="micro-diagram">${MICRO.diagram}</div>
          <figcaption>A device takes a rule as JSON and checks it itself, or as bytecode compiled ahead of time.
            <a class="link" href="#micro/bytecode">Compile one in your browser</a>, or read the <a class="link" href="#docs/bytecode">Bytecode guide</a>.</figcaption>
        </figure>
      </section>

      <section id="micro-install" class="ref-sec">
        <h2>Install</h2>
        <p class="lead">On Zephyr, Jet is a West module: add it to your manifest and turn it on in Kconfig. Elsewhere,
          a CMake package with one target, <code>microjet::microjet</code>, or, as in ESP-IDF, <code>microjet.h</code>
          (and <code>microjet.hpp</code> for C++) copied into a component.</p>
        <div class="use-stack">
          ${[["zephyr", "Zephyr: west.yml and prj.conf"], ["cmake", "CMakeLists.txt"], ["espidf", "ESP-IDF: components/microjet/CMakeLists.txt"], ["jetcli", "jet-cli: compile rules to bytecode on your computer"]].map(([k, file]) => `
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
        <p class="lead">Pick a preset with <code>MICROJET_PRESET</code>, then switch single features on or off. Or describe the
          device in a <code>jet.target.json</code> and let <a class="link" href="#docs/jet-cli/configure-the-device">jet-cli</a> write the flags.</p>
        <div class="callout callout-note" role="note">
          <p class="callout-title">${icon("info")}Note</p>
          <p>A rule that needs a feature the build leaves out fails to load with the code <code>unsupported</code>, so a
            device never runs a rule differently from the server.</p>
        </div>
        <p>Flash for micro-jet's own code at <code>-Os</code>:</p>
        <div class="field size-pick"><span>The device loads</span>
          <div class="seg" id="size-load" role="group" aria-label="How the device loads rules">
            <button type="button" data-size-load="json" aria-pressed="true">JSON</button>
            <button type="button" data-size-load="bytecode" aria-pressed="false">Only bytecode</button>
          </div>
        </div>
        <div class="table-wrap">
          <table class="ops stack" role="table">
            <thead><tr><th>Preset</th><th>Builds in</th>${presets.targets.map((t) => `<th class="kb">${esc(t)}</th>`).join("")}</tr></thead>
            <tbody>${presets.rows.map((r) => `<tr role="row"><td role="cell"><code>${esc(r.name)}</code></td><td role="cell" data-label="Builds in">${esc(r.has)}</td>${r.kb.json.map((k, i) => `<td class="kb" role="cell" data-label="${esc(presets.targets[i])}" data-json="${k}" data-bytecode="${r.kb.bytecode[i]}">${k} KB</td>`).join("")}</tr>`).join("")}</tbody>
          </table>
        </div>
        <p class="note" id="size-note">The parser and type checker are on the device: it checks every rule itself. A build that loads both costs about 7 KB more; that's the full preset's default.</p>
        <p class="note">Flags, each 1 or 0 on top of the preset:</p>
        <div class="table-wrap">
          <table class="ops">
            <tbody>${presets.flags.map(([flag, what]) => `<tr><td><code>${esc(flag)}</code></td><td>${esc(what)}</td></tr>`).join("")}</tbody>
          </table>
        </div>
      </section>
      <p class="muted small ref-foot">Every program on this page is a Zephyr app, built and run in C and C++ on a Cortex-M3 (in QEMU) by CI, from <a class="link" href="${esc(DOCS.repo)}/tree/${esc(DOCS.ref)}/demo/micro" target="_blank" rel="noopener">demo/micro</a>.</p>`;

    $("micro-content").addEventListener("click", (e) => {
      const b = e.target.closest("button");
      if (!b) return;
      if (b.dataset.copyCode) copyText(scenario(b.dataset.copyCode).code[this.lang], "Code copied");
      else if (b.dataset.copyInstall) copyText(MICRO.install[b.dataset.copyInstall], "Copied");
      else if (b.dataset.copyRule) copyText(MICRO.rules[b.dataset.copyRule], "Rule copied");
      else if (b.dataset.copyLoad) copyText(BYTECODE_LOAD[this.lang], "Code copied");
      else if (b.dataset.bcTarget) this.setTarget(b.dataset.bcTarget);
      else if (b.dataset.sizeLoad) this.setSizeLoad(b.dataset.sizeLoad);
      else if (b.dataset.bcAction) this.bytecodeAction(b.dataset.bcAction);
    });
    this.bindBytecode();
    this.setLang(this.lang);
  },

  // ---------- Compile to bytecode: the JavaScript runtime's toBytecode, live in the page ----------

  bc: { editor: null, target: "full", bytes: null, name: "rule" },

  bytecodeSection() {
    const ruleOptions = [
      `<optgroup label="micro-jet programs">${Object.keys(MICRO.rules).map((name) => `<option value="micro:${esc(name)}">${esc(name)}</option>`).join("")}</optgroup>`,
      `<optgroup label="Sandbox examples">${EXAMPLES.map((ex) => `<option value="example:${esc(ex.id)}">${esc(ex.title)}</option>`).join("")}</optgroup>`,
    ].join("");
    return `
      <section id="micro-bytecode" class="ref-sec">
        <h2>Compile to bytecode</h2>
        <p class="lead">Compile a rule ahead of time and the device skips the parser and the type checker: it loads 4 to
          10 times faster, in a build that needs half the flash.</p>
        <div class="callout callout-note" role="note">
          <p class="callout-title">${icon("info")}Note</p>
          <p>This compiles in your browser. <a class="link" href="#docs/jet-cli">jet-cli</a> and
            <a class="link" href="#use/compile-for-micro">every runtime</a> write the same bytes. The
            <a class="link" href="#docs/bytecode">Bytecode guide</a> has more.</p>
        </div>
        <ol class="bc-steps">
          <li><b>1</b><span>Pick or edit a rule</span></li>
          <li><b>2</b><span>Pick the device's build</span></li>
          <li><b>3</b><span>Take the bytes to the device</span></li>
        </ol>
        <div class="bc-bar">
          <label class="field"><span>Rule</span><select class="select" id="bc-rule" aria-label="Rule to compile">${ruleOptions}</select></label>
          <div class="field"><span>Device build</span>
            <div class="seg" id="bc-target" role="group" aria-label="micro-jet preset">
              ${[["full", "Full"], ["numeric", "Numeric"], ["minimal", "Minimal"]].map(([id, label]) => `<button type="button" data-bc-target="${id}" aria-pressed="false">${label}</button>`).join("")}
            </div>
          </div>
          <p class="bc-preset" id="bc-preset"></p>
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
            <div class="snippet-head"><span class="file">the same with jet-cli</span>
              <button type="button" class="btn btn-ghost btn-xs" data-bc-action="cli">${icon("copy")}Copy</button></div>
            <pre class="code-block" id="bc-cli"></pre>
          </div>
          <div class="snippet" id="bc-target-snippet" hidden>
            <div class="snippet-head"><span class="file">jet.target.json: the device, for jet-cli</span>
              <button type="button" class="btn btn-ghost btn-xs" data-bc-action="target">${icon("copy")}Copy</button></div>
            <pre class="code-block" id="bc-target-file"></pre>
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
    const row = MICRO.presets.rows.find((r) => r.name === id.toUpperCase());
    $("bc-preset").textContent = row ? row.has : "";
    if (recompile) this.compile();
  },

  setSizeLoad(how) {
    for (const b of $("size-load").querySelectorAll("button")) b.setAttribute("aria-pressed", String(b.dataset.sizeLoad === how));
    for (const td of $("micro-presets").querySelectorAll("td[data-json]")) td.textContent = `${td.dataset[how]} KB`;
    $("size-note").textContent = how === "json"
      ? "The parser and type checker are on the device: it checks every rule itself. A build that loads both costs about 7 KB more; that's the full preset's default."
      : "MICROJET_LOAD_JSON=0: the parser and type checker stay on the server, and rules arrive as bytecode compiled for this build.";
  },

  compileSoon() {
    clearTimeout(this.bc.timer);
    this.bc.timer = setTimeout(() => this.compile(), 150);
  },

  compile() {
    const text = this.bc.editor.value;
    const file = `${this.bc.name}.jet.json`;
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
      this.showCli(file, null, [], `${file}: ${e.message}`);
      this.setActions(false);
      return;
    }
    this.bc.bytes = bytes;
    this.bc.editor.markLine(-1);
    const info = readBytecode(bytes);
    let json = 0;
    try { json = new TextEncoder().encode(JSON.stringify(JSON.parse(text))).length; } catch { /* compiled, so it parses */ }
    const saved = json ? Math.round((1 - bytes.length / json) * 100) : 0;
    $("bc-size").textContent = `${bytes.length} bytes`;
    $("bc-out").innerHTML = `
      <div class="bc-stats">
        <div><b>${bytes.length}</b><span>bytes of bytecode</span></div>
        <div><b>${json}</b><span>bytes of JSON, minified</span></div>
        <div class="${saved > 0 ? "good" : ""}"><b>${saved > 0 ? `${saved}%` : "–"}</b><span>${saved > 0 ? "smaller" : "no smaller"}</span></div>
      </div>
      ${bytecodeFacts(info)}
      <pre class="code-block bc-hex">${esc(hexDump(bytes))}</pre>`;
    this.showCli(file, info, info.hosts, `${this.bc.name}.jetb: ${bytes.length} bytes, source hash ${info.hash}`);
    this.setActions(true);
  },

  /** The jet-cli command that writes the same bytes, and the target file it reads when the build isn't full. */
  showCli(file, info, hosts, result) {
    const quote = (s) => `'${s.replace(/'/g, "'\\''")}'`;
    const full = this.bc.target === "full";
    const target = { $schema: "https://hansbinderup.github.io/jet/schema/v1/target.schema.json", preset: this.bc.target };
    if (hosts.length) target.functions = Object.fromEntries(hosts.map((h) => [h.name, h.sig]));
    const args = full ? hosts.map((h) => ` -f ${quote(`${h.name}=${h.sig}`)}`).join("") : " --target jet.target.json";
    this.bc.cli = `jet-cli compile ${file}${args}`;
    this.bc.targetFile = JSON.stringify(target, null, 2);
    $("bc-cli").innerHTML = `<span class="t-punc">$ </span>${esc(this.bc.cli)}\n<span class="${info ? "t-punc" : "bc-fail"}">${esc(result)}</span>`;
    $("bc-target-snippet").hidden = full;
    $("bc-target-file").innerHTML = highlightJson(this.bc.targetFile, false);
  },

  setActions(on) {
    for (const b of $("micro-bytecode").querySelectorAll(".bc-actions [data-bc-action]")) b.disabled = !on;
  },

  bytecodeAction(what) {
    if (what === "cli") return copyText(this.bc.cli, "Command copied");
    if (what === "target") return copyText(this.bc.targetFile + "\n", "Target file copied");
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
const DEVICE_FUNCTIONS = hostFunctions({ ...SANDBOX_FUNCTIONS, reading: { sig: "string -> double", fn: () => 0 } });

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

/** The header and tables of a .jetb file (SPEC.md, Bytecode: Layout): what a device sees by name. */
function readBytecode(b) {
  const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const dec = new TextDecoder();
  let p = 20;
  const u8 = () => b[p++];
  const u16 = () => { const v = dv.getUint16(p, true); p += 2; return v; };
  const u32 = () => { const v = dv.getUint32(p, true); p += 4; return v; };
  const str = () => { const n = u16(); const v = dec.decode(b.subarray(p, p + n)); p += n; return v; };
  const verLen = u8();
  const version = dec.decode(b.subarray(p, p + verLen));
  p += verLen;
  const [nRecords, nInputs, nOutputs] = [u16(), u16(), u16()];
  p += 4 + 4 + 4;                                     // slots, stack size; main pc; code length
  const records = [];
  for (let i = 0; i < nRecords; i++) {
    records.push(str());
    const fields = u16(), cells = u16();
    p += 1;
    for (let f = 0; f < fields; f++) { str(); p += 6; }
    p += 4 * cells;
  }
  const inputs = [];
  for (let i = 0; i < nInputs; i++) { inputs.push(str()); p += 4 + 2 + 4; }
  const outputs = [];
  for (let i = 0; i < nOutputs; i++) { outputs.push(str()); p += 4 + 2; }
  const hosts = [];
  for (let i = 0, n = u16(); i < n; i++) {
    const name = str(), sig = str();
    p += 4 * u8() + 4;
    hosts.push({ name, sig });
  }
  return {
    format: b[4], version, records, inputs, outputs, hosts,
    hash: dv.getBigUint64(12, true).toString(16).padStart(16, "0"),
    crc: dv.getUint32(b.length - 4, true).toString(16).padStart(8, "0"),
  };
}

/** The tables of a .jetb file, as a short list. */
function bytecodeFacts(info) {
  const list = (xs) => xs.length ? xs.join(", ") : "none";
  const facts = [
    ["format", `${info.format}, Jet ${info.version}`],
    ["inputs", list(info.inputs)],
    ["outputs", list(info.outputs)],
    ...(info.records.length ? [["records", list(info.records)]] : []),
    ...(info.hosts.length ? [["host functions", info.hosts.map((h) => `${h.name}: ${h.sig}`).join(", ")]] : []),
    ["source hash", info.hash],
    ["CRC-32", info.crc],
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
