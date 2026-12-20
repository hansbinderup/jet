// Builds and runs the micro-jet programs in demo/micro/ (the site's micro-jet view) as Zephyr apps,
// in C and in C++, on a Cortex-M3 in QEMU (qemu_cortex_m3). Each must print exactly the lines listed under "prints" in
// micro.json, and a scenario with "same_as" must print the same values as that scenario of
// demo/runtimes/ (JSON compared by value): the same rules give the same answers everywhere.
//
// Needs a west workspace with this checkout as its manifest (west.yml at the repo root):
//   west init -l jet && west update && node jet/demo/check-micro.mjs
// Needs qemu-system-arm. JET_ZEPHYR_BOARD=native_sim/native/64 runs them on the host instead
// (C only: native_sim's C++ library is the host's, whose headers clash with some Zephyr drivers').

import { execFileSync, spawnSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const DIR = join(ROOT, "demo", "micro");
const RULES = join(ROOT, "demo", "runtimes");
const BUILD = join(ROOT, "build", "micro-examples");
const micro = JSON.parse(readFileSync(join(DIR, "micro.json"), "utf8"));
const runtimes = JSON.parse(readFileSync(join(RULES, "runtimes.json"), "utf8"));
const board = process.env.JET_ZEPHYR_BOARD || "qemu_cortex_m3";

/** A line for comparing runtimes: JSON by value with sorted keys, anything else as is. */
function normalize(line) {
  const sortKeys = (v) => (v && typeof v === "object" && !Array.isArray(v)
    ? Object.fromEntries(Object.keys(v).sort().map((k) => [k, sortKeys(v[k])])) : Array.isArray(v) ? v.map(sortKeys) : v);
  try { return JSON.stringify(sortKeys(JSON.parse(line))); } catch { return line.trimEnd(); }
}

/** Runs a built program and returns what it printed. The programs never exit, as on a device, so
 * each runs for a few seconds. */
function run(dir) {
  const r = board.startsWith("native_sim")
    ? spawnSync(join(dir, "zephyr", "zephyr.exe"), ["-stop_at=1"], { encoding: "utf8" })
    : spawnSync("qemu-system-arm", ["-machine", "lm3s6965evb", "-cpu", "cortex-m3", "-nographic", "-kernel", join(dir, "zephyr", "zephyr.elf")],
      { encoding: "utf8", timeout: 8000, killSignal: "SIGKILL" });
  return r.stdout || "";
}

/** What the program printed: native_sim's own lines left out. */
function printed(text) {
  return text.split("\n").map((l) => l.trimEnd()).filter((l) => l && !/^Stopped at /.test(l) && !/connected to pseudotty/.test(l));
}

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
    const dir = join(BUILD, `${s.id}-${lang.id}`);
    try {
      try {
        execFileSync("west", ["build", "-p", "auto", "-b", board, "-d", dir, join(DIR, "app"), "--", `-DEXAMPLE=${file}`],
          { encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
      } catch (e) {
        throw new Error(`build failed:\n${`${e.stdout || ""}${e.stderr || ""}`.split("\n").slice(-40).join("\n")}`);
      }
      const out = printed(run(dir));
      if (JSON.stringify(out) !== JSON.stringify(s.prints)) {
        failed++;
        console.error(`FAIL demo/micro/${file}\n  expected:\n    ${s.prints.join("\n    ")}\n  printed:\n    ${out.join("\n    ")}`);
      } else passed++;
    } catch (e) {
      failed++;
      console.error(`FAIL demo/micro/${file}: ${e.message}`);
    }
  }
}
console.log(`micro-jet examples: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
