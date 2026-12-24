#!/usr/bin/env python3
"""Adds up how much CI has fuzzed the runtimes: inputs run and time spent, per runtime.

    python3 scripts/fuzz-totals.py --previous fuzz.json --out fuzz.json

Reads libFuzzer's closing lines from the logs of every run of the Fuzz workflow, with the gh CLI
(GH_TOKEN with actions: read). GitHub deletes logs after 90 days, so the totals carry on from the
previous ones: --previous is a file or URL written by an earlier call, and only newer runs are
added. If it doesn't exist yet, counting starts from the oldest run that still has logs.

A fuzzer that was cancelled, or that found a bug before printing its totals, isn't counted.
"""
import argparse
import functools
import json
import re
import subprocess
import sys
import urllib.error
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = "hansbinderup/jet"
# Counted per call, oldest first. Every run takes about ten requests and a workflow's token gets
# 1,000 an hour, so a long history is caught up over a few builds.
MAX_RUNS = 60


@functools.cache
def gh_flags():
    # Logs have colour codes, which newer versions of gh only output with this flag; older ones don't know it.
    flag = "--allow-escape-sequences"
    usage = subprocess.run(["gh", "api", "--help"], capture_output=True, text=True).stdout
    return [flag] if flag in usage else []


def gh(path):
    """The response body, or None if GitHub no longer has it (deleted logs, skipped jobs)."""
    p = subprocess.run(["gh", "api", *gh_flags(), f"repos/{REPO}/actions/{path}"], capture_output=True)
    if p.returncode:
        err = p.stderr.decode(errors="replace")
        if "HTTP 404" in err or "HTTP 410" in err:
            return None
        raise RuntimeError(f"gh api {path}: {err.strip()}")
    return p.stdout.decode(errors="replace")


def previous_totals(source):
    empty = {"last_run": 0, "runtimes": {}}
    if not source:
        return empty
    if not source.startswith("https://"):
        path = Path(source)
        return json.loads(path.read_text()) if path.exists() else empty
    try:
        with urllib.request.urlopen(source, timeout=30) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        # Any other error stops here: starting over would lose the runs whose logs are gone.
        if e.code == 404:
            return empty
        raise


def new_runs(after):
    """Ids of the runs after the given one, oldest first, up to the first that is still going
    (it and the ones after it are counted next time)."""
    runs, page = [], 1
    while True:
        batch = json.loads(gh(f"workflows/fuzz.yml/runs?per_page=100&page={page}"))["workflow_runs"]
        runs += [r for r in batch if r["id"] > after]
        if len(batch) < 100 or batch[-1]["id"] <= after:
            break
        page += 1
    ids = []
    for r in sorted(runs, key=lambda r: r["id"]):
        if r["status"] != "completed":
            break
        ids.append(r["id"])
    return ids[:MAX_RUNS]


def count(run):
    """[(runtime, inputs, seconds)] for one run."""
    out = []
    for job in json.loads(gh(f"runs/{run}/jobs?per_page=100"))["jobs"]:
        name = re.fullmatch(r"fuzz \((.+)\)", job["name"])
        if not name:
            continue
        log = gh(f"jobs/{job['id']}/logs") or ""
        # A job fuzzes several runtimes and scripts/fuzz.sh puts the name in front of each line. Runs
        # from before that had one runtime per job, named after it.
        for runtime, inputs, seconds in re.findall(r"(?:\[([\w-]+)\] )?Done (\d+) runs in (\d+) second", log):
            out.append((runtime or name[1], int(inputs), int(seconds)))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--previous", help="file or https URL with the totals so far")
    ap.add_argument("--out", type=Path, required=True)
    a = ap.parse_args()

    totals = previous_totals(a.previous)
    ids = new_runs(totals["last_run"])
    with ThreadPoolExecutor(8) as pool:
        for fuzzed in pool.map(count, ids):
            for runtime, inputs, seconds in fuzzed:
                t = totals["runtimes"].setdefault(runtime, {"inputs": 0, "seconds": 0})
                t["inputs"] += inputs
                t["seconds"] += seconds
    if ids:
        totals["last_run"] = ids[-1]
    totals["runtimes"] = dict(sorted(totals["runtimes"].items()))
    totals["total"] = {k: sum(t[k] for t in totals["runtimes"].values()) for k in ("inputs", "seconds")}

    print(f"Added {len(ids)} runs of the Fuzz workflow.\n")
    print("| Runtime | Inputs | Hours |\n|---|---:|---:|")
    for runtime, t in [*totals["runtimes"].items(), ("**All**", totals["total"])]:
        print(f"| {runtime} | {t['inputs']:,} | {t['seconds'] / 3600:,.1f} |")
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.write_text(json.dumps(totals, indent=2) + "\n")


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as e:
        sys.exit(f"error: {e}")
