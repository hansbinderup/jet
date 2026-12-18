#!/usr/bin/env python3
"""Builds the Jet sandbox: one self-contained HTML page with jet.js inlined.

    python3 demo/build.py            writes dist/demo/jet-sandbox.html

Generates dist/js/jet.js first, then fills the placeholders in
demo/sandbox.html with the runtime, demo/functions.js, the examples in
demo/examples/, the language spec (for the reference view) and the page's
own scripts in demo/app/, and the runtime examples in demo/runtimes/. The result needs no server and no build tools: open it
straight from disk. Standard library only.
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEMO = ROOT / "demo"
OUT = ROOT / "dist" / "demo" / "jet-sandbox.html"
# The page's scripts, in load order. They share one module scope.
APP_FILES = ["common.js", "result.js", "playground.js", "builder.js", "reference.js", "runtimes.js", "main.js"]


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


def main() -> int:
    subprocess.run([sys.executable, str(ROOT / "generator" / "generate.py"), "js"], check=True)
    runtime = (ROOT / "dist" / "js" / "jet.js").read_text(encoding="utf-8")
    functions = (DEMO / "functions.js").read_text(encoding="utf-8")
    spec = json.loads((ROOT / "spec" / "jet.spec.json").read_text(encoding="utf-8"))
    app = "\n".join(f"// ---- demo/app/{name} ----\n" + (DEMO / "app" / name).read_text(encoding="utf-8") for name in APP_FILES)

    examples = []
    for path in sorted((DEMO / "examples").glob("*.json")):
        ex = json.loads(path.read_text(encoding="utf-8"))
        for key in ("title", "category", "summary", "program"):
            if key not in ex:
                raise SystemExit(f"{path.relative_to(ROOT)}: missing '{key}'")
        ex["id"] = re.sub(r"^\d+[a-z]?-", "", path.stem)
        examples.append(ex)

    runtimes = load_runtimes()

    page = (DEMO / "sandbox.html").read_text(encoding="utf-8")
    fills = {
        "/*@@JET_JS@@*/": as_script(runtime),
        "/*@@FUNCTIONS_JS@@*/": as_script(functions),
        "/*@@EXAMPLES@@*/[]": json.dumps(examples, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@RUNTIMES@@*/{}": json.dumps(runtimes, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@SPEC@@*/{}": json.dumps(spec, ensure_ascii=False).replace("</", "<\\/"),
        "/*@@APP_JS@@*/": as_script(app),
    }
    for slot, text in fills.items():
        if page.count(slot) != 1:
            raise SystemExit(f"demo/sandbox.html: expected exactly one {slot}")
        page = page.replace(slot, text)

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(page, encoding="utf-8")
    print(f"demo: wrote {OUT.relative_to(ROOT)} ({len(examples)} examples)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
