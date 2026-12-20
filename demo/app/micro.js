// micro-jet view: Jet on microcontrollers. The programs come from demo/micro/ (inlined by build.py
// as MICRO), in C++ and C; demo/check-micro.mjs builds and runs every one in CI, and checks that
// they print what the other runtimes print for the same rules.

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
      <a href="#micro/presets">Features and size</a>
      <span class="toc-label">Guide</span>
      <a href="#docs/micro">The micro-jet guide</a>`;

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
        <p class="lead">A CMake package with one target, <code>microjet::microjet</code>. Without CMake, as in ESP-IDF,
          copy <code>microjet.h</code> (and <code>microjet.hpp</code> for C++) into a component.</p>
        <div class="use-stack">
          <div class="snippet">
            <div class="snippet-head"><span class="file">CMakeLists.txt</span>
              <button type="button" class="btn btn-ghost btn-xs" data-copy-install="cmake">${icon("copy")}Copy</button></div>
            <pre class="code-block">${esc(MICRO.install.cmake)}</pre>
          </div>
          <div class="snippet">
            <div class="snippet-head"><span class="file">ESP-IDF: components/microjet/CMakeLists.txt</span>
              <button type="button" class="btn btn-ghost btn-xs" data-copy-install="espidf">${icon("copy")}Copy</button></div>
            <pre class="code-block">${esc(MICRO.install.espidf)}</pre>
          </div>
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
      <p class="muted small ref-foot">Every program on this page is built and run in C and C++ by CI, from <a class="link" href="https://github.com/hansbinderup/jet/tree/main/demo/micro" target="_blank" rel="noopener">demo/micro</a>.</p>`;

    $("micro-content").addEventListener("click", (e) => {
      const b = e.target.closest("button");
      if (!b) return;
      if (b.dataset.copyCode) copyText(scenario(b.dataset.copyCode).code[this.lang], "Code copied");
      else if (b.dataset.copyInstall) copyText(MICRO.install[b.dataset.copyInstall], "Copied");
      else if (b.dataset.copyRule) copyText(RUNTIMES.rules[b.dataset.copyRule], "Rule copied");
    });
    this.setLang(this.lang);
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
