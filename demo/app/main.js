// Views and routing. Hashes:
//   (none), #docs     the docs home     #docs/<page>[/<heading>]   a docs page
//   #examples         the first example
//   #<example-id>     an example        #s=…       a shared editor rule
//   #build            the builder       #build=…   a shared builder rule
//   #reference[/id]   the reference
//   #use[/lang][/id]  use in your app (runtime examples)

const view = { current: "docs" };
const VIEW_TITLES = { play: "Examples · Jet", build: "Build your own · Jet", ref: "Reference · Jet", use: "Use in your app · Jet" };

function go(name, { keepHash = false, ref = "" } = {}) {
  view.current = name;
  for (const v of ["docs", "play", "build", "ref", "use"]) $(`view-${v}`).hidden = v !== name;
  for (const a of document.querySelectorAll(".nav a")) a.setAttribute("aria-current", a.dataset.view === name ? "page" : "false");
  document.body.dataset.view = name;
  if (name === "build" && !builder.rendered) { builder.rendered = true; builder.render(); }
  if (name === "ref") reference.scrollTo(ref);
  if (name === "use") runtimes.show(ref);
  if (name === "docs") docs.show(ref);
  else document.title = VIEW_TITLES[name];
  if (name !== "docs") docs.toggleMenu?.(false);
  if (!keepHash) {
    if (name === "build") setHash("build");
    else if (name === "ref") setHash(ref ? `reference/${ref}` : "reference");
    else if (name === "use") setHash(ref ? `use/${ref}` : "use");
    else if (name === "docs") setHash(ref ? `docs/${ref}` : "");
    else if (play.example) setHash(play.example.id);
  }
}

function route() {
  const h = decodeURIComponent(location.hash.slice(1));
  if (h === "" || h === "docs" || h.startsWith("docs/")) return go("docs", { keepHash: true, ref: h.slice(5) });
  if (h === "examples") { if (!play.loaded) loadExample(EXAMPLES[0]); return go("play"); }
  if (h.startsWith("s=")) {
    try {
      const { p, i } = JSON.parse(b64.dec(h.slice(2)));
      loadExample(null, { program: p, inputs: i });
    } catch { toast("That link could not be read"); loadExample(EXAMPLES[0]); }
    return go("play", { keepHash: true });
  }
  if (h === "build" || h.startsWith("build=")) {
    if (h.startsWith("build=")) {
      try { builder.set(JSON.parse(b64.dec(h.slice(6)))); builder.rendered = true; } catch { toast("That link could not be read"); }
    }
    return go("build", { keepHash: true });
  }
  if (h === "reference" || h.startsWith("reference/")) return go("ref", { keepHash: true, ref: h.slice(10) });
  if (h === "use" || h.startsWith("use/")) return go("use", { keepHash: true, ref: h.slice(4) });
  const ex = EXAMPLES.find((e) => e.id === h);
  if (ex || !play.example) loadExample(ex ?? EXAMPLES[0]);
  go("play", { keepHash: true });
}

async function share() {
  const hash = view.current === "build" ? builder.shareHash() : playShareHash();
  setHash(hash);
  try { await navigator.clipboard.writeText(location.href); toast("Link copied"); }
  catch { toast("The link is in the address bar"); }
}

$("version-select").addEventListener("change", (e) => versions.go(e.target.value));
$("share").addEventListener("click", share);
document.addEventListener("keydown", (e) => {
  if ((e.ctrlKey || e.metaKey) && e.key === "Enter") { e.preventDefault(); view.current === "build" ? builder.run() : playRun(); }
  if (e.key === "/" && view.current === "ref" && document.activeElement?.tagName !== "INPUT") { e.preventDefault(); $("ref-search").focus(); }
});
window.addEventListener("hashchange", route);

renderFunctionsBox();
renderExampleList();
builder.init();
search.init();
versions.load();
route();
