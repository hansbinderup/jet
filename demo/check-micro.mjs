// Builds and runs the micro-jet programs in demo/micro/ (the site's micro-jet view), in C and in
// C++, against the generated microjet.h. Each must print exactly the lines listed under "prints" in
// micro.json, and a scenario with "same_as" must print the same values as that scenario of
// demo/runtimes/ (JSON compared by value): the same rules give the same answers everywhere.
//
//   python3 generator/generate.py c-micro && node demo/check-micro.mjs
//
// Needs cc and c++ (gcc or clang). Each program runs in a fresh folder holding its rule files.

import { execFileSync } from "node:child_process";
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const DIR = join(ROOT, "demo", "micro");
const RULES = join(ROOT, "demo", "runtimes");
const micro = JSON.parse(readFileSync(join(DIR, "micro.json"), "utf8"));
const runtimes = JSON.parse(readFileSync(join(RULES, "runtimes.json"), "utf8"));
const cc = process.env.CC || "cc", cxx = process.env.CXX || "c++";
const warn = ["-Wall", "-Wextra", "-Wpedantic", "-Werror"];

/** A line for comparing runtimes: JSON by value with sorted keys, anything else as is. */
function normalize(line) {
  const sortKeys = (v) => (v && typeof v === "object" && !Array.isArray(v)
    ? Object.fromEntries(Object.keys(v).sort().map((k) => [k, sortKeys(v[k])])) : Array.isArray(v) ? v.map(sortKeys) : v);
  try { return JSON.stringify(sortKeys(JSON.parse(line))); } catch { return line.trimEnd(); }
}

// The package layout: include/microjet/microjet.h and microjet.hpp, and one file with the implementation.
const build = mkdtempSync(join(tmpdir(), "jet-micro-"));
mkdirSync(join(build, "include", "microjet"), { recursive: true });
copyFileSync(join(ROOT, "dist", "c-micro", "microjet.h"), join(build, "include", "microjet", "microjet.h"));
copyFileSync(join(ROOT, "langs", "c-micro", "microjet.hpp"), join(build, "include", "microjet", "microjet.hpp"));
writeFileSync(join(build, "impl.c"), '#define MICROJET_IMPLEMENTATION\n#include "microjet/microjet.h"\n');
execFileSync(cc, ["-std=c99", ...warn, "-c", "-I", join(build, "include"), join(build, "impl.c"), "-o", join(build, "impl.o")], { stdio: "inherit" });

const compile = {
  c: (src, out) => execFileSync(cc, ["-std=c99", "-D_POSIX_C_SOURCE=200809L", ...warn, "-I", join(build, "include", "microjet"), src, "-o", out, "-lm"], { stdio: "inherit" }),
  cpp: (src, out) => execFileSync(cxx, ["-std=c++17", ...warn, "-I", join(build, "include"), src, join(build, "impl.o"), "-o", out, "-lm"], { stdio: "inherit" }),
};

let failed = 0, passed = 0;
for (const s of micro.scenarios) {
  if (s.same_as) {
    const other = runtimes.scenarios.find((r) => r.id === s.same_as);
    if (!other || JSON.stringify(s.prints.map(normalize)) !== JSON.stringify(other.prints.cpp.map(normalize))) {
      failed++;
      console.error(`FAIL ${s.id}: micro-jet prints different values than the "${s.same_as}" example in demo/runtimes`);
    }
  }
  for (const lang of micro.languages) {
    const file = `${s.id}.${lang.ext}`;
    const cwd = mkdtempSync(join(tmpdir(), "jet-micro-example-"));
    try {
      for (const r of s.rules) copyFileSync(join(RULES, r), join(cwd, r));
      const exe = join(cwd, "example");
      compile[lang.id](join(DIR, file), exe);
      const out = execFileSync(exe, [], { cwd, encoding: "utf8" }).trimEnd().split("\n");
      if (JSON.stringify(out) !== JSON.stringify(s.prints)) {
        failed++;
        console.error(`FAIL demo/micro/${file}\n  expected:\n    ${s.prints.join("\n    ")}\n  printed:\n    ${out.join("\n    ")}`);
      } else passed++;
    } catch (e) {
      failed++;
      console.error(`FAIL demo/micro/${file}: ${e.stderr || e.message}`);
    } finally {
      rmSync(cwd, { recursive: true, force: true });
    }
  }
}
rmSync(build, { recursive: true, force: true });
console.log(`micro-jet examples: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
