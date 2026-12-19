// Code completion popup for the sandbox's editors. The suggestions come from
// editor/completion.js (inlined by build.py as JetCompletion), which any other editor
// can use as well; this file is only the popup: where it opens, keys and mouse.

const completer = JetCompletion.createCompleter(SPEC, { functions: SANDBOX_FUNCTIONS });

const KIND_BADGE = {
  method: ["m", "Method"], function: ["f", "Function"], field: ["·", "Field"], variable: ["x", "Lambda parameter"],
  input: ["in", "Input"], step: ["s", "Step"], keyword: ["k", "Keyword"], type: ["t", "Type"], record: ["R", "Record"], key: ["{}", "Key"],
};

const ac = {
  el: null, list: null, docEl: null,
  target: null, provider: null, result: null, sel: 0, prefix: "",
  composing: false, // a phone keyboard is still building a word (IME composition)
  pressing: false,  // a finger or the mouse is down on the popup
  pointer: "",      // what pressed it last: mouse, touch or pen

  init() {
    this.el = document.createElement("div");
    this.el.className = "ac";
    this.el.hidden = true;
    this.el.innerHTML = `<ul class="ac-list" role="listbox" id="ac-list" aria-label="Suggestions"></ul><div class="ac-doc" aria-live="polite"></div>`;
    document.body.append(this.el);
    this.list = this.el.querySelector(".ac-list");
    this.docEl = this.el.querySelector(".ac-doc");
    // Mouse: pick on mousedown, so the editor keeps focus and its selection.
    // Touch: pick on click, so a finger can still scroll the list; if the field lost focus
    // on the way, accept() gives it back.
    this.el.addEventListener("pointerdown", (e) => { this.pressing = true; this.pointer = e.pointerType; });
    const release = () => setTimeout(() => {
      if (!this.pressing) return;
      this.pressing = false;
      // Scrolled the list but picked nothing, and the field lost focus meanwhile.
      if (this.target && document.activeElement !== this.target) this.close();
    });
    window.addEventListener("pointerup", release, true);
    window.addEventListener("pointercancel", release, true);
    this.el.addEventListener("mousedown", (e) => e.preventDefault());
    const pick = (e) => {
      const li = e.target.closest("li");
      if (!li || !this.result) return;
      e.preventDefault();
      this.sel = Number(li.dataset.i);
      this.accept();
    };
    this.list.addEventListener("pointerdown", (e) => { if (e.pointerType === "mouse") pick(e); });
    this.list.addEventListener("click", (e) => { if (this.pointer !== "mouse") pick(e); });
    this.list.addEventListener("mousemove", (e) => {
      const li = e.target.closest("li");
      if (li && Number(li.dataset.i) !== this.sel) { this.sel = Number(li.dataset.i); this.paint(false); }
    });
    // Phones resize and scroll the page when the keyboard opens or the field scrolls to
    // keep the caret in view: follow the caret instead of closing.
    const follow = () => { if (this.target) requestAnimationFrame(() => this.target && this.place()); };
    window.addEventListener("resize", follow);
    window.visualViewport?.addEventListener("resize", follow);
    window.visualViewport?.addEventListener("scroll", follow);
    document.addEventListener("scroll", (e) => { if (!this.el.contains(e.target)) follow(); }, true);
  },

  /** Shows suggestions for the field's caret, or closes when there are none. */
  open(target, provider) {
    const pos = target.selectionStart;
    if (pos !== target.selectionEnd) return this.close();
    const result = provider(target.value, pos, target);
    if (!result) return this.close();
    const prefix = target.value.slice(result.from, pos);
    // Nothing left to complete: the only match is exactly what is typed.
    if (result.items.length === 1 && result.items[0].insert === target.value.slice(result.from, result.to)) return this.close();
    const same = this.target === target && this.result?.from === result.from;
    const keep = same ? result.items.findIndex((it) => it.label === this.result.items[this.sel]?.label) : -1;
    this.target = target;
    this.provider = provider;
    this.result = result;
    this.prefix = prefix;
    this.sel = keep >= 0 ? keep : 0;
    target.setAttribute("aria-expanded", "true");
    target.setAttribute("aria-controls", "ac-list");
    this.el.hidden = false;
    this.paint(true);
    this.place();
  },

  close() {
    if (!this.target) return;
    this.target.setAttribute("aria-expanded", "false");
    this.target.removeAttribute("aria-activedescendant");
    this.target = null;
    this.result = null;
    this.el.hidden = true;
  },

  paint(scroll) {
    const items = this.result.items;
    const n = this.prefix.length;
    this.list.innerHTML = items.map((it, i) => {
      const [badge, kindName] = KIND_BADGE[it.kind] ?? ["?", it.kind];
      const label = n && it.label.toLowerCase().startsWith(this.prefix.toLowerCase())
        ? `<b>${esc(it.label.slice(0, n))}</b>${esc(it.label.slice(n))}` : esc(it.label);
      const detail = it.detail && it.detail !== it.kind ? `<span class="ac-detail">${esc(it.detail.split("  ·  ")[0])}</span>` : "";
      return `<li role="option" id="ac-${i}" data-i="${i}" aria-selected="${i === this.sel}"><span class="ac-kind k-${it.kind}" title="${kindName}">${badge}</span><span class="ac-label">${label}</span>${detail}</li>`;
    }).join("");
    this.target.setAttribute("aria-activedescendant", `ac-${this.sel}`);
    const it = items[this.sel];
    const sigs = it.detail && it.detail !== it.kind ? it.detail.split("  ·  ") : [];
    this.docEl.innerHTML = (sigs.length ? `<div class="ac-sig">${sigs.map((s) => `<code>${esc(s)}</code>`).join("")}</div>` : "") +
      (it.doc ? it.doc.split("\n").map((l) => (l.startsWith("Example: ")
        ? `<div class="ac-ex"><span>Example</span><code>${esc(l.slice(9))}</code></div>` : `<p>${esc(l)}</p>`)).join("") : "");
    this.docEl.hidden = !this.docEl.innerHTML;
    // Not scrollIntoView: that can also scroll the page (and the field) on a phone.
    const li = scroll && this.list.querySelector(`[data-i="${this.sel}"]`);
    if (li) {
      if (li.offsetTop < this.list.scrollTop) this.list.scrollTop = li.offsetTop - 4;
      else if (li.offsetTop + li.offsetHeight > this.list.scrollTop + this.list.clientHeight) this.list.scrollTop = li.offsetTop + li.offsetHeight - this.list.clientHeight + 4;
    }
  },

  /**
   * Puts the popup under the caret, or above it near the bottom of the visible area. On a
   * phone the visible area is the visual viewport: the part above the keyboard, which can be
   * scrolled or zoomed away from the layout viewport that position: fixed uses.
   */
  place() {
    const { x, y, h } = caretPoint(this.target, this.result.from);
    const vv = window.visualViewport;
    const vLeft = vv?.offsetLeft ?? 0, vTop = vv?.offsetTop ?? 0;
    const vW = vv?.width ?? window.innerWidth, vH = vv?.height ?? window.innerHeight;
    // The caret scrolled out of sight: a popup pointing at nothing only gets in the way.
    if (y + h < vTop || y > vTop + vH) return this.close();
    const w = this.el.offsetWidth, ht = this.el.offsetHeight;
    const left = Math.max(vLeft + 8, Math.min(x - 28, vLeft + vW - w - 8));
    const below = y + h + 4 + ht <= vTop + vH - 8;
    const top = below ? y + h + 4 : Math.max(vTop + 8, y - ht - 4);
    this.el.style.left = `${left}px`;
    this.el.style.top = `${top}px`;
  },

  move(d) {
    const n = this.result.items.length;
    this.sel = (this.sel + d + n) % n;
    this.paint(true);
  },

  accept() {
    const it = this.result.items[this.sel];
    const t = this.target;
    const { from, to } = this.result;
    this.close();
    // A phone keyboard that is still building a word would write that word again over our
    // edit. Moving focus away and back makes it commit the word and forget it first.
    if (this.composing || document.activeElement !== t) {
      if (document.activeElement === t) t.blur();
      this.composing = false;
      t.focus({ preventScroll: true });
    }
    t.setSelectionRange(from, to);
    // insertText keeps the browser's undo history and fires the field's input event.
    if (!document.execCommand("insertText", false, it.insert)) t.setRangeText(it.insert, from, to, "end");
    t.setSelectionRange(from + it.caret, from + it.caret);
    // Straight on to the next thing: methods after "x.", arguments inside "(".
    if (it.insert[it.caret - 1] === "(" || it.kind === "field" || it.kind === "variable") this.open(t, this.provider);
  },

  keydown(e) {
    const t = e.target;
    if (e.isComposing || e.keyCode === 229) return; // the keyboard's own keys while it builds a word
    if ((e.ctrlKey && e.key === " ") || (e.ctrlKey && e.key === "Space")) {
      e.preventDefault();
      return this.open(t, t.__complete);
    }
    if (this.target !== t) return;
    const nav = { ArrowDown: 1, ArrowUp: -1, PageDown: 8, PageUp: -8 };
    if (e.key in nav && !e.altKey && !e.ctrlKey && !e.metaKey) {
      e.preventDefault(); e.stopImmediatePropagation();
      this.move(nav[e.key]);
    } else if ((e.key === "Enter" || e.key === "Tab") && !e.shiftKey && !e.ctrlKey && !e.metaKey && !e.altKey) {
      e.preventDefault(); e.stopImmediatePropagation();
      this.accept();
    } else if (e.key === "Escape") {
      e.preventDefault(); e.stopImmediatePropagation();
      this.close();
    } else if (e.key === "ArrowLeft" || e.key === "ArrowRight" || e.key === "Home" || e.key === "End") {
      this.close();
    }
  },

  input(e) {
    const t = e.target;
    // Phone keyboards send a word as it grows ("r", "ro", "rou") as composition text;
    // treat its last letter like a typed one.
    const typed = e.inputType === "insertText" ? e.data ?? ""
      : e.inputType === "insertCompositionText" ? (e.data ?? "").slice(-1) : "";
    if (this.target === t || /^[A-Za-z_.]$/.test(typed)) this.open(t, t.__complete);
    else this.close();
  },
};

/** Screen position of a character in a textarea or input (top-left of its box). */
function caretPoint(field, offset) {
  const cs = getComputedStyle(field);
  const mirror = document.createElement("div");
  for (const p of ["fontFamily", "fontSize", "fontWeight", "letterSpacing", "lineHeight", "paddingTop", "paddingLeft", "borderTopWidth", "borderLeftWidth", "tabSize", "fontVariantLigatures"]) mirror.style[p] = cs[p];
  Object.assign(mirror.style, { position: "absolute", visibility: "hidden", whiteSpace: "pre", top: "0", left: "0" });
  mirror.textContent = field.value.slice(0, offset);
  const mark = document.createElement("span");
  mark.textContent = "\u200b";
  mirror.append(mark);
  document.body.append(mirror);
  const r = field.getBoundingClientRect();
  const x = r.left + mark.offsetLeft - field.scrollLeft;
  const y = r.top + mark.offsetTop - field.scrollTop;
  const h = mark.offsetHeight;
  mirror.remove();
  return { x, y, h };
}

/**
 * Turns on completion for the fields under root that match selector. provider(text, caret, field)
 * returns { from, to, items } or null. Listeners sit on root (capture phase), so they
 * see keys before the field's own handlers and survive re-rendered fields.
 */
function attachCompletion(root, selector, provider) {
  const hit = (e) => e.target instanceof HTMLElement && e.target.matches(selector);
  root.addEventListener("keydown", (e) => {
    if (!hit(e)) return;
    e.target.__complete = provider;
    ac.keydown(e);
  }, true);
  root.addEventListener("input", (e) => {
    if (!hit(e)) return;
    e.target.__complete = provider;
    ac.input(e);
  }, true);
  root.addEventListener("focusin", (e) => {
    if (!hit(e)) return;
    e.target.setAttribute("aria-autocomplete", "list");
    e.target.setAttribute("aria-expanded", "false");
  });
  root.addEventListener("compositionstart", (e) => { if (hit(e)) ac.composing = true; }, true);
  root.addEventListener("compositionend", (e) => { if (hit(e)) ac.composing = false; }, true);
  // A tap on the popup can take focus from the field on some phones: keep the popup for it.
  root.addEventListener("focusout", (e) => { if (hit(e) && !ac.pressing) { ac.close(); ac.composing = false; } });
  root.addEventListener("pointerdown", (e) => { if (hit(e)) ac.close(); });
}

ac.init();
