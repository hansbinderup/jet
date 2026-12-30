#!/usr/bin/env python3
"""Builds the GitHub Pages site with one copy of the docs per version.

    python3 demo/build_site.py [--out _site]

Writes:

    _site/dev/index.html        main (this checkout)
    _site/vX.Y.Z/index.html     every release tag that has the docs site (demo/docs.json),
                                built from that tag with its own demo/build.py
    _site/latest/index.html     a copy of the newest release
    _site/versions.json         the list the version picker reads
    _site/index.html            sends visitors to latest/ (or dev/ before the first
                                release with docs), keeping the #hash so old links work
    _site/install.sh, .ps1      jet-cli's install scripts, from main
    _site/schema/v1/            jet-cli's JSON schemas for 1.x, from main, each at the address in its $id

Needs the tags locally (actions/checkout with fetch-depth: 0). Standard library only.
"""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SITE = "https://hansbinderup.github.io/jet/"

REDIRECT = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Jet docs</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="canonical" href="{target}">
<script>location.replace("{target}" + location.hash);</script>
</head>
<body style="background:#0b1120;color:#f1f5f9;font-family:system-ui,sans-serif">
<p>The Jet docs are at <a style="color:#4ade80" href="{target}">{target}</a>.</p>
</body>
</html>
"""


def git(*args: str) -> str:
    return subprocess.run(["git", *args], cwd=ROOT, check=True, capture_output=True, text=True).stdout


def release_tags() -> list[tuple[tuple[int, ...], str]]:
    """Release tags (vX.Y.Z) that contain the docs site, newest first."""
    tags = []
    for tag in git("tag", "--list", "v*").split():
        m = re.fullmatch(r"v(\d+)\.(\d+)\.(\d+)", tag)
        if not m:
            continue
        has_docs = subprocess.run(["git", "cat-file", "-e", f"{tag}:demo/docs.json"], cwd=ROOT, capture_output=True).returncode == 0
        if has_docs:
            tags.append((tuple(int(x) for x in m.groups()), tag))
    return sorted(tags, reverse=True)


def build(src: Path, version: str, out: Path) -> None:
    subprocess.run([sys.executable, str(src / "demo" / "build.py"), "--site-version", version, "--out", str(out)], cwd=src, check=True)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", type=Path, default=ROOT / "_site")
    args = ap.parse_args()
    out = args.out.resolve()
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    build(ROOT, "dev", out / "dev" / "index.html")
    versions = [{"id": "dev", "path": "dev/"}]

    tags = release_tags()
    with tempfile.TemporaryDirectory() as tmp:
        for _, tag in tags:
            work = Path(tmp) / tag
            git("worktree", "add", "--detach", str(work), tag)
            try:
                build(work, tag[1:], out / tag / "index.html")
            finally:
                git("worktree", "remove", "--force", str(work))
            versions.append({"id": tag[1:], "path": f"{tag}/"})

    latest = tags[0][1][1:] if tags else None
    if latest:
        (out / "latest").mkdir()
        shutil.copy(out / f"v{latest}" / "index.html", out / "latest" / "index.html")
    (out / "versions.json").write_text(json.dumps({"latest": latest, "versions": versions}, indent=2) + "\n", encoding="utf-8")
    (out / "index.html").write_text(REDIRECT.format(target="latest/" if latest else "dev/"), encoding="utf-8")
    for script in ("install.sh", "install.ps1"):
        shutil.copy(ROOT / "tools" / "jet-cli" / script, out / script)
    for schema in sorted((ROOT / "tools" / "jet-cli").glob("*.schema.json")):
        path = out / json.loads(schema.read_text(encoding="utf-8"))["$id"].removeprefix(SITE)
        path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(schema, path)
    (out / ".nojekyll").write_text("", encoding="utf-8")
    print(f"site: {', '.join(v['id'] for v in versions)} -> {out}" + (f" (latest {latest})" if latest else " (no release with docs yet)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
