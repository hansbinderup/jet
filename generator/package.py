#!/usr/bin/env python3
"""Assemble the release packages from the generated runtimes.

    python3 generator/package.py            generate every runtime, then package it
    python3 generator/package.py dart       only the Dart package, for .github/workflows/pub.yml

Reads the version from version.txt (kept by release-please) and writes:

    dist/packages/js/                  the npm package (publish with `npm publish` from here)
    dist/packages/cpp/jet-cpp-<v>/     the CMake package, as it appears in the tarball
    dist/release/jet-cpp-<v>.tar.gz    C++: CMake package (FetchContent, find_package)
    dist/packages/vcpkg/jet-lang/      the vcpkg port for that tarball (use with --overlay-ports)
    dist/release/jet-vcpkg-port-<v>.tar.gz  C++: the vcpkg port, as a release asset
    dist/release/jet.hpp               C++: the single header, for copying by hand
    dist/release/bytecode.hpp          C++: the optional compiler to micro-jet bytecode (next to jet.hpp)
    dist/packages/c-micro/jet-micro-<v>/  the micro-jet CMake package, as it appears in the tarball
    dist/release/jet-micro-<v>.tar.gz     micro-jet (C99, C++ wrapper): CMake package
    dist/release/microjet.h, microjet.hpp  micro-jet: the header and wrapper, for copying by hand
    dist/release/jet.js                JavaScript: the single module, for copying by hand
    dist/release/bytecode.js           JavaScript: the optional compiler to micro-jet bytecode (next to jet.js)
    dist/release/jet-lang-runtime-<v>.tgz  JavaScript: the npm package, as `npm pack` builds it
    dist/packages/python/              the PyPI package source
    dist/release/jet_lang_runtime.py   Python: the single module, for copying by hand
    dist/release/jet_bytecode.py       Python: the optional compiler to micro-jet bytecode (next to jet_lang_runtime.py)
    dist/release/jet_lang_runtime-<v>-py3-none-any.whl, jet_lang_runtime-<v>.tar.gz
                                       Python: the PyPI package (wheel and sdist)
    dist/packages/csharp/              the NuGet package source
    dist/release/Jet.cs                .NET: the single C# file, for copying by hand
    dist/release/JetBytecode.cs        .NET: the optional compiler to micro-jet bytecode (next to Jet.cs)
    dist/release/JetLang.Runtime.<v>.nupkg, JetLang.Runtime.<v>.snupkg
                                       .NET: the NuGet package and its symbols
    dist/packages/rust/                the crate source (publish with `cargo publish` from here)
    dist/release/jet.rs                Rust: the single source file, for copying by hand
    dist/release/jet-lang-runtime-<v>.crate  Rust: the crate, as `cargo package` builds it
    dist/packages/kotlin/              the Maven package source; build/repo in it is a Maven repository with the package
    dist/release/Jet.kt                Kotlin: the single source file, for copying by hand
    dist/release/JetBytecode.kt        Kotlin: the optional compiler to micro-jet bytecode (next to Jet.kt)
    dist/release/jet-lang-runtime-<v>.jar, jet-lang-runtime-<v>-sources.jar
                                       Kotlin, Java and Android: the Maven package
    dist/release/Jet.swift             Swift: the single source file, for copying by hand
    dist/release/JetBytecode.swift     Swift: the optional compiler to micro-jet bytecode (next to Jet.swift)
    dist/packages/dart/                the pub.dev package (publish with `dart pub publish` from here)
    dist/release/jet.dart              Dart: the single library, for copying by hand
    dist/release/jet-dart-<v>.tar.gz   Dart and Flutter: the pub.dev package, as `dart pub publish` uploads it

Building the Python package needs `pip install build`, the NuGet package the .NET SDK (8+),
the crate cargo, the Maven package Gradle with a JDK (17+), and the Dart package the Dart SDK.

Each package is its folder under packages/ plus the generated runtime. The Swift package is the
repository itself (Package.swift), so there is nothing to build: this only checks that the
generated files committed in packages/swift/Sources are up to date.
"""
from __future__ import annotations

import gzip
import hashlib
import io
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIST = ROOT / "dist"


def copy_tree(src: Path, dst: Path, skip: set[str] = frozenset()) -> None:
    for path in sorted(src.rglob("*")):
        rel = path.relative_to(src)
        if rel.parts[0] in skip or path.is_dir():
            continue
        (dst / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, dst / rel)


def add_license(dst: Path) -> None:
    for name in ("LICENSE", "LICENSE.md", "LICENSE.txt"):
        if (ROOT / name).exists():
            shutil.copy2(ROOT / name, dst / name)


def tarball(folder: Path, out: Path) -> None:
    """A reproducible .tar.gz of folder, with folder's name as the top directory."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w", format=tarfile.PAX_FORMAT) as tar:
        for path in [folder, *sorted(folder.rglob("*"))]:
            info = tar.gettarinfo(path, arcname=str(path.relative_to(folder.parent)))
            info.mtime = 0
            info.uid = info.gid = 0
            info.uname = info.gname = ""
            info.mode = 0o755 if path.is_dir() else 0o644
            if path.is_file():
                with path.open("rb") as f:
                    tar.addfile(info, f)
            else:
                tar.addfile(info)
    with out.open("wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0, filename="") as gz:
        gz.write(buf.getvalue())


def dart_package(version: str) -> bool:
    """Dart: pub.dev package (the generated jet.dart becomes lib/jet_lang_runtime.dart)."""
    dart, release = DIST / "packages" / "dart", DIST / "release"
    if f"\nversion: {version} " not in (ROOT / "packages" / "dart" / "pubspec.yaml").read_text():
        print(f"error: packages/dart/pubspec.yaml must have version: {version} (version.txt); "
              "release-please keeps them in step", file=sys.stderr)
        return False
    if shutil.which("dart") is None:
        print("error: building the pub.dev package needs the Dart SDK (https://dart.dev/get-dart)", file=sys.stderr)
        return False
    shutil.rmtree(dart, ignore_errors=True)
    copy_tree(ROOT / "packages" / "dart", dart, skip={".dart_tool"})
    (dart / "lib").mkdir(parents=True)
    shutil.copy2(DIST / "dart" / "jet.dart", dart / "lib" / "jet_lang_runtime.dart")
    shutil.copy2(ROOT / "CHANGELOG.md", dart / "CHANGELOG.md")
    add_license(dart)
    # pub leaves out files that git ignores, and this repository ignores dist/. In one of its own, none are.
    subprocess.run(["git", "init", "--quiet", str(dart)], check=True)
    # pub.dev takes points off for a package that isn't formatted, in the style of the oldest Dart it supports.
    subprocess.run(["dart", "format", "--language-version=3.0", "--output=write", str(dart / "lib"), str(dart / "example")], check=True, stdout=subprocess.DEVNULL)
    release.mkdir(parents=True, exist_ok=True)
    shutil.copy2(DIST / "dart" / "jet.dart", release / "jet.dart")
    # Also checks the package as publishing would, and fails on a warning. Not named jet_lang_runtime-<v>.tar.gz
    # as on pub.dev: that is the name of the PyPI package's sdist.
    p = subprocess.run(["dart", "pub", "publish", "--to-archive", str(release / f"jet-dart-{version}.tar.gz")],
                       cwd=dart, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if p.returncode:
        print(p.stdout, file=sys.stderr)
    return p.returncode == 0


def main(only: list[str]) -> int:
    version = (ROOT / "version.txt").read_text().strip()
    if only == ["dart"]:
        subprocess.run([sys.executable, str(ROOT / "generator" / "generate.py"), "dart"], check=True)
        return 0 if dart_package(version) else 1
    if only:
        print("usage: python3 generator/package.py [dart]", file=sys.stderr)
        return 2
    subprocess.run([sys.executable, str(ROOT / "generator" / "generate.py")], check=True)

    packages = DIST / "packages"
    release = DIST / "release"
    shutil.rmtree(packages, ignore_errors=True)
    shutil.rmtree(release, ignore_errors=True)
    release.mkdir(parents=True)

    # JavaScript: npm package
    js = packages / "js"
    copy_tree(ROOT / "packages" / "js", js, skip={"example"})
    shutil.copy2(DIST / "js" / "jet.js", js / "jet.js")
    shutil.copy2(DIST / "js" / "bytecode.js", js / "bytecode.js")
    add_license(js)
    shutil.copy2(DIST / "js" / "jet.js", release / "jet.js")
    shutil.copy2(DIST / "js" / "bytecode.js", release / "bytecode.js")
    subprocess.run(["npm", "pack", "--silent", "--pack-destination", str(release)], cwd=js, check=True,
                   stdout=subprocess.DEVNULL)

    # C++: CMake package
    cpp = packages / "cpp" / f"jet-cpp-{version}"
    copy_tree(ROOT / "packages" / "cpp", cpp, skip={"example"})
    (cpp / "include" / "jet").mkdir(parents=True)
    for header in ("jet.hpp", "bytecode.hpp"):
        shutil.copy2(DIST / "cpp" / "include" / "jet" / header, cpp / "include" / "jet" / header)
    add_license(cpp)
    tarball(cpp, release / f"jet-cpp-{version}.tar.gz")
    shutil.copy2(DIST / "cpp" / "include" / "jet" / "jet.hpp", release / "jet.hpp")
    shutil.copy2(DIST / "cpp" / "include" / "jet" / "bytecode.hpp", release / "bytecode.hpp")

    # C++: vcpkg port, pinned to the tarball above by its SHA512
    port_src = ROOT / "packages" / "vcpkg" / "jet-lang"
    if f'"version-semver": "{version}"' not in (port_src / "vcpkg.json").read_text():
        print(f"error: packages/vcpkg/jet-lang/vcpkg.json must have \"version-semver\": \"{version}\" "
              "(version.txt); release-please keeps them in step", file=sys.stderr)
        return 1
    port = packages / "vcpkg" / "jet-lang"
    copy_tree(port_src, port)
    sha512 = hashlib.sha512((release / f"jet-cpp-{version}.tar.gz").read_bytes()).hexdigest()
    portfile = port / "portfile.cmake"
    portfile.write_text(portfile.read_text().replace("@JET_CPP_SHA512@", sha512))
    tarball(port, release / f"jet-vcpkg-port-{version}.tar.gz")

    # micro-jet: CMake package (a C library) with the C++ wrapper next to the header
    micro = packages / "c-micro" / f"jet-micro-{version}"
    copy_tree(ROOT / "packages" / "c-micro", micro, skip={"example"})
    (micro / "include" / "microjet").mkdir(parents=True)
    for header in (DIST / "c-micro" / "microjet.h", ROOT / "langs" / "c-micro" / "microjet.hpp"):
        shutil.copy2(header, micro / "include" / "microjet" / header.name)
        shutil.copy2(header, release / header.name)
    add_license(micro)
    tarball(micro, release / f"jet-micro-{version}.tar.gz")

    # Python: PyPI package (the module becomes jet_lang_runtime/__init__.py, next to py.typed)
    py = packages / "python"
    pyproject = (ROOT / "packages" / "python" / "pyproject.toml").read_text()
    if f'\nversion = "{version}"\n' not in pyproject:
        print(f"error: packages/python/pyproject.toml must have version = \"{version}\" (version.txt); "
              "release-please keeps them in step", file=sys.stderr)
        return 1
    copy_tree(ROOT / "packages" / "python", py, skip={"example"})
    shutil.copy2(DIST / "python" / "jet_lang_runtime.py", py / "jet_lang_runtime" / "__init__.py")
    shutil.copy2(DIST / "python" / "jet_bytecode.py", py / "jet_lang_runtime" / "bytecode.py")
    add_license(py)
    shutil.copy2(DIST / "python" / "jet_lang_runtime.py", release / "jet_lang_runtime.py")
    shutil.copy2(DIST / "python" / "jet_bytecode.py", release / "jet_bytecode.py")
    try:
        import build  # noqa: F401
    except ImportError:
        print("error: building the Python package needs the 'build' module: pip install build", file=sys.stderr)
        return 1
    subprocess.run([sys.executable, "-m", "build", "--outdir", str(release), str(py)], check=True,
                   stdout=subprocess.DEVNULL)

    # .NET: NuGet package (the project file next to the generated Jet.cs)
    cs = packages / "csharp"
    csproj = (ROOT / "packages" / "csharp" / "JetLang.Runtime.csproj").read_text()
    if f"<Version>{version}</Version>" not in csproj:
        print(f"error: packages/csharp/JetLang.Runtime.csproj must have <Version>{version}</Version> (version.txt); "
              "release-please keeps them in step", file=sys.stderr)
        return 1
    copy_tree(ROOT / "packages" / "csharp", cs, skip={"example", "bin", "obj"})
    for source in ("Jet.cs", "JetBytecode.cs"):
        shutil.copy2(DIST / "csharp" / source, cs / source)
    add_license(cs)
    shutil.copy2(DIST / "csharp" / "Jet.cs", release / "Jet.cs")
    shutil.copy2(DIST / "csharp" / "JetBytecode.cs", release / "JetBytecode.cs")
    if shutil.which("dotnet") is None:
        print("error: building the NuGet package needs the .NET SDK (dotnet)", file=sys.stderr)
        return 1
    subprocess.run(["dotnet", "pack", str(cs), "--configuration", "Release", "--output", str(release),
                    "--nologo", "--verbosity", "quiet"], check=True)

    # Rust: crate (the generated jet.rs becomes src/lib.rs)
    rs = packages / "rust"
    cargo_toml = (ROOT / "packages" / "rust" / "Cargo.toml").read_text()
    if f'\nversion = "{version}"\n' not in cargo_toml:
        print(f"error: packages/rust/Cargo.toml must have version = \"{version}\" (version.txt); "
              "release-please keeps them in step", file=sys.stderr)
        return 1
    copy_tree(ROOT / "packages" / "rust", rs, skip={"example", "target"})
    (rs / "src").mkdir(parents=True)
    shutil.copy2(DIST / "rust" / "jet.rs", rs / "src" / "lib.rs")
    add_license(rs)
    shutil.copy2(DIST / "rust" / "jet.rs", release / "jet.rs")
    if shutil.which("cargo") is None:
        print("error: building the crate needs cargo (https://rustup.rs)", file=sys.stderr)
        return 1
    # --allow-dirty: the crate is assembled outside git; packaging still builds it to verify.
    subprocess.run(["cargo", "package", "--quiet", "--allow-dirty", "--manifest-path", str(rs / "Cargo.toml"),
                    "--target-dir", str(ROOT / "build" / "rust-package")], check=True)
    shutil.copy2(ROOT / "build" / "rust-package" / "package" / f"jet-lang-runtime-{version}.crate", release)

    # Kotlin: Maven package (the generated files become src/)
    kt = packages / "kotlin"
    build_file = (ROOT / "packages" / "kotlin" / "build.gradle.kts").read_text()
    if f'\nversion = "{version}"' not in build_file:
        print(f"error: packages/kotlin/build.gradle.kts must have version = \"{version}\" (version.txt); "
              "release-please keeps them in step", file=sys.stderr)
        return 1
    copy_tree(ROOT / "packages" / "kotlin", kt, skip={"example", "build", ".gradle"})
    (kt / "src").mkdir(parents=True)
    for source in ("Jet.kt", "JetBytecode.kt"):
        shutil.copy2(DIST / "kotlin" / source, kt / "src" / source)
        shutil.copy2(DIST / "kotlin" / source, release / source)
    add_license(kt)
    if shutil.which("gradle") is None:
        print("error: building the Maven package needs Gradle (https://gradle.org) and a JDK", file=sys.stderr)
        return 1
    subprocess.run(["gradle", "--project-dir", str(kt), "--quiet", "build", "publish"], check=True)
    for suffix in ("", "-sources"):
        shutil.copy2(kt / "build" / "libs" / f"jet-lang-runtime-{version}{suffix}.jar", release)

    # Swift: installed from the repository's tag, so the committed files must be the generated ones
    for source in ("Jet.swift", "JetBytecode.swift"):
        generated = DIST / "swift" / source
        if generated.read_bytes() != (ROOT / "packages" / "swift" / "Sources" / "Jet" / source).read_bytes():
            print(f"error: packages/swift/Sources/Jet/{source} is out of date: run npm run generate:swift", file=sys.stderr)
            return 1
        shutil.copy2(generated, release / source)

    if not dart_package(version):
        return 1

    for path in sorted(release.iterdir()):
        print(f"wrote {path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
