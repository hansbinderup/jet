#!/usr/bin/env python3
"""Builds the Jet docs and sandbox: one self-contained HTML page with jet.js inlined.

    python3 demo/build.py                         writes dist/demo/jet-sandbox.html
    python3 demo/build.py --site-version 0.5.0    labels the page as that release

Generates dist/js/jet.js first, then fills the placeholders in
demo/sandbox.html with the runtime, demo/functions.js, the examples in
demo/examples/, the language spec (for the reference view), the docs pages
listed in demo/docs.json (Markdown rendered by demo/markdown.py), the runtime
examples in demo/runtimes/ and the page's own scripts in demo/app/. The result
needs no server and no build tools: open it straight from disk. Standard
library only.

--site-version names the docs version this page shows ("dev" for main, the
default). Links from the docs to files in the repository point at the matching
tag (vX.Y.Z) or at main for dev. demo/build_site.py builds every version for
GitHub Pages.
"""

from __future__ import annotations

import argparse
import json
import posixpath
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import markdown  # noqa: E402  (demo/markdown.py)

ROOT = Path(__file__).resolve().parent.parent
DEMO = ROOT / "demo"
OUT = ROOT / "dist" / "demo" / "jet-sandbox.html"
# The page's scripts, in load order. They share one module scope.
APP_FILES = ["common.js", "autocomplete.js", "result.js", "playground.js", "builder.js", "sandbox.js", "reference.js", "runtimes.js", "micro.js", "docs.js", "search.js", "main.js"]
# Hashes the page itself handles (see demo/app/main.js); docs may link to them as "#reference" etc.
SITE_ROUTES = ("sandbox", "draft", "examples", "build", "reference", "use", "micro", "docs")


def as_script(source: str) -> str:
    """Make an ES module's source safe to paste into one inline <script type="module">."""
    source = re.sub(r"^export ", "", source, flags=re.M)  # its exports are only used by this page
    source = re.sub(r"^import .*$", "", source, flags=re.M)
    return source.replace("</script", "<\\/script")


def load_runtimes() -> dict:
    """demo/runtimes/runtimes.json with each scenario's code (per language) and rule files filled in."""
    folder = DEMO / "runtimes"
    data = json.loads((folder / "runtimes.json").read_text(encoding="utf-8"))
    version = (ROOT / "version.txt").read_text(encoding="utf-8").strip()
    for lang in data["languages"]:
        lang["install"] = "\n".join(lang["install"]).replace("{version}", version)
    rules = {}
    for s in data["scenarios"]:
        s["code"] = {}
        for lang in data["languages"]:
            path = folder / f"{s['id']}.{lang['ext']}"
            if not path.exists():
                raise SystemExit(f"{path.relative_to(ROOT)}: missing (every scenario needs every language)")
            s["code"][lang["id"]] = path.read_text(encoding="utf-8")
        for name in s["rules"]:
            rules[name] = (folder / name).read_text(encoding="utf-8")
        s["rules"] = [{"name": name, "text": rules[name]} for name in s["rules"]]
    data["rules"] = rules
    return data


def load_micro() -> dict:
    """demo/micro/micro.json with each scenario's code (C++ and C) and rule files filled in."""
    folder = DEMO / "micro"
    data = json.loads((folder / "micro.json").read_text(encoding="utf-8"))
    version = (ROOT / "version.txt").read_text(encoding="utf-8").strip()
    data["install"] = {k: "\n".join(v).replace("{version}", version) for k, v in data["install"].items()}
    for s in data["scenarios"]:
        s["code"] = {}
        for lang in data["languages"]:
            path = folder / f"{s['id']}.{lang['ext']}"
            if not path.exists():
                raise SystemExit(f"{path.relative_to(ROOT)}: missing (every scenario needs C++ and C)")
            s["code"][lang["id"]] = path.read_text(encoding="utf-8")
        s["rules"] = [{"name": name, "text": (DEMO / "runtimes" / name).read_text(encoding="utf-8")} for name in s["rules"]]
    data["rules"] = {r["name"]: r["text"] for s in data["scenarios"] for r in s["rules"]}
    # The "two ways onto the device" diagram the Bytecode guide shows too. Its ids get their own
    # prefix here, since the docs view inlines the same file into the same page.
    svg = (ROOT / "docs" / "assets" / "micro-bytecode.svg").read_text(encoding="utf-8")
    data["diagram"] = re.sub(r'(id="|#)mb-', r"\1mbv-", svg)
    return data


def _split_h2(text: str) -> list[tuple[str, str]]:
    """Splits Markdown at its level-2 headings (outside code fences): [(heading line or "", body)]."""
    chunks, cur, head, fence = [], [], "", None
    for line in text.split("\n"):
        m = re.match(r"^\s*(```+|~~~+)", line)
        if m:
            fence = None if fence and m.group(1).startswith(fence) else (fence or m.group(1))
        if fence is None and line.startswith("## "):
            chunks.append((head, "\n".join(cur)))
            head, cur = line, []
        else:
            cur.append(line)
    chunks.append((head, "\n".join(cur)))
    return chunks


def _raise_headings(body: str) -> str:
    """Moves headings up when a section starts below level 2, so its page has no gap after the h1."""
    fence, levels, lines = False, [], body.split("\n")
    marks = []
    for k, line in enumerate(lines):
        if line.lstrip().startswith("```"):
            fence = not fence
        elif not fence and (m := re.match(r"^(#{2,6})\s", line)):
            marks.append(k)
            levels.append(len(m.group(1)))
    up = min(levels, default=2) - 2
    for k in marks:
        lines[k] = lines[k][up:]
    return "\n".join(lines)


def _take_title(body: str) -> tuple[str, str]:
    """Removes the first level-1 heading: (title, rest)."""
    m = re.search(r"^# +(.+?)\s*$", body, flags=re.M)
    if not m:
        return "", body
    return markdown.strip_inline(m.group(1)), body[:m.start()] + body[m.end():]


def load_docs(site_version: str) -> dict:
    """demo/docs.json with every page rendered to HTML and its links pointed at the site or the repository."""
    config = json.loads((DEMO / "docs.json").read_text(encoding="utf-8"))
    repo, site = config["repo"].rstrip("/"), config["site"]
    ref = "main" if site_version == "dev" else f"v{site_version}"

    # Pass 1: cut files into pages and note which page holds each heading.
    pages, anchors, first_page = [], {}, {}
    for section in config["sections"]:
        for entry in section["pages"]:
            text = (ROOT / entry["file"]).read_text(encoding="utf-8")
            parts = _split_h2(text) if entry.get("split") else [("", text)]
            for k, (head, body) in enumerate(parts):
                if head:
                    raw = head[3:].strip()
                    title = re.sub(r"^\d+[a-z]?(\.\d+)*\.?\s+", "", markdown.strip_inline(raw))
                    pid = markdown.slug(title)
                    anchors[(entry["file"], markdown.slug(markdown.strip_inline(raw)))] = (pid, "")
                    title = label = entry.get("labels", {}).get(pid, title)
                    body = _raise_headings(body)
                else:
                    title, body = _take_title(body)
                    pid, label = entry["id"], entry.get("label", title)
                first_page.setdefault(entry["file"], pid)
                for h in markdown.render(body).headings:
                    anchors.setdefault((entry["file"], h.id), (pid, h.id))
                pages.append({"id": pid, "title": title, "label": label,
                              "section": entry.get("move", {}).get(pid, section["title"]),
                              "file": entry["file"], "body": body, "split": bool(entry.get("split")) and k > 0})
    # A split page can sit in another section of the menu ("move"), so keep the sections' order.
    order = [s["title"] for s in config["sections"]]
    pages.sort(key=lambda p: order.index(p["section"]))
    ids = [p["id"] for p in pages]
    for entry in (e for s in config["sections"] for e in s["pages"]):
        if missing := (entry.get("move", {}).keys() | entry.get("labels", {}).keys()) - set(ids):
            raise SystemExit(f"demo/docs.json: no such page: {sorted(missing)}")
    if len(ids) != len(set(ids)):
        raise SystemExit(f"demo/docs.json: duplicate page ids: {sorted({i for i in ids if ids.count(i) > 1})}")

    # Pass 2: render with links rewritten.
    problems = []

    def linker(file: str):
        def link(url: str):
            if url.startswith(site):                      # the live site: stay on this version
                rest = url[len(site):]
                return "#" + (rest.lstrip("#") or "examples") if rest.startswith("#") or not rest else url
            if url.startswith("#"):
                name = url[1:]
                if (file, name) in anchors:
                    pid, aid = anchors[(file, name)]
                    return f"#docs/{pid}" + (f"/{aid}" if aid else "")
                if name.split("/")[0] in SITE_ROUTES:
                    return url
                problems.append(f"{file}: link to a missing heading: {url}")
                return url
            if re.match(r"^[a-z]+:", url):
                return None
            path, _, frag = url.partition("#")
            target = posixpath.normpath(posixpath.join(posixpath.dirname(file), path)) if path else file
            if target in first_page:
                if not frag:
                    return f"#docs/{first_page[target]}"
                if (target, frag) in anchors:
                    pid, aid = anchors[(target, frag)]
                    return f"#docs/{pid}" + (f"/{aid}" if aid else "")
                problems.append(f"{file}: link to a missing heading: {url}")
                return url
            if not (ROOT / target).exists():
                problems.append(f"{file}: link to a missing file: {url}")
            kind = "tree" if (ROOT / target).is_dir() else "blob"
            return f"{repo}/{kind}/{ref}/{target}" + (f"#{frag}" if frag else "")
        return link

    svg_ids: dict[str, str] = {}

    def imager(file: str):
        def image(src: str, alt: str):
            # Local SVGs (diagrams in docs/assets) are inlined, so they render in the single-page site
            # the same as on GitHub. Other images show only their alt text.
            if re.match(r"^[a-z]+:", src) or not src.endswith(".svg"):
                return None
            target = posixpath.normpath(posixpath.join(posixpath.dirname(file), src))
            path = ROOT / target
            if not path.is_file():
                problems.append(f"{file}: image not found: {src}")
                return None
            svg = path.read_text(encoding="utf-8")
            svg = re.sub(r"^\s*<\?xml[^>]*>\s*", "", svg)
            if "<script" in svg or not svg.startswith("<svg"):
                problems.append(f"{file}: {src} must be a plain SVG without scripts")
                return None
            for sid in re.findall(r'\sid="([^"]+)"', svg):    # every inlined SVG lands in one page
                if svg_ids.setdefault(sid, target) != target:
                    problems.append(f"{target}: id '{sid}' is also used in {svg_ids[sid]}; give each SVG its own id prefix")
            return re.sub(r"^<svg([^>]*?)\s(?:width|height)=\"[^\"]*\"([^>]*?)\s(?:width|height)=\"[^\"]*\"", r"<svg\1\2", svg, count=1).strip()
        return image

    out = []
    for p in pages:
        doc = markdown.render(p["body"], linker(p["file"]), imager(p["file"]))
        out.append({
            "id": p["id"], "title": p["title"], "label": p["label"], "section": p["section"],
            "html": re.sub(r'<h([1-6]) id="', r'<h\1 id="d-', doc.html),   # page ids stay clear of the app's own
            "toc": [{"level": h.level, "id": h.id, "text": h.text} for h in doc.headings if h.level in (2, 3)],
            "search": doc.sections,
            "source": f"{repo}/blob/{ref}/{p['file']}",
            "edit": f"{repo}/edit/main/{p['file']}",
        })
    if problems:
        raise SystemExit("docs: broken links\n  " + "\n  ".join(problems))
    nav = []
    for p in out:
        if not nav or nav[-1]["title"] != p["section"]:
            nav.append({"title": p["section"], "pages": []})
        nav[-1]["pages"].append(p["id"])
    return {"nav": nav, "pages": out, "repo": repo, "ref": ref}


def jet_literal(v) -> str:
    """A result as Jet would write it: 3 vs 3.0, 'text', [1, 2]. JSON objects and null stay JSON."""
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, int):
        return str(v)
    if isinstance(v, float):
        return repr(v)
    if isinstance(v, str):
        return "'" + v.replace("\\", "\\\\").replace("'", "\\'") + "'"
    if isinstance(v, list):
        return "[" + ", ".join(jet_literal(x) for x in v) + "]"
    return json.dumps(v, ensure_ascii=False, separators=(", ", ": "))


def show_examples(spec: dict) -> None:
    """Adds the display text of each example result. Done here because JavaScript reads 3.0 as 3."""
    for entry in [*spec["binary"], *spec["unary"], spec["index"], *spec["methods"]]:
        for ex in entry.get("examples", []):
            ex["shown"] = jet_literal(ex["result"])


def main() -> int:
    ap = argparse.ArgumentParser(description="Build the Jet docs and sandbox page.")
    ap.add_argument("--site-version", default="dev", help='release shown by this page, e.g. 0.5.0, or "dev" for main (default)')
    ap.add_argument("--out", type=Path, default=OUT, help=f"output file (default {OUT.relative_to(ROOT)})")
    args = ap.parse_args()
    subprocess.run([sys.executable, str(ROOT / "generator" / "generate.py"), "js"], check=True)
    runtime = (ROOT / "dist" / "js" / "jet.js").read_text(encoding="utf-8")
    # dist/js/bytecode.js, the compiler to micro-jet bytecode, in its own scope as JetBytecode: its
    # top-level names would clash with jet.js's in the page's one module scope.
    bytecode = as_script((ROOT / "dist" / "js" / "bytecode.js").read_text(encoding="utf-8"))
    bytecode = f"const JetBytecode = (() => {{\n{bytecode}\nreturn {{ toBytecode, Target }};\n}})();\n"
    functions = (DEMO / "functions.js").read_text(encoding="utf-8")
    spec = json.loads((ROOT / "spec" / "jet.spec.json").read_text(encoding="utf-8"))
    show_examples(spec)
    # editor/completion.js is shared with other editors; here it lives in its own scope as JetCompletion.
    completion = as_script((ROOT / "editor" / "completion.js").read_text(encoding="utf-8"))
    app = f"// ---- editor/completion.js ----\nconst JetCompletion = (() => {{\n{completion}\nreturn {{ createCompleter }};\n}})();\n"
    app += "\n".join(f"// ---- demo/app/{name} ----\n" + (DEMO / "app" / name).read_text(encoding="utf-8") for name in APP_FILES)

    examples = []
    for path in sorted((DEMO / "examples").glob("*.json")):
        ex = json.loads(path.read_text(encoding="utf-8"))
        for key in ("title", "category", "summary", "program"):
            if key not in ex:
                raise SystemExit(f"{path.relative_to(ROOT)}: missing '{key}'")
        ex["id"] = re.sub(r"^\d+[a-z]?-", "", path.stem)
        examples.append(ex)

    runtimes = load_runtimes()
    micro = load_micro()
    docs = load_docs(args.site_version)
    site = {"version": args.site_version, "release": (ROOT / "version.txt").read_text(encoding="utf-8").strip()}

    page = (DEMO / "sandbox.html").read_text(encoding="utf-8")
    fills = {
        "/*@@JET_JS@@*/": as_script(runtime),
        "/*@@BYTECODE_JS@@*/": bytecode,
        "/*@@FUNCTIONS_JS@@*/": as_script(functions),
        "/*@@EXAMPLES@@*/[]": json.dumps(examples, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@RUNTIMES@@*/{}": json.dumps(runtimes, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@MICRO@@*/{}": json.dumps(micro, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@SPEC@@*/{}": json.dumps(spec, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@DOCS@@*/{}": json.dumps(docs, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@SITE@@*/{}": json.dumps(site),
        "/*@@APP_JS@@*/": as_script(app),
    }
    for slot, text in fills.items():
        if page.count(slot) != 1:
            raise SystemExit(f"demo/sandbox.html: expected exactly one {slot}")
        page = page.replace(slot, text)

    out = args.out.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page, encoding="utf-8")
    shown = out.relative_to(ROOT) if out.is_relative_to(ROOT) else out
    print(f"demo: wrote {shown} ({len(docs['pages'])} docs pages, {len(examples)} examples, version {args.site_version})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
