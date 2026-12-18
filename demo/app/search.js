// Site search (Ctrl K / ⌘K, or /): docs sections, reference entries and examples in one list.

const search = {
  index: null,
  results: [],
  active: 0,

  build() {
    if (this.index) return;
    const items = [];
    for (const p of DOCS.pages) {
      for (const s of p.search) {
        items.push({
          kind: "Docs", title: s.id ? s.title : p.title,
          crumb: s.id ? `${p.section} › ${p.title}` : p.section,
          text: s.text, href: `#docs/${p.id}` + (s.id ? `/${s.id}` : ""), weight: s.id ? 1 : 1.4,
        });
      }
    }
    for (const m of SPEC.methods) {
      items.push({ kind: "Reference", title: m.name, crumb: "Function", text: m.overloads.map((o) => `${o.sig} ${o.doc ?? ""}`).join(" "), href: `#reference/${m.name}`, weight: 1.2 });
    }
    for (const ex of EXAMPLES) items.push({ kind: "Example", title: ex.title, crumb: ex.category, text: ex.summary, href: `#${ex.id}`, weight: 1 });
    for (const it of items) { it.lt = it.title.toLowerCase(); it.lx = it.text.toLowerCase(); }
    this.index = items;
  },

  open() {
    this.build();
    const dlg = $("search-dialog");
    if (dlg.open) return;
    dlg.showModal();
    $("search-input").select();
    this.run();
  },

  close() { $("search-dialog").close(); },

  run() {
    const q = $("search-input").value.trim().toLowerCase();
    const words = q.split(/\s+/).filter(Boolean);
    let res;
    if (!words.length) {
      res = ["first-rule", "program-format", "operators", "javascript"].map((id) => this.index.find((i) => i.href === `#docs/${id}`)).filter(Boolean);
    } else {
      res = [];
      for (const it of this.index) {
        let score = 0;
        for (const w of words) {
          const inTitle = it.lt.indexOf(w);
          if (it.lt === w) score += 100;
          else if (inTitle === 0) score += 50;
          else if (inTitle > 0) score += 25;
          else if (it.lx.includes(w)) score += 6;
          else { score = 0; break; }
        }
        if (score) res.push({ ...it, score: score * it.weight });
      }
      res.sort((a, b) => b.score - a.score);
      res = res.slice(0, 30);
    }
    this.results = res;
    this.active = 0;
    this.render(words);
  },

  snippet(text, words) {
    if (!words.length || !text) return "";
    const lx = text.toLowerCase();
    const at = Math.min(...words.map((w) => lx.indexOf(w)).filter((i) => i >= 0));
    if (!isFinite(at)) return esc(text.slice(0, 110));
    const from = Math.max(0, at - 40);
    let s = (from ? "…" : "") + text.slice(from, from + 130) + (from + 130 < text.length ? "…" : "");
    s = esc(s);
    for (const w of words) s = s.replace(new RegExp(`(${w.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")})`, "gi"), "<mark>$1</mark>");
    return s;
  },

  render(words) {
    const list = $("search-results");
    if (!this.results.length) {
      list.innerHTML = `<li class="search-empty">Nothing found. Try a function name like <code>map</code> or a word like <code>errors</code>.</li>`;
      $("search-input").removeAttribute("aria-activedescendant");
      return;
    }
    list.innerHTML = (words.length ? "" : `<li class="search-hint" role="presentation">Popular pages</li>`) + this.results.map((r, k) => `
      <li role="option" id="sr-${k}" aria-selected="${k === this.active}" data-k="${k}">
        <a href="${esc(r.href)}" tabindex="-1">
          <span class="sr-kind kind-${r.kind.toLowerCase()}">${r.kind}</span>
          <span class="sr-body">
            <span class="sr-title">${esc(r.title)}</span>
            <span class="sr-crumb">${esc(r.crumb)}</span>
            ${words.length && r.text ? `<span class="sr-text">${this.snippet(r.text, words)}</span>` : ""}
          </span>
        </a>
      </li>`).join("");
    $("search-input").setAttribute("aria-activedescendant", `sr-${this.active}`);
  },

  move(d) {
    if (!this.results.length) return;
    this.active = (this.active + d + this.results.length) % this.results.length;
    for (const li of $("search-results").querySelectorAll("[role=option]")) li.setAttribute("aria-selected", String(+li.dataset.k === this.active));
    $(`sr-${this.active}`)?.scrollIntoView({ block: "nearest" });
    $("search-input").setAttribute("aria-activedescendant", `sr-${this.active}`);
  },

  pick(k = this.active) {
    const r = this.results[k];
    if (!r) return;
    this.close();
    if (location.hash === r.href) route(); else location.hash = r.href;
  },

  init() {
    const isMac = /Mac|iPhone|iPad/.test(navigator.platform);
    $("search-kbd").textContent = isMac ? "⌘K" : "Ctrl K";
    $("search-open").addEventListener("click", () => this.open());
    $("search-input").addEventListener("input", () => this.run());
    $("search-input").addEventListener("keydown", (e) => {
      if (e.key === "ArrowDown") { e.preventDefault(); this.move(1); }
      else if (e.key === "ArrowUp") { e.preventDefault(); this.move(-1); }
      else if (e.key === "Enter") { e.preventDefault(); this.pick(); }
    });
    $("search-results").addEventListener("click", (e) => {
      const li = e.target.closest("[data-k]");
      if (!li) return;
      e.preventDefault();
      this.pick(+li.dataset.k);
    });
    $("search-dialog").addEventListener("click", (e) => { if (e.target === $("search-dialog")) this.close(); });
    document.addEventListener("keydown", (e) => {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") { e.preventDefault(); this.open(); return; }
      const typing = /^(INPUT|TEXTAREA|SELECT)$/.test(document.activeElement?.tagName ?? "") || document.activeElement?.isContentEditable;
      if (e.key === "/" && !typing && view.current !== "ref" && !$("search-dialog").open) { e.preventDefault(); this.open(); }
    });
  },
};
