// Views and routing. Hashes:
//   (none), #docs     the docs home     #docs/<page>[/<heading>]   a docs page
//   #sandbox          the sandbox, on the rule it last had open (your draft at first)
//   #draft            your draft        #examples  the first example
//   #<example-id>     an example        #s=…       a shared rule (JSON text)
//   #build            your draft in Form mode      #build=…   a shared rule (form state)
//   #reference[/id]   the reference
//   #use[/lang][/id]  use in your app (runtime examples)
//   #micro[/lang][/id]  micro-jet, Jet on microcontrollers

const view = { current: "docs" };
const VIEW_TITLES = { play: "Sandbox · Jet", ref: "Reference · Jet", use: "Use in your app · Jet", micro: "micro-jet · Jet" };

function go(name, { keepHash = false, ref = "" } = {}) {
  view.current = name;
  for (const v of ["docs", "play", "ref", "use", "micro"]) $(`view-${v}`).hidden = v !== name;
  for (const a of document.querySelectorAll(".nav a")) a.setAttribute("aria-current", a.dataset.view === name ? "page" : "false");
  document.body.dataset.view = name;
  if (name === "ref") reference.scrollTo(ref);
  if (name === "use") runtimes.show(ref);
  if (name === "micro") micro.show(ref);
  if (name === "docs") docs.show(ref);
  else document.title = VIEW_TITLES[name];
  if (name !== "docs") docs.toggleMenu?.(false);
  if (!keepHash) {
    if (name === "ref") setHash(ref ? `reference/${ref}` : "reference");
    else if (name === "use") setHash(ref ? `use/${ref}` : "use");
    else if (name === "micro") setHash(ref ? `micro/${ref}` : "micro");
    else if (name === "docs") setHash(ref ? `docs/${ref}` : "");
    else if (name === "play" && sandbox.doc) setHash(sandbox.hash());
  }
}

function route() {
  const h = decodeURIComponent(location.hash.slice(1));
  if (h === "" || h === "docs" || h.startsWith("docs/")) return go("docs", { keepHash: true, ref: h.slice(5) });
  if (h === "sandbox") { if (!sandbox.doc) sandbox.open({ kind: "draft" }); return go("play"); }
  if (h === "draft") { sandbox.open({ kind: "draft" }); return go("play", { keepHash: true }); }
  if (h === "examples") { sandbox.open({ kind: "example", ex: EXAMPLES[0] }); return go("play"); }
  if (h.startsWith("s=")) {
    try {
      const { p, i } = JSON.parse(b64.dec(h.slice(2)));
      loadExample(null, { program: p, inputs: i });
    } catch { toast("That link could not be read"); loadExample(EXAMPLES[0]); }
    return go("play", { keepHash: true });
  }
  if (h === "build") { sandbox.open({ kind: "draft" }, { mode: "form" }); return go("play", { keepHash: true }); }
  if (h.startsWith("build=")) {
    try { sandbox.open({ kind: "custom", state: JSON.parse(b64.dec(h.slice(6))) }, { mode: "form" }); }
    catch { toast("That link could not be read"); sandbox.open({ kind: "draft" }, { mode: "form" }); }
    return go("play", { keepHash: true });
  }
  if (h === "reference" || h.startsWith("reference/")) return go("ref", { keepHash: true, ref: h.slice(10) });
  if (h === "use" || h.startsWith("use/")) return go("use", { keepHash: true, ref: h.slice(4) });
  if (h === "micro" || h.startsWith("micro/")) return go("micro", { keepHash: true, ref: h.slice(6) });
  const ex = EXAMPLES.find((e) => e.id === h);
  if (ex) sandbox.open({ kind: "example", ex });
  else if (!sandbox.doc) sandbox.open({ kind: "draft" });
  go("play", { keepHash: !!ex });
}

async function share() {
  const hash = sandbox.shareHash();
  setHash(hash);
  try { await navigator.clipboard.writeText(location.href); toast("Link copied"); }
  catch { toast("The link is in the address bar"); }
}

$("version-select").addEventListener("change", (e) => versions.go(e.target.value));
$("share").addEventListener("click", share);
document.addEventListener("keydown", (e) => {
  if ((e.ctrlKey || e.metaKey) && e.key === "Enter") { e.preventDefault(); sandbox.run(); }
  if (e.key === "/" && view.current === "ref" && document.activeElement?.tagName !== "INPUT") { e.preventDefault(); $("ref-search").focus(); }
});
window.addEventListener("hashchange", route);

renderFunctionsBox();
builder.init();
sandbox.init();
renderExampleList();
$("run").addEventListener("click", () => sandbox.run());
search.init();
versions.load();
route();
