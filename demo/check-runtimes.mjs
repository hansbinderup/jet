// Runs the runtime examples in demo/runtimes/ (the sandbox's "Use in your app" view). Each file
// must print exactly the lines listed for its language under "prints" in runtimes.json, and every
// language must print the same values (JSON compared by value, since key order and 271 vs 271.0
// differ between languages).
//
//   node demo/check-runtimes.mjs              JavaScript and Python
//   node demo/check-runtimes.mjs cpp          C++ only (builds with CMake into build/runtimes)
//   node demo/check-runtimes.mjs csharp       C# only (builds with dotnet into build/runtimes-csharp)
//   node demo/check-runtimes.mjs rust         Rust only (builds with cargo into build/runtimes-rust)
//   node demo/check-runtimes.mjs kotlin       Kotlin only (builds with Gradle into build/runtimes-kotlin)
//   node demo/check-runtimes.mjs swift        Swift only (builds with swiftc into build/runtimes-swift)
//   node demo/check-runtimes.mjs dart         Dart only (a package in build/runtimes-dart)
//
// Generate the runtimes first: python3 generator/generate.py js|python|cpp|csharp|rust|kotlin|swift|dart.
// Each example runs in a fresh folder holding its rule files, as a reader would run it.

import { execFileSync } from "node:child_process";
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const DIR = join(ROOT, "demo", "runtimes");
const { languages, scenarios } = JSON.parse(readFileSync(join(DIR, "runtimes.json"), "utf8"));
const wanted = process.argv.length > 2 ? process.argv.slice(2) : ["js", "python"];
const python = process.platform === "win32" ? "python" : "python3";

/** A line for comparing languages: JSON by value with sorted keys, anything else as is. */
function normalize(line) {
  const sortKeys = (v) => (v && typeof v === "object" && !Array.isArray(v)
    ? Object.fromEntries(Object.keys(v).sort().map((k) => [k, sortKeys(v[k])])) : Array.isArray(v) ? v.map(sortKeys) : v);
  try { return JSON.stringify(sortKeys(JSON.parse(line))); } catch { return line.trimEnd(); }
}

if (wanted.includes("cpp")) {
  const build = join(ROOT, "build", "runtimes");
  execFileSync("cmake", ["-S", DIR, "-B", build], { stdio: "inherit" });
  execFileSync("cmake", ["--build", build], { stdio: "inherit" });
}

// Each C# example is a console app of its own (top-level statements), built against the generated
// Jet.cs with the settings of `dotnet new console` (implicit usings, nullable).
const csharpBuild = (id) => join(ROOT, "build", "runtimes-csharp", id);
if (wanted.includes("csharp")) {
  for (const s of scenarios) {
    const dir = csharpBuild(s.id);
    mkdirSync(dir, { recursive: true });
    writeFileSync(join(dir, `${s.id}.csproj`), `<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net8.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
    <TreatWarningsAsErrors>true</TreatWarningsAsErrors>
    <RollForward>Major</RollForward>
  </PropertyGroup>
  <ItemGroup>
    <Compile Include="${join(DIR, `${s.id}.cs`)}" />
    <Compile Include="${join(ROOT, "dist", "csharp", "Jet.cs")}" />
    <Compile Include="${join(ROOT, "dist", "csharp", "JetBytecode.cs")}" />
  </ItemGroup>
</Project>
`);
    execFileSync("dotnet", ["build", dir, "--nologo", "--verbosity", "quiet", "--output", join(dir, "out")], { stdio: "inherit" });
  }
}

// The Rust examples are binaries of one cargo package (demo/runtimes/Cargo.toml) using the generated jet.rs.
const rustBuild = join(ROOT, "build", "runtimes-rust");
if (wanted.includes("rust")) {
  execFileSync("cargo", ["build", "--quiet", "--manifest-path", join(DIR, "Cargo.toml"), "--target-dir", rustBuild], { stdio: "inherit" });
}

// The Kotlin examples are one Gradle project (demo/runtimes/build.gradle.kts), each file with a main().
const kotlinBuild = join(ROOT, "build", "runtimes-kotlin");
if (wanted.includes("kotlin")) {
  execFileSync("gradle", ["--quiet", "--project-dir", DIR, "install"], { stdio: "inherit" });
}

// The Swift examples are scripts that import the runtime as a module of its own, as the package has it.
const swiftBuild = join(ROOT, "build", "runtimes-swift");
if (wanted.includes("swift")) {
  mkdirSync(swiftBuild, { recursive: true });
  const swiftc = (...args) => execFileSync("swiftc", ["-warnings-as-errors", ...args], { cwd: swiftBuild, stdio: "inherit" });
  const runtime = ["Jet.swift", "JetBytecode.swift"].map((f) => join(ROOT, "dist", "swift", f));
  swiftc("-module-name", "Jet", "-parse-as-library", "-emit-module", "-emit-library", "-static", "-o", "libJet.a", ...runtime);
  for (const s of scenarios) swiftc("-I", ".", "-L", ".", "-lJet", "-o", s.id, join(DIR, `${s.id}.swift`));
}

// The Dart examples import the runtime as the package pub installs: a package config maps its name to a folder.
const dartBuild = join(ROOT, "build", "runtimes-dart");
if (wanted.includes("dart")) {
  mkdirSync(join(dartBuild, "lib"), { recursive: true });
  copyFileSync(join(ROOT, "dist", "dart", "jet.dart"), join(dartBuild, "lib", "jet_lang_runtime.dart"));
  writeFileSync(join(dartBuild, "package_config.json"), JSON.stringify({
    configVersion: 2,
    packages: [{ name: "jet_lang_runtime", rootUri: "./", packageUri: "lib/", languageVersion: "3.0" }],
  }));
}

const run = {
  js(source, cwd) {
    const jet = pathToFileURL(join(ROOT, "dist", "js", "jet.js")).href;
    const bytecode = pathToFileURL(join(ROOT, "dist", "js", "bytecode.js")).href;
    writeFileSync(join(cwd, "main.mjs"), source.replaceAll('"@jet-lang/runtime"', JSON.stringify(jet))
      .replaceAll('"@jet-lang/runtime/bytecode"', JSON.stringify(bytecode)));
    return execFileSync(process.execPath, ["main.mjs"], { cwd, encoding: "utf8" });
  },
  python(source, cwd) {
    writeFileSync(join(cwd, "main.py"), source);
    // jet_lang_runtime as the pip package lays it out: the runtime, and bytecode.py next to it.
    const pkg = join(cwd, "site", "jet_lang_runtime");
    mkdirSync(pkg, { recursive: true });
    copyFileSync(join(ROOT, "dist", "python", "jet_lang_runtime.py"), join(pkg, "__init__.py"));
    copyFileSync(join(ROOT, "dist", "python", "jet_bytecode.py"), join(pkg, "bytecode.py"));
    const env = { ...process.env, PYTHONPATH: join(cwd, "site") };
    return execFileSync(python, ["main.py"], { cwd, env, encoding: "utf8" });
  },
  cpp(_source, cwd, id) {
    return execFileSync(join(ROOT, "build", "runtimes", id), [], { cwd, encoding: "utf8" });
  },
  csharp(_source, cwd, id) {
    return execFileSync("dotnet", [join(csharpBuild(id), "out", `${id}.dll`)], { cwd, encoding: "utf8" });
  },
  rust(_source, cwd, id) {
    return execFileSync(join(rustBuild, "debug", id), [], { cwd, encoding: "utf8" });
  },
  kotlin(_source, cwd, id) {
    // load-and-evaluate.kt compiles to the class Load_and_evaluateKt.
    const main = `${id[0].toUpperCase()}${id.slice(1).replaceAll("-", "_")}Kt`;
    return execFileSync("java", ["-cp", join(kotlinBuild, "lib", "*"), main], { cwd, encoding: "utf8" });
  },
  swift(_source, cwd, id) {
    return execFileSync(join(swiftBuild, id), [], { cwd, encoding: "utf8" });
  },
  dart(_source, cwd, id) {
    return execFileSync("dart", [`--packages=${join(dartBuild, "package_config.json")}`, join(DIR, `${id}.dart`)], { cwd, encoding: "utf8" });
  },
};

let failed = 0, passed = 0;
for (const s of scenarios) {
  const [first, ...rest] = languages;
  for (const lang of rest) {
    if (JSON.stringify(s.prints[lang.id].map(normalize)) !== JSON.stringify(s.prints[first.id].map(normalize))) {
      failed++;
      console.error(`FAIL ${s.id}: ${lang.name} prints different values than ${first.name} (see runtimes.json)`);
    }
  }
  for (const lang of languages.filter((l) => wanted.includes(l.id))) {
    const file = `${s.id}.${lang.ext}`;
    const cwd = mkdtempSync(join(tmpdir(), "jet-example-"));
    try {
      for (const r of s.rules) copyFileSync(join(DIR, r), join(cwd, r));
      const out = run[lang.id](readFileSync(join(DIR, file), "utf8"), cwd, s.id).trimEnd().split("\n");
      const want = s.prints[lang.id];
      if (JSON.stringify(out) !== JSON.stringify(want)) {
        failed++;
        console.error(`FAIL demo/runtimes/${file}\n  expected:\n    ${want.join("\n    ")}\n  printed:\n    ${out.join("\n    ")}`);
      } else passed++;
    } catch (e) {
      failed++;
      console.error(`FAIL demo/runtimes/${file}: ${e.stderr || e.message}`);
    } finally {
      rmSync(cwd, { recursive: true, force: true });
    }
  }
}
console.log(`runtime examples: ${passed} passed, ${failed} failed (${wanted.join(", ")})`);
process.exit(failed ? 1 : 0);
