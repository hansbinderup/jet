#!/usr/bin/env python3
"""Line coverage of the generated runtimes under their own test suite.

    python3 scripts/coverage.py                      # every runtime
    python3 scripts/coverage.py cpp js               # only these
    python3 scripts/coverage.py --out coverage.json  # and write the numbers as JSON

Each runtime is generated, built with its language's own coverage tool and run through
conformance/cases, including compiling the rules to bytecode. micro-jet runs all of its tests
(ctest). Only the generated files count, not the runners. The fuzzers don't count
either: they look for crashes and don't check answers. Prints a Markdown table.

Needs what the test:<lang> scripts need, plus: gcc and gcovr (cpp, c-micro), coverage (python),
npx (js), the rustup component llvm-tools (rust). dotnet-coverage, JaCoCo and Dart's coverage package are
downloaded.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build" / "coverage"
CASES = "conformance/cases"
JACOCO = "0.8.13"


def run(*cmd, **env):
    p = subprocess.run([str(c) for c in cmd], cwd=ROOT, env={**os.environ, **env}, text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if p.returncode:
        raise RuntimeError(f"{' '.join(map(str, cmd))}\n{p.stdout}")
    return p.stdout


def gcovr(work, source):
    report = work / "report.json"
    run(sys.executable, "-m", "gcovr", "-r", ROOT, "--filter", f"{source}/", "--merge-mode-functions=separate",
        "--json-summary", report, "--gcov-ignore-errors=all", work)
    r = json.loads(report.read_text())
    return r["line_covered"], r["line_total"]


def cpp(work):
    # -fkeep-inline-functions: without it gcc leaves out functions nothing calls, and they'd never count as missed.
    run("cmake", "-S", "conformance/cpp", "-B", work, "-DCMAKE_CXX_FLAGS=--coverage -O0 -fkeep-inline-functions", CXX="g++")
    run("cmake", "--build", work)
    run(work / "run-cpp", CASES, "--write-bytecode", work / "bytecode")
    run(work / "json-test")
    return gcovr(work, "dist/cpp")


def c_micro(work):
    flags = "--coverage -O0"
    run("cmake", "-S", "conformance/c-micro", "-B", work, f"-DCMAKE_C_FLAGS={flags}", f"-DCMAKE_CXX_FLAGS={flags}", CC="gcc", CXX="g++")
    run("cmake", "--build", work)
    run("ctest", "--test-dir", work, "--output-on-failure")
    return gcovr(work, "dist/c-micro")


def js(work):
    run("node", "conformance/run-js.mjs", "--write-bytecode", work / "bytecode", NODE_V8_COVERAGE=str(work / "v8"))
    run("npx", "--yes", "c8@10", "report", "--temp-directory", work / "v8", "--include", "dist/js/**",
        "--reporter", "json-summary", "--reports-dir", work)
    r = json.loads((work / "coverage-summary.json").read_text())["total"]["lines"]
    return r["covered"], r["total"]


def python(work):
    data = f"--data-file={work / 'data'}"
    run(sys.executable, "-m", "coverage", "run", data, "--include=dist/python/*", "conformance/run-py.py",
        "--write-bytecode", work / "bytecode")
    run(sys.executable, "-m", "coverage", "json", data, "-o", work / "report.json")
    r = json.loads((work / "report.json").read_text())["totals"]
    return r["covered_lines"], r["num_statements"]


def csharp(work):
    tools = ROOT / "build" / "tools"
    if not (tools / "dotnet-coverage").exists():
        run("dotnet", "tool", "install", "--tool-path", tools, "dotnet-coverage")
    run("dotnet", "build", "--nologo", "-v", "quiet", "-p:TreatWarningsAsErrors=false", "-o", work / "bin", "conformance/csharp")
    run(tools / "dotnet-coverage", "collect", "-f", "cobertura", "-o", work / "report.xml",
        f"dotnet {work / 'bin' / 'Conformance.dll'} --write-bytecode {work / 'bytecode'}")
    lines = {}  # a line can be in more than one class (lambdas)
    for c in ET.parse(work / "report.xml").iter("class"):
        if "/dist/csharp/" in c.get("filename"):
            for line in c.iter("line"):
                key = c.get("filename"), line.get("number")
                lines[key] = lines.get(key, False) or line.get("hits") != "0"
    return sum(lines.values()), len(lines)


def llvm_cov(tools, work, binary, source):
    run(tools / "llvm-profdata", "merge", "-o", work / "profile", *work.glob("*.profraw"))
    report = json.loads(run(tools / "llvm-cov", "export", "--summary-only", "-instr-profile", work / "profile", binary))
    files = [f["summary"]["lines"] for f in report["data"][0]["files"] if source in f["filename"]]
    return sum(f["covered"] for f in files), sum(f["count"] for f in files)


def rust(work):
    target = work / "target"
    run("cargo", "run", "--quiet", "--manifest-path", "conformance/rust/Cargo.toml", "--target-dir", target,
        "--", "--write-bytecode", work / "bytecode",
        RUSTFLAGS="-Cinstrument-coverage", LLVM_PROFILE_FILE=str(work / "%p.profraw"))
    host = re.search(r"host: (\S+)", run("rustc", "-vV"))[1]
    llvm = Path(run("rustc", "--print", "sysroot").strip()) / "lib" / "rustlib" / host / "bin"
    return llvm_cov(llvm, work, target / "debug" / "conformance", "/dist/rust/")


def kotlin(work):
    jars = {}
    for name, suffix in (("agent", "runtime"), ("cli", "nodeps")):
        jars[name] = work / f"{name}.jar"
        path = f"org/jacoco/org.jacoco.{name}/{JACOCO}/org.jacoco.{name}-{JACOCO}-{suffix}.jar"
        try:
            run("curl", "-fsSL", "--retry", "3", "-o", jars[name], f"https://repo1.maven.org/maven2/{path}")
        except RuntimeError:  # Maven Central refuses CI's shared addresses at busy times; Google mirrors it
            run("curl", "-fsSL", "--retry", "3", "-o", jars[name], f"https://maven-central.storage-download.googleapis.com/maven2/{path}")
    run("gradle", "--quiet", "--project-dir", "conformance/kotlin", "installDist")
    build = ROOT / "build" / "conformance-kotlin"
    lib = next((build / "install").glob("*/lib"))
    run("java", f"-javaagent:{jars['agent']}=destfile={work / 'data'}", "-cp", f"{lib}/*", "RunnerKt",
        "--write-bytecode", work / "bytecode")
    run("java", "-jar", jars["cli"], "report", work / "data", "--classfiles", build / "classes" / "kotlin" / "main",
        "--xml", work / "report.xml")
    covered = total = 0
    for f in ET.parse(work / "report.xml").iter("sourcefile"):
        if (ROOT / "dist" / "kotlin" / f.get("name")).exists():
            for c in f.findall("counter[@type='LINE']"):
                covered += int(c.get("covered"))
                total += int(c.get("covered")) + int(c.get("missed"))
    return covered, total


def swift(work):
    build = work / "build"
    run("swift", "build", "--package-path", "conformance/swift", "--scratch-path", build,
        "-Xswiftc", "-profile-generate", "-Xswiftc", "-profile-coverage-mapping")
    binary = build / "debug" / "run-swift"
    run(binary, "--write-bytecode", work / "bytecode", LLVM_PROFILE_FILE=str(work / "%p.profraw"))
    # packages/swift has the same files as dist/swift (CI checks); the toolchain brings its own llvm-cov.
    return llvm_cov(Path(shutil.which("swift")).resolve().parent, work, binary, "/packages/swift/Sources/Jet/")


def dart(work):
    # The VM counts the lines itself: it waits at the end of the suite until they have been read.
    info, report = work / "service.json", work / "report.json"
    run("dart", "pub", "global", "activate", "coverage")
    suite = subprocess.Popen(["dart", "--enable-vm-service=0", "--disable-service-auth-codes", "--pause-isolates-on-exit",
                              f"--write-service-info={info.as_uri()}", "conformance/dart/run.dart",
                              "--write-bytecode", str(work / "bytecode")], cwd=ROOT, stdout=subprocess.DEVNULL)
    try:
        for _ in range(300):
            if info.exists() and info.read_text().strip():
                break
            time.sleep(0.1)
        run("dart", "pub", "global", "run", "coverage:collect_coverage", "--uri", json.loads(info.read_text())["uri"],
            "--wait-paused", "--resume-isolates", "--out", report)
        if suite.wait(timeout=60):
            raise RuntimeError("the Dart conformance suite failed")
    finally:
        suite.kill()
    lines = {}
    for f in json.loads(report.read_text())["coverage"]:
        if f["source"].endswith("/dist/dart/jet.dart"):
            for line, hits in zip(f["hits"][::2], f["hits"][1::2]):
                lines[line] = lines.get(line, 0) + hits
    return sum(1 for n in lines.values() if n), len(lines)


RUNTIMES = {"cpp": ("C++", cpp), "js": ("JavaScript", js), "python": ("Python", python), "csharp": ("C#", csharp),
            "rust": ("Rust", rust), "kotlin": ("Kotlin", kotlin),
            "swift": ("Swift", swift), "dart": ("Dart", dart), "c-micro": ("micro-jet", c_micro)}


def measure(lang):
    work = OUT / lang
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    covered, total = RUNTIMES[lang][1](work)
    if not total:
        raise RuntimeError(f"{lang}: the report has no lines from the runtime")
    return {"covered": covered, "lines": total}


def percent(r):
    # Rounded down, so 100% means every line.
    return f"{r['covered'] * 1000 // r['lines'] / 10:.1f}%"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("runtimes", nargs="*", metavar="runtime", help=f"any of {', '.join(RUNTIMES)} (default: all)")
    ap.add_argument("--out", type=Path, help="write the numbers here as JSON")
    a = ap.parse_args()
    langs = a.runtimes or list(RUNTIMES)
    if unknown := set(langs) - set(RUNTIMES):
        ap.error(f"unknown runtime {', '.join(sorted(unknown))}")

    run(sys.executable, "generator/generate.py", *langs)
    with ThreadPoolExecutor(2) as pool:
        results = dict(zip(langs, pool.map(measure, langs)))
    total = {k: sum(r[k] for r in results.values()) for k in ("covered", "lines")}

    print("| Runtime | Lines covered | Lines | Coverage |\n|---|---:|---:|---:|")
    for lang, r in results.items():
        print(f"| {RUNTIMES[lang][0]} | {r['covered']:,} | {r['lines']:,} | {percent(r)} |")
    print(f"| **All** | {total['covered']:,} | {total['lines']:,} | **{percent(total)}** |")
    if a.out:
        a.out.parent.mkdir(parents=True, exist_ok=True)
        a.out.write_text(json.dumps({"total": total, "runtimes": results}, indent=2) + "\n")


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as e:
        sys.exit(f"error: {e}")
