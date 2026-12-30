// "Use in your app" view: the same small programs in every runtime, with a language picker.
// The code comes from demo/runtimes/ (inlined by build.py as RUNTIMES); demo/check-runtimes.mjs
// runs every file there in CI, so what this page shows is known to work.

const CODE_KEYWORDS = {
  js: "import|from|export|const|let|var|new|function|return|if|else|for|of|in|try|catch|throw|class|extends|instanceof|typeof|await|async",
  python: "import|from|as|def|return|if|elif|else|for|in|not|and|or|is|try|except|raise|with|class|lambda|pass",
  cpp: "using|namespace|return|if|else|for|while|try|catch|throw|const|auto|int|void|bool|char|struct|class|public|private|static|inline|template|typename",
  c: "return|if|else|for|while|const|int|void|char|struct|static|sizeof|size_t|unsigned|long|typedef|enum",
  csharp: "using|namespace|new|var|return|if|else|for|foreach|in|while|try|catch|throw|class|record|public|private|static|void|bool|int|long|double|string|object",
  rust: "use|fn|let|mut|pub|struct|enum|impl|match|if|else|for|in|while|loop|return|move|as|dyn|ref|Ok|Err|Some|None",
  kotlin: "package|import|val|var|fun|class|object|interface|return|if|else|when|for|in|is|as|while|do|try|catch|finally|throw|by|private|public|internal|override|lateinit|suspend",
  swift: "import|let|var|func|struct|class|enum|extension|protocol|case|switch|return|if|else|guard|for|in|is|as|while|repeat|do|try|catch|throw|throws|init|self|public|private|static|some|any|await|async|where",
  dart: "import|show|hide|as|library|part|final|const|var|late|void|class|extends|implements|with|mixin|enum|extension|abstract|sealed|static|return|if|else|for|in|is|while|do|switch|case|default|try|on|catch|finally|throw|rethrow|new|this|super|get|set|required|async|await|yield|bool|int|double|num",
};
const CODE_LITERALS = /^(true|false|null|nil|None|True|False|nullptr|undefined)$/;

/** A small highlighter for the host-language snippets: comments, strings, keywords, numbers, calls. */
function highlightCode(src, lang) {
  const comment = lang === "python" ? "#[^\\n]*" : lang === "c" ? "\\/\\*[\\s\\S]*?\\*\\/|\\/\\/[^\\n]*" : "\\/\\/[^\\n]*";
  const strings = lang === "js" ? "`(?:[^`\\\\]|\\\\.)*`|" : lang === "csharp" ? '\\$*"""[\\s\\S]*?"""|\\$?' : lang === "kotlin" || lang === "swift" ? '"""[\\s\\S]*?"""|' : lang === "dart" ? "'''[\\s\\S]*?'''|" : "";
  const pre = lang === "cpp" || lang === "c" ? "^#\\w+[^\\n]*" : "(?!)";   // #include lines
  const re = new RegExp(
    `(${comment})|(${strings}f?"(?:[^"\\\\\\n]|\\\\.)*"|'(?:[^'\\\\\\n]|\\\\.)*')|(${pre})` +
    `|\\b(${CODE_KEYWORDS[lang]})\\b|\\b(\\d+(?:\\.\\d+)?)\\b|([A-Za-z_]\\w*)(?=\\s*\\()|\\b([A-Z]\\w*|true|false|null|None|True|False|nullptr)\\b`,
    "gm");
  let out = "", last = 0;
  for (const m of src.matchAll(re)) {
    out += esc(src.slice(last, m.index));
    last = m.index + m[0].length;
    const cls = m[1] ? "t-cmt" : m[2] ? "t-str" : m[3] ? "t-kw" : m[4] ? "t-kw" : m[5] ? "t-num" : m[6] ? "t-method"
      : CODE_LITERALS.test(m[7]) ? "t-lit" : "t-rec";
    out += `<span class="${cls}">${esc(m[0])}</span>`;
  }
  return out + esc(src.slice(last));
}

const runtimes = {
  built: false,
  lang: "js",

  build() {
    if (this.built) return;
    this.built = true;
    const saved = prefs.get("lang", "js");
    this.lang = RUNTIMES.languages.some((l) => l.id === saved) ? saved : RUNTIMES.languages[0].id;

    $("use-toc").innerHTML = `
      <a href="#use/install">Install</a>
      ${RUNTIMES.scenarios.map((s) => `<a href="#use/${esc(s.id)}">${esc(s.title)}</a>`).join("")}
      <span class="toc-label">Guides</span>
      ${RUNTIMES.languages.map((l) => `<a href="https://github.com/hansbinderup/jet/blob/main/${esc(l.guide)}" target="_blank" rel="noopener">${esc(l.name)} guide</a>`).join("")}`;

    $("use-langs").innerHTML = RUNTIMES.languages
      .map((l) => `<button type="button" data-lang="${esc(l.id)}" aria-pressed="false">${esc(l.name)}</button>`).join("");
    $("use-langs").addEventListener("click", (e) => {
      const b = e.target.closest("[data-lang]");
      if (b) { this.setLang(b.dataset.lang); setHash(`use/${b.dataset.lang}`); }
    });

    const ruleFile = (r) => `
      <div class="snippet">
        <div class="snippet-head"><span class="file">${esc(r.name)}</span>
          <button type="button" class="btn btn-ghost btn-xs" data-copy-rule="${esc(r.name)}">${icon("copy")}Copy</button></div>
        <pre class="code-block">${highlightJson(r.text.trimEnd(), true)}</pre>
      </div>`;

    $("use-content").innerHTML = `
      <section id="use-install" class="ref-sec">
        <h2>Install</h2>
        ${RUNTIMES.languages.map((l) => `
          <div class="lang-only" data-for="${esc(l.id)}">
            <p class="lead">${esc(l.installNote)} More in the <a class="link" href="https://github.com/hansbinderup/jet/blob/main/${esc(l.guide)}" target="_blank" rel="noopener">${esc(l.name)} guide</a>${l.package ? ` and on <a class="link" href="${esc(l.package.url)}" target="_blank" rel="noopener">${esc(l.package.registry)}</a>` : ""}.</p>
            <div class="snippet">
              <div class="snippet-head"><span class="file">${{ cpp: "CMakeLists.txt", kotlin: "build.gradle.kts", swift: "Package.swift" }[l.id] ?? "terminal"}</span>
                <button type="button" class="btn btn-ghost btn-xs" data-copy-install="${esc(l.id)}">${icon("copy")}Copy</button></div>
              <pre class="code-block">${esc(l.install)}</pre>
            </div>
          </div>`).join("")}
      </section>
      ${RUNTIMES.scenarios.map((s) => `
        <section id="use-${esc(s.id)}" class="ref-sec">
          <h2>${esc(s.title)}</h2>
          <p class="lead">${esc(s.summary)}${s.example ? ` <a class="link" href="#${esc(s.example)}">Try the rule in the sandbox</a>.` : ""}</p>
          ${s.throws ? `
            <div class="callout callout-warn" role="note">
              <p class="callout-title">${icon("alert")}Can throw</p>
              <p>${esc(s.throws)} <a class="link" href="#use/errors">Handle errors</a> shows how.</p>
            </div>` : ""}
          <div class="use-stack">
            ${RUNTIMES.languages.map((l) => `
              <div class="snippet lang-only" data-for="${esc(l.id)}">
                <div class="snippet-head"><span class="file">${esc(s.id)}.${esc(l.ext)}</span>
                  <button type="button" class="btn btn-ghost btn-xs" data-copy-code="${esc(s.id)}">${icon("copy")}Copy</button></div>
                <pre class="code-block">${highlightCode(s.code[l.id].trimEnd(), l.id)}</pre>
                <div class="snippet-head sub"><span class="file">prints</span></div>
                <pre class="code-block prints">${esc(s.prints[l.id].join("\n"))}</pre>
              </div>`).join("")}
            ${s.rules.map(ruleFile).join("")}
          </div>
        </section>`).join("")}
      <p class="muted small ref-foot">Every snippet on this page is run in every language by CI, from <a class="link" href="https://github.com/hansbinderup/jet/tree/main/demo/runtimes" target="_blank" rel="noopener">demo/runtimes</a>.</p>`;

    $("use-content").addEventListener("click", (e) => {
      const b = e.target.closest("button");
      if (!b) return;
      const lang = RUNTIMES.languages.find((l) => l.id === this.lang);
      if (b.dataset.copyCode) copyText(RUNTIMES.scenarios.find((s) => s.id === b.dataset.copyCode).code[lang.id], "Code copied");
      else if (b.dataset.copyInstall) copyText(RUNTIMES.languages.find((l) => l.id === b.dataset.copyInstall).install, "Copied");
      else if (b.dataset.copyRule) copyText(RUNTIMES.rules[b.dataset.copyRule], "Rule copied");
    });
    this.setLang(this.lang);
  },

  setLang(id) {
    if (!RUNTIMES.languages.some((l) => l.id === id)) return;
    this.lang = id;
    prefs.set("lang", id);
    for (const b of $("use-langs").querySelectorAll("button")) b.setAttribute("aria-pressed", String(b.dataset.lang === id));
    for (const el of $("use-content").querySelectorAll(".lang-only")) el.hidden = el.dataset.for !== id;
  },

  /** `route` is what follows #use/: a language id, a section id, or "<lang>/<section>". */
  show(route) {
    this.build();
    let section = "";
    for (const part of route.split("/").filter(Boolean)) {
      if (RUNTIMES.languages.some((l) => l.id === part)) this.setLang(part);
      else section = part;
    }
    for (const a of $("use-toc").querySelectorAll("a")) a.classList.toggle("on", a.getAttribute("href") === `#use/${section}`);
    const el = section && $(`use-${section}`);
    if (el) { el.scrollIntoView({ block: "start" }); el.classList.add("flash"); setTimeout(() => el.classList.remove("flash"), 1200); }
    else $("view-use").querySelector(".ref-main").scrollTop = 0;
  },
};
