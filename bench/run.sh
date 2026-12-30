#!/usr/bin/env bash
# Runs the benchmarks of every runtime and writes one result file per runtime.
# Usage: bench/run.sh [dist dir] [results dir] [filter]
#   dist dir     generated runtimes to measure (default: dist, made by generator/generate.py)
#   results dir  where cpp.json, js.json, ... go (default: build/bench)
#   filter       only cases whose file name contains it
# RUNTIMES="cpp js" limits the runtimes; one whose tools aren't installed is skipped.
# Then: python3 bench/report.py show build/bench
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
dist=$(cd "${1:-$root/dist}" && pwd)
mkdir -p "${2:-$root/build/bench}"
out=$(cd "${2:-$root/build/bench}" && pwd)
filter=${3:-}
cases=$root/bench/cases
tag=$(echo "$dist" | cksum | cut -d' ' -f1)  # separate builds per dist dir

have() {
  if command -v "$1" >/dev/null; then return 0; fi
  echo "skipping $2: $1 not found" >&2
  return 1
}

for runtime in ${RUNTIMES:-cpp js python rust csharp kotlin swift dart micro}; do
  echo "::group::$runtime"
  case $runtime in
    cpp)
      if have cmake C++; then
        build=$root/build/bench-cpp-$tag
        cmake -S "$root/bench/cpp" -B "$build" -DCMAKE_BUILD_TYPE=Release -DJET_INCLUDE_DIR="$dist/cpp/include" >/dev/null
        cmake --build "$build" -j >/dev/null
        "$build/bench-cpp" --benchmark_repetitions=5 --benchmark_report_aggregates_only=true \
          --benchmark_out="$out/cpp.json" --benchmark_out_format=json "$cases" $filter
      fi ;;
    js)
      if have node JavaScript; then
        npm --prefix "$root/bench/js" ci --no-audit --no-fund --silent
        node --expose-gc "$root/bench/js/bench.mjs" --runtime "$dist/js/jet.js" --json "$out/js.json" $filter
      fi ;;
    python)
      if have python3 Python; then
        module=$dist/python/jet_lang_runtime.py
        [ -f "$module" ] || module=$dist/python/jet_runtime.py  # its name up to 0.8, for comparing with an older version
        python3 "$root/bench/python/bench.py" --runtime "$module" --json "$out/python.json" $filter
      fi ;;
    rust)
      if have cargo Rust; then
        # bench/rust/Cargo.toml builds build/bench-rust/jet.rs, so copy the runtime to measure there.
        mkdir -p "$root/build/bench-rust"
        cp "$dist/rust/jet.rs" "$root/build/bench-rust/jet.rs"
        cargo run --quiet --release --manifest-path "$root/bench/rust/Cargo.toml" --target-dir "$root/build/bench-rust/target-$tag" \
          -- "$cases" --json "$out/rust.json" $filter
      fi ;;
    csharp)
      if have dotnet C#; then
        build=$root/build/bench-csharp-$tag
        dotnet build -c Release --nologo -v quiet "$root/bench/csharp" -p:JetRuntime="$dist/csharp/Jet.cs" -o "$build" >/dev/null
        dotnet "$build/Bench.dll" "$cases" --json "$out/csharp.json" $filter
      fi ;;
    kotlin)
      if have gradle Kotlin; then
        build=$root/build/bench-kotlin-$tag
        gradle -p "$root/bench/kotlin" --quiet install -PjetRuntime="$dist/kotlin/Jet.kt" -PbuildTo="$build"
        java -cp "$build/lib/*" BenchKt "$cases" --json "$out/kotlin.json" $filter
      fi ;;
    swift)
      if have swiftc Swift; then
        build=$root/build/bench-swift-$tag
        mkdir -p "$build"
        swiftc -O -wmo "$dist/swift/Jet.swift" "$root/bench/swift/main.swift" -o "$build/bench-swift"
        "$build/bench-swift" "$cases" --json "$out/swift.json" $filter
      fi ;;
    dart)
      if have dart Dart; then
        build=$root/build/bench-dart-$tag
        mkdir -p "$build"
        cp "$dist/dart/jet.dart" "$root/bench/dart/bench.dart" "$build"
        dart compile exe --verbosity=error -o "$build/bench-dart" "$build/bench.dart"
        "$build/bench-dart" "$cases" --json "$out/dart.json" $filter
      fi ;;
    micro)
      if have cmake micro-jet; then
        build=$root/build/bench-micro-$tag
        cmake -S "$root/bench/micro" -B "$build" -DCMAKE_BUILD_TYPE=Release -DMICROJET_INCLUDE_DIR="$dist/c-micro" >/dev/null
        cmake --build "$build" -j >/dev/null
        "$build/bench-micro" "$cases" --json "$out/micro.json" $filter
      fi ;;
    *) echo "unknown runtime $runtime" >&2; exit 2 ;;
  esac
  echo "::endgroup::"
done
