#!/usr/bin/env bash
# Runs the conformance cases from many threads at once: scripts/test-threads.sh [runtime]...
#
#   scripts/test-threads.sh                      # cpp c-micro rust swift python csharp kotlin
#   THREADS=200 SECONDS_PER_RUNTIME=60 scripts/test-threads.sh cpp rust
#
# C++, micro-jet, Rust and Swift run under ThreadSanitizer, which reports a data race even when it
# did no harm in that run. The other languages have no such tool: there a race has to give a wrong
# result to be found. Set PYTHON to a free-threaded build (python3.14t) to test without the GIL.
# JavaScript and Dart aren't here: their workers and isolates share no memory, so no programs.
#
# Rust needs its nightly toolchain with rust-src. What the threads do: conformance/README.md, "Threads".
set -euo pipefail
cd "$(dirname "$0")/.."

seconds=${SECONDS_PER_RUNTIME:-10}
python=${PYTHON:-python3}
export TSAN_OPTIONS="halt_on_error=1 second_deadlock_stack=1 ${TSAN_OPTIONS:-}"

run() {  # threads command...
  local threads=${THREADS:-$1}
  shift
  "$@" --threads "$threads" --seconds "$seconds"
}

[ $# -gt 0 ] || set -- cpp c-micro rust swift python csharp kotlin
for runtime in "$@"; do
  if [ "$runtime" = swift ]; then npm run --silent generate:swift; else python3 generator/generate.py "$runtime"; fi
  case $runtime in
    cpp | c-micro)
      CC=clang CXX=clang++ cmake -S "conformance/$runtime" -B "build/$runtime-tsan" -DJET_TSAN=ON
      target=run
      [ "$runtime" = cpp ] || target=run-c-micro
      cmake --build "build/$runtime-tsan" --target "$target"
      run 64 "build/$runtime-tsan/run-$runtime" conformance/cases
      ;;
    rust)
      # -Zbuild-std: the standard library needs the sanitizer too, or its locks look like races.
      host=$(rustc -vV | sed -n 's/^host: //p')
      RUSTFLAGS=-Zsanitizer=thread cargo +nightly build --quiet --release -Zbuild-std --target "$host" \
        --manifest-path conformance/rust/Cargo.toml --target-dir build/rust-tsan
      run 64 "build/rust-tsan/$host/release/conformance"
      ;;
    swift)
      # Fewer threads: they all count references to the same program, which is slow with the sanitizer.
      swift build -c release --sanitize=thread --package-path conformance/swift --scratch-path build/swift-tsan
      run 32 build/swift-tsan/release/run-swift
      ;;
    python) run 64 "$python" conformance/run-py.py ;;
    csharp) run 64 dotnet run -c Release --project conformance/csharp -- ;;
    kotlin)
      gradle --quiet --project-dir conformance/kotlin installDist
      run 64 build/conformance-kotlin/install/jet-conformance/bin/jet-conformance
      ;;
    *)
      echo "test-threads.sh: no runtime $runtime that shares programs between threads" >&2
      exit 2
      ;;
  esac
done
