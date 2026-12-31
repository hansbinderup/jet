// Docs view: pages from demo/docs.json (rendered by build.py as DOCS), the sidebar, "On this page",
// code blocks with Copy and Try it, and the version picker. SITE.version is "dev" or a release
// such as "0.5.0"; the list of published versions is read from ../versions.json on GitHub Pages.

const CODE_LANGS = { js: "js", javascript: "js", mjs: "js", ts: "js", typescript: "js", python: "python", py: "python",
  cpp: "cpp", "c++": "cpp", cmake: "sh", csharp: "csharp", cs: "csharp", rust: "rust", rs: "rust", kotlin: "kotlin", swift: "swift", dart: "dart", sh: "sh", bash: "sh", shell: "sh", console: "sh" };
const LANG_LABELS = { json: "JSON", js: "JavaScript", javascript: "JavaScript", ts: "TypeScript", python: "Python", py: "Python",
  cpp: "C++", csharp: "C#", cs: "C#", rust: "Rust", rs: "Rust", kotlin: "Kotlin", swift: "Swift", dart: "Dart", java: "Java", sh: "Shell", bash: "Shell", shell: "Shell", powershell: "PowerShell", cmake: "CMake", ebnf: "Grammar", xml: "XML", toml: "TOML", yaml: "YAML", pseudo: "Pseudo code" };

/** Shell and similar: comments only. */
function highlightShell(src) {
  return src.split("\n").map((l) => {
    const m = /^(\s*)(#.*)$/.exec(l);
    return m ? esc(m[1]) + `<span class="t-cmt">${esc(m[2])}</span>` : esc(l).replace(/^(\s*)(\$ )/, '$1<span class="t-punc">$2</span>');
  }).join("\n");
}

function highlightBlock(src, lang) {
  if (lang === "json") return highlightJson(src, true);
  const mapped = CODE_LANGS[lang];
  if (mapped === "sh") return highlightShell(src);
  if (mapped) return highlightCode(src, mapped);
  return esc(src);
}

/** Example inputs for a program's required inputs, as formatted JSON. */
function sampleInputs(program) {
  const types = Object.entries(program.types ?? {}).map(([name, fields]) => ({
    name, fields: Object.entries(fields).map(([n, t]) => ({ name: n, type: String(t) })),
  }));
  const parts = [];
  for (const [name, spec] of Object.entries(program.inputs ?? {})) {
    const { type, def } = splitInputSpec(String(spec));
    if (def) continue;
    const v = placeholderFor(type, types, 1);
    if (v) parts.push(`${JSON.stringify(name)}: ${v}`);
  }
  try { return fmt(JSON.parse(`{${parts.join(",")}}`)); } catch { return "{}"; }
}

const versions = {
  list: null,     // [{ id: "dev" | "0.5.0", path: "dev/", label }]
  latest: null,

  async load() {
    this.render();
    if (location.protocol === "file:") return;
    try {
      const res = await fetch(new URL("../versions.json", location.href), { cache: "no-cache" });
      if (!res.ok) return;
      const data = await res.json();
      if (!Array.isArray(data.versions) || !data.versions.some((v) => v.id === SITE.version)) return;
      this.list = data.versions;
      this.latest = data.latest ?? null;
      this.render();
      this.banner();
    } catch { /* opened outside GitHub Pages: only this version */ }
  },

  label(id) {
    if (id === "dev") return "dev (main)";
    return `v${id}${id === this.latest ? " (latest)" : ""}`;
  },

  render() {
    const sel = $("version-select");
    const list = this.list ?? [{ id: SITE.version }];
    sel.innerHTML = list.map((v) => `<option value="${esc(v.id)}"${v.id === SITE.version ? " selected" : ""}>${esc(this.label(v.id))}</option>`).join("");
    sel.disabled = list.length < 2;
    sel.title = list.length < 2 ? "Other versions appear here once the site is published" : "Switch docs version";
  },

  /** The bar under the header, in every view, on a page that isn't the latest release. */
  banner() {
    const { latest } = this;
    if (!latest || SITE.version === latest) return;
    const text = SITE.version === "dev"
      ? "This page is built from <strong>main</strong>, which may have features that aren't released yet."
      : `This page is for <strong>v${esc(SITE.version)}</strong>. The latest release is v${esc(latest)}.`;
    const el = $("version-banner");
    el.innerHTML = `${icon("alert")}<span>${text}</span> <button type="button">Switch to v${esc(latest)}</button>`;
    el.querySelector("button").addEventListener("click", () => this.go(latest));
    el.hidden = false;
  },

  go(id) {
    const v = this.list?.find((x) => x.id === id);
    if (!v || id === SITE.version) return;
    location.href = new URL(`../${v.path}`, location.href).href + location.hash;
  },
};

const docs = {
  built: false,
  page: null,
  observer: null,

  get pages() { return DOCS.pages; },
  find(id) { return DOCS.pages.find((p) => p.id === id); },

  /** The link to the page made from a file in the repository, such as docs/languages/cpp.md. */
  href(file) {
    const page = DOCS.pages.find((p) => p.source.endsWith(`/${DOCS.ref}/${file}`));
    if (!page) throw new Error(`no docs page for ${file}`);
    return `#docs/${page.id}`;
  },

  build() {
    if (this.built) return;
    this.built = true;
    $("docs-nav").innerHTML = DOCS.nav.map((s) => `
      <div class="docs-group">
        <h2>${esc(s.title)}</h2>
        ${s.pages.map((id) => {
          const p = this.find(id);
          return `<a href="#docs/${esc(id)}" data-page="${esc(id)}">${esc(p.label)}</a>`;
        }).join("")}
      </div>`).join("") + `
      <div class="docs-group">
        <h2>Try it</h2>
        <a href="#sandbox" class="ext">${icon("flask")}Sandbox</a>
        <a href="#use" class="ext">${icon("code")}Use in your app</a>
        <a href="#micro" class="ext">${icon("chip")}micro-jet</a>
        <a href="#reference" class="ext">${icon("braces")}Reference</a>
      </div>`;
    $("docs-menu").addEventListener("click", () => this.toggleMenu());
    $("docs-nav").addEventListener("click", (e) => { if (e.target.closest("a")) this.toggleMenu(false); });
  },

  toggleMenu(open = !document.body.classList.contains("docs-menu-open")) {
    document.body.classList.toggle("docs-menu-open", open);
    $("docs-menu").setAttribute("aria-expanded", String(open));
  },

  /** Shows "page" or "page/anchor". */
  show(ref = "") {
    this.build();
    const [pid, anchor = ""] = ref.split("/");
    const page = this.find(pid) ?? this.pages[0];
    if (page !== this.page) this.render(page);
    const target = anchor && document.getElementById(`d-${anchor}`);
    const main = $("docs-main");
    if (target) {
      target.scrollIntoView({ block: "start" });
      target.classList.add("flash-text");
      setTimeout(() => target.classList.remove("flash-text"), 1200);
    } else if (!anchor) { main.scrollTop = 0; if (main.scrollHeight <= main.clientHeight) window.scrollTo(0, 0); }
    document.title = `${page.title} · Jet docs`;
  },

  render(page) {
    this.page = page;
    const order = this.pages, k = order.indexOf(page);
    const prev = order[k - 1], next = order[k + 1];
    const isHome = k === 0;
    for (const a of document.querySelectorAll("#docs-nav a[data-page]")) {
      const on = a.dataset.page === page.id;
      a.setAttribute("aria-current", on ? "page" : "false");
      if (on) a.scrollIntoView({ block: "nearest" });
    }
    $("docs-menu-label").textContent = page.label;

    const hero = isHome ? `
      <div class="hero">
        <p class="eyebrow">Jet ${esc(SITE.version === "dev" ? "dev" : `v${SITE.version}`)} · language ${esc(SPEC.version)}</p>
        <h1>Readable logic in JSON</h1>
        <p class="hero-lead">Write rules by hand, ship them as data, and evaluate them anywhere: in the browser, on servers, in phone apps and on microcontrollers. Every runtime gives the same answer.</p>
        <div class="hero-actions">
          <a class="btn btn-primary" href="#docs/first-rule">${icon("book-open")}Your first rule</a>
          <a class="btn" href="#sandbox">${icon("flask")}Open the sandbox</a>
          <a class="btn" href="#use">${icon("code")}Use in your app</a>
          <a class="btn" href="#micro">${icon("chip")}On a microcontroller</a>
          <a class="btn" href="#docs/jet-cli">${icon("terminal")}On the command line</a>
        </div>
        <ul class="hero-langs" aria-label="Runtime guides">
          ${[...RUNTIMES.languages, { name: "micro-jet", guide: "docs/languages/micro.md" }].map((l) => `<li><a href="${esc(this.href(l.guide))}">${esc(l.name)}</a></li>`).join("")}
        </ul>
      </div>` : `
      <p class="crumbs">${esc(page.section)}</p>
      <h1>${esc(page.title)}</h1>`;

    $("docs-article").innerHTML = `
      ${hero}
      <div class="prose">${page.html}</div>
      <footer class="docs-foot">
        <div class="docs-meta">
          <a href="${esc(page.edit)}" target="_blank" rel="noopener">${icon("pencil")}Edit this page</a>
          <a href="${esc(page.source)}" target="_blank" rel="noopener">${icon("file")}View source</a>
        </div>
        <nav class="pager" aria-label="Previous and next page">
          ${prev ? `<a class="pager-link" href="#docs/${esc(prev.id)}"><span>Previous</span><strong>${icon("left")}${esc(prev.label)}</strong></a>` : "<span></span>"}
          ${next ? `<a class="pager-link next" href="#docs/${esc(next.id)}"><span>Next</span><strong>${esc(next.label)}${icon("right")}</strong></a>` : "<span></span>"}
        </nav>
      </footer>`;

    const prose = $("docs-article").querySelector(".prose");
    for (const h of prose.querySelectorAll("h2[id], h3[id], h4[id]")) {
      const id = h.id.slice(2);
      h.insertAdjacentHTML("beforeend", ` <a class="h-anchor" href="#docs/${esc(page.id)}/${esc(id)}" aria-label="Link to this section">#</a>`);
    }
    for (const t of prose.querySelectorAll("table")) t.classList.add("doc-table");
    this.enhanceTables(prose);
    this.enhanceLanguageTables(prose);
    this.enhanceCards(prose);
    this.enhanceFlows(prose);
    this.enhanceCode(prose);
    this.watchScrollers(prose);
    this.renderToc(page);
  },

  renderToc(page) {
    const toc = page.toc.filter((h) => h.level === 2).length >= 8 ? page.toc.filter((h) => h.level === 2) : page.toc;
    $("docs-toc").innerHTML = toc.length ? `
      <h2>On this page</h2>
      ${toc.map((h) => `<a href="#docs/${esc(page.id)}/${esc(h.id)}" data-id="${esc(h.id)}" class="lvl-${h.level}">${esc(h.text)}</a>`).join("")}` : "";
    this.observer?.disconnect();
    if (!toc.length || !("IntersectionObserver" in window)) return;
    const seen = new Map();
    this.observer = new IntersectionObserver((entries) => {
      for (const e of entries) seen.set(e.target.id.slice(2), e.isIntersecting);
      const first = toc.find((h) => seen.get(h.id));
      if (!first) return;
      for (const a of $("docs-toc").querySelectorAll("a")) {
        a.classList.toggle("on", a.dataset.id === first.id);
        if (a.dataset.id === first.id) a.setAttribute("aria-current", "location"); else a.removeAttribute("aria-current");
      }
    }, { root: $("docs-main"), rootMargin: "0px 0px -60% 0px" });
    for (const h of toc) { const el = document.getElementById(`d-${h.id}`); if (el) this.observer.observe(el); }
  },

  /** A list where every item starts with a bold link ("- **[Title](#x)**: text") becomes a grid of cards. */
  enhanceCards(root) {
    for (const ul of root.querySelectorAll("ul")) {
      const items = [...ul.children];
      const lead = (li) => {
        const strong = li.firstChild;
        return strong?.tagName === "STRONG" && strong.children.length === 1 && strong.firstElementChild.tagName === "A"
          && strong.textContent === strong.firstElementChild.textContent;
      };
      if (items.length < 2 || !items.every(lead)) continue;
      ul.className = "card-grid";
      for (const li of items) {
        const a = li.firstElementChild.firstElementChild;
        li.firstElementChild.remove();
        const text = li.innerHTML.replace(/^\s*:\s*/, "").replace(/^[a-z]/, (c) => c.toUpperCase());
        li.innerHTML = `<a class="use-card" href="${esc(a.getAttribute("href"))}"><strong>${a.innerHTML}${icon("right")}</strong><span>${text}</span></a>`;
      }
    }
  },

  /** A paragraph such as "**Flow:** one → two → three" becomes numbered steps in a row. */
  enhanceFlows(root) {
    for (const p of root.querySelectorAll("p")) {
      if (p.firstElementChild?.tagName !== "STRONG" || p.firstChild.textContent !== "Flow:") continue;
      p.firstElementChild.remove();
      const ol = document.createElement("ol");
      ol.className = "flow";
      ol.setAttribute("aria-label", "Flow");
      ol.innerHTML = p.innerHTML.split("→").map((s) => `<li><span>${s.trim().replace(/^[a-z]/, (c) => c.toUpperCase())}</span></li>`).join("");
      p.replaceWith(ol);
    }
  },

  /** Tables with three or more columns become a card per row on phones: each cell carries its column's name. */
  enhanceTables(root) {
    for (const table of root.querySelectorAll("table")) {
      const heads = [...table.querySelectorAll("thead th")].map((th) => th.textContent.trim());
      if (heads.length < 3) continue;
      table.classList.add("stack");
      // The card layout changes "display", which would drop the table roles for screen readers.
      table.setAttribute("role", "table");
      for (const row of table.rows) {
        row.setAttribute("role", "row");
        [...row.cells].forEach((c, k) => {
          c.setAttribute("role", c.tagName === "TH" ? "columnheader" : "cell");
          if (c.tagName === "TD" && heads[k]) {
            c.dataset.label = heads[k];
            const value = document.createElement("span");   // one grid item next to the name
            value.append(...c.childNodes);
            c.append(value);
          }
          c.classList.toggle("empty", !c.textContent.trim());
        });
      }
    }
  },

  /** Whatever scrolls sideways can get keyboard focus and shows an edge fade while there is more to see. */
  watchScrollers(root) {
    this.scrollers?.disconnect();
    const update = (el) => {
      const more = el.scrollWidth - el.clientWidth;
      const tabs = el.classList.contains("code-tabs");
      el.classList.toggle("more-right", more > 2 && el.scrollLeft < more - 2);
      if (tabs) return;   // its buttons take the focus
      if (more > 2) el.tabIndex = 0; else el.removeAttribute("tabindex");
    };
    this.scrollers = new ResizeObserver((entries) => { for (const e of entries) update(e.target); });
    for (const el of root.querySelectorAll(".table-wrap, .code-tabs, pre.code-block, .doc-figure")) {
      el.addEventListener("scroll", () => update(el), { passive: true });
      this.scrollers.observe(el);
    }
  },

  /** A table with a column per language shows one language at a time, with a picker above it.
   *  Columns of numbers (right-aligned, as on the Performance page) are there to compare, so they all stay. */
  enhanceLanguageTables(root) {
    const names = RUNTIMES.languages.map((l) => l.name);
    for (const table of root.querySelectorAll("table")) {
      const heads = [...table.querySelectorAll("thead th")].map((th) => th.textContent.trim());
      if (heads.length < 4 || !heads.slice(1).every((h) => names.includes(h))) continue;
      if ([...table.querySelectorAll("thead th")].slice(1).every((th) => th.style.textAlign === "right")) continue;
      for (const row of table.rows) [...row.cells].forEach((c, k) => { if (k) c.dataset.col = heads[k]; });
      const pick = document.createElement("div");
      pick.className = "seg lang-pick";
      pick.setAttribute("role", "group");
      pick.setAttribute("aria-label", "Language");
      pick.innerHTML = [...heads.slice(1), "All"].map((h) => `<button type="button" data-lang="${esc(h)}">${esc(h)}</button>`).join("");
      const show = (lang) => {
        for (const b of pick.children) b.setAttribute("aria-pressed", String(b.dataset.lang === lang));
        for (const c of table.querySelectorAll("[data-col]")) c.hidden = lang !== "All" && c.dataset.col !== lang;
        table.classList.toggle("one-lang", lang !== "All");   // fixed columns, so switching doesn't move them
        table.classList.toggle("stack", lang === "All");
      };
      pick.addEventListener("click", (e) => {
        const b = e.target.closest("button[data-lang]");
        if (!b) return;
        show(b.dataset.lang);
        if (b.dataset.lang !== "All") prefs.set("docs-lang", b.dataset.lang);
      });
      table.closest(".table-wrap").before(pick);
      const saved = prefs.get("docs-lang", "");
      show(heads.slice(1).includes(saved) ? saved : heads[1]);
    }
  },

  /** Adjacent code blocks marked "tab" (```js tab) become one card with a tab per language. */
  codeTabs(pre, lang, src) {
    const label = LANG_LABELS[lang] ?? lang.toUpperCase();
    let group = pre.previousElementSibling;
    if (!group?.classList.contains("doc-tabs")) {
      group = document.createElement("div");
      group.className = "snippet doc-snippet doc-tabs";
      group.innerHTML = `<div class="snippet-head"><div class="code-tabs" role="tablist" aria-label="Language"></div><span class="snippet-actions">
        <button type="button" class="btn btn-ghost btn-xs" data-act="copy">${icon("copy")}Copy</button></span></div>`;
      pre.before(group);
      group.querySelector('[data-act="copy"]').addEventListener("click", () => {
        copyText(group.querySelector("pre.code-block:not([hidden])").dataset.src, "Copied");
      });
      group.querySelector(".code-tabs").addEventListener("click", (e) => {
        const b = e.target.closest("button[data-lang]");
        if (!b) return;
        prefs.set("docs-lang", b.dataset.lang);
        for (const g of document.querySelectorAll(".doc-tabs")) this.showTab(g, b.dataset.lang);
      });
      group.querySelector(".code-tabs").addEventListener("keydown", (e) => {
        const tabs = [...e.currentTarget.children];
        const at = tabs.indexOf(e.target);
        const to = { ArrowRight: (at + 1) % tabs.length, ArrowLeft: (at + tabs.length - 1) % tabs.length, Home: 0, End: tabs.length - 1 }[e.key];
        if (at < 0 || to === undefined) return;
        e.preventDefault();
        tabs[to].click();
        tabs[to].focus();
      });
    }
    pre.dataset.src = src;
    group.querySelector(".code-tabs").insertAdjacentHTML("beforeend",
      `<button type="button" role="tab" data-lang="${esc(label)}">${esc(label)}</button>`);
    group.append(pre);
    if (!pre.id) pre.id = `code-${document.querySelectorAll(".doc-tabs").length}-${group.querySelectorAll("pre").length}`;
    pre.setAttribute("role", "tabpanel");
    pre.setAttribute("aria-label", label);
    group.querySelector(".code-tabs").lastElementChild.setAttribute("aria-controls", pre.id);
    this.showTab(group, prefs.get("docs-lang", ""));
  },

  showTab(group, label) {
    const tabs = [...group.querySelectorAll(".code-tabs button")];
    const pick = tabs.find((b) => b.dataset.lang === label) ?? tabs[0];
    const pres = [...group.querySelectorAll("pre.code-block")];
    tabs.forEach((b, k) => {
      b.setAttribute("aria-selected", String(b === pick));
      b.tabIndex = b === pick ? 0 : -1;
      pres[k].hidden = b !== pick;
    });
    // Bring the picked tab into view on a phone, without scrolling the page.
    const bar = pick.parentElement;
    const [left, right] = [pick.offsetLeft - bar.offsetLeft, pick.offsetLeft - bar.offsetLeft + pick.offsetWidth];
    if (left < bar.scrollLeft || right > bar.scrollLeft + bar.clientWidth - 24) bar.scrollLeft = left - 24;
  },

  enhanceCode(root) {
    let lastRule = null;
    for (const pre of [...root.querySelectorAll("pre.code-block")]) {
      const lang = pre.dataset.lang || "";
      const meta = pre.dataset.meta || "";
      const src = pre.textContent;
      pre.innerHTML = highlightBlock(src, lang);

      if (meta === "tab") {
        this.codeTabs(pre, lang, src);
        lastRule = null;
        continue;
      }

      if (meta === "inputs" && lastRule) {
        lastRule.inputs = src;
        const sub = document.createElement("div");
        sub.className = "snippet-head sub";
        sub.innerHTML = `<span class="file">Inputs</span>`;
        lastRule.card.append(sub, pre);
        continue;
      }
      let program = null;
      if (lang === "json") {
        try { const v = JSON.parse(src); if (v && typeof v === "object" && v.steps) program = v; } catch { /* a fragment */ }
      }
      const card = document.createElement("div");
      card.className = "snippet doc-snippet";
      const label = program ? "Rule" : (LANG_LABELS[lang] ?? lang.toUpperCase());
      card.innerHTML = `<div class="snippet-head"><span class="file">${esc(label)}</span><span class="snippet-actions">
        <button type="button" class="btn btn-ghost btn-xs" data-act="copy">${icon("copy")}Copy</button>
        ${program ? `<button type="button" class="btn btn-try btn-xs" data-act="try">${icon("play")}Try it</button>` : ""}
      </span></div>`;
      if (!label) card.querySelector(".file").remove();
      pre.replaceWith(card);
      card.append(pre);
      const entry = { card, program, inputs: null };
      card.querySelector('[data-act="copy"]').addEventListener("click", () => copyText(src, "Copied"));
      card.querySelector('[data-act="try"]')?.addEventListener("click", () => this.tryRule(entry, src));
      lastRule = program ? entry : null;
    }
  },

  tryRule(entry, src) {
    const inputsText = entry.inputs ?? sampleInputs(entry.program);
    loadExample(null, {
      program: src, inputs: inputsText,
      title: `From the docs: ${this.page.title}`,
      summary: entry.inputs ? "Edit the rule or its inputs and the outputs update as you type." : "The inputs are made-up values for each type. Change them to see the outputs move.",
    });
    history.pushState(null, "", `#${playShareHash()}`);
    go("play", { keepHash: true });
  },
};
