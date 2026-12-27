#!/usr/bin/env bash
# Fuzzes one runtime for a while: scripts/fuzz.sh <cpp|c-micro|c-micro-bytecode|js|python|csharp|rust|kotlin|swift|dart> [seconds, default 60]
#        several at the same time: scripts/fuzz.sh "cpp c-micro" 60
#        every runtime with the same rules, comparing their answers: scripts/fuzz.sh compare 60
#
# Generates the runtime, writes the seeds and dictionary (fuzz/make-seeds.py), builds the
# harness in fuzz/<lang>/ and runs it under libFuzzer. Every seed, including fuzz/regressions/,
# runs first, so an old bug that comes back fails straight away.
#
# The corpus the fuzzer grows is kept in build/fuzz/corpus-<lang> (CI caches it between runs).
# An input that breaks the contract is saved as build/fuzz/crashes/<lang>-crash-<sha1> and the
# script exits non-zero. See fuzz/README.md for what each runtime needs installed.
set -euo pipefail
cd "$(dirname "$0")/.."

lang=${1:?usage: scripts/fuzz.sh <cpp|c-micro|c-micro-bytecode|js|python|csharp|rust|kotlin|swift|dart|compare> [seconds]}
seconds=${2:-60}
out=build/fuzz
corpus=$out/corpus-$lang

# JET_FUZZ_PREPARED is set by the loop below: these files are shared, so they are only written once.
if [ -z "${JET_FUZZ_PREPARED:-}" ]; then
  runtimes=()
  for l in $lang; do
    case "$l" in
      c-micro) runtimes+=(c-micro cpp) ;;  # checked against the C++ runtime
      c-micro-bytecode) runtimes+=(c-micro) ;;
      compare) runtimes+=(cpp c-micro js python csharp rust kotlin swift dart) ;;
      *) runtimes+=("$l") ;;
    esac
  done
  python3 generator/generate.py "${runtimes[@]}" >/dev/null
  python3 fuzz/make-seeds.py "$out"
fi

# Several runtimes: one fuzzer each, with its name in front of every line it prints
# (scripts/fuzz-totals.py reads them).
if [[ $lang == *" "* ]]; then
  pids=() failed=0
  for l in $lang; do
    JET_FUZZ_PREPARED=1 scripts/fuzz.sh "$l" "$seconds" 2>&1 | sed -u "s/^/[$l] /" &
    pids+=($!)
  done
  for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
  exit "$failed"
fi
mkdir -p "$corpus" "$out/crashes"

# Flags every libFuzzer-based driver understands.
flags=(-dict="$out/jet.dict" -max_total_time="$seconds" -max_len=4096 -timeout=10
       -rss_limit_mb=2048 -print_final_stats=1 -artifact_prefix="$out/crashes/$lang-")

case "$lang" in
  cpp)
    CXX=${CXX:-clang++} cmake -S fuzz/cpp -B build/fuzz-cpp >/dev/null
    cmake --build build/fuzz-cpp
    build/fuzz-cpp/fuzz-cpp "${flags[@]}" "$corpus" "$out/seeds"
    ;;
  c-micro)
    CC=${CC:-clang} CXX=${CXX:-clang++} cmake -S fuzz/c-micro -B build/fuzz-c-micro >/dev/null
    cmake --build build/fuzz-c-micro
    build/fuzz-c-micro/fuzz-c-micro "${flags[@]}" "$corpus" "$out/seeds"
    ;;
  c-micro-bytecode)
    # Starts from the shared seeds as rules, plus each one compiled to bytecode.
    CC=${CC:-clang} CXX=${CXX:-clang++} cmake -S fuzz/c-micro-bytecode -B build/fuzz-c-micro-bytecode >/dev/null
    cmake --build build/fuzz-c-micro-bytecode
    build/fuzz-c-micro-bytecode/make-bytecode-seeds "$out/seeds" "$out/seeds-bytecode"
    build/fuzz-c-micro-bytecode/fuzz-c-micro-bytecode "${flags[@]}" "$corpus" "$out/seeds" "$out/seeds-bytecode"
    ;;
  js)
    npm --prefix fuzz/js install --no-save --no-package-lock --silent
    fuzz/js/node_modules/.bin/jazzer fuzz/js/fuzz.js "$corpus" "$out/seeds" \
      --includes jet.js --sync -- "${flags[@]}"
    ;;
  python)
    python3 fuzz/python/fuzz.py "${flags[@]}" "$corpus" "$out/seeds"
    ;;
  csharp)
    # SharpFuzz instruments the runtime assembly; libfuzzer-dotnet drives it. libfuzzer-dotnet is
    # one small C++ file, built here from a pinned commit rather than downloaded as a binary.
    tools=build/tools
    if [ ! -x "$tools/sharpfuzz" ]; then
      dotnet tool install --tool-path "$tools" SharpFuzz.CommandLine --version 2.3.0
    fi
    if [ ! -x "$tools/libfuzzer-dotnet" ]; then
      rev=bd39d4e88d715ab460a929943645be2a186cde52
      curl -fsSL -o "$tools/libfuzzer-dotnet.cc" \
        "https://raw.githubusercontent.com/Metalnem/libfuzzer-dotnet/$rev/libfuzzer-dotnet.cc"
      ${CXX:-clang++} -fsanitize=fuzzer -O1 "$tools/libfuzzer-dotnet.cc" -o "$tools/libfuzzer-dotnet"
    fi
    rm -rf build/fuzz-csharp  # SharpFuzz instruments in place, so start from a fresh build
    dotnet build --nologo -v quiet -c Release -o build/fuzz-csharp fuzz/csharp
    "$tools/sharpfuzz" build/fuzz-csharp/JetLang.Runtime.dll
    "$tools/libfuzzer-dotnet" --target_path=build/fuzz-csharp/Fuzz "${flags[@]}" "$corpus" "$out/seeds"
    ;;
  rust)
    # Needs a nightly toolchain and `cargo install cargo-fuzz`. Builds with ASan and overflow checks.
    cargo +nightly fuzz run --fuzz-dir fuzz/rust jet "$corpus" "$out/seeds" -- "${flags[@]}"
    ;;
  kotlin)
    # Jazzer instruments the runtime as it loads and brings its own libFuzzer. Its bug detectors
    # (SQL injection, deserialization, ...) look for things the runtime has no code for.
    gradle -p fuzz/kotlin --quiet install
    java -cp "build/fuzz-kotlin/lib/*" com.code_intelligence.jazzer.Jazzer --target_class=Fuzz \
      --instrumentation_includes='io.github.hansbinderup.jet.**' --reproducer_path="$out/crashes" \
      "${flags[@]}" "$corpus" "$out/seeds"
    ;;
  swift)
    # The Swift toolchain for Linux brings its own libFuzzer; Xcode's doesn't.
    mkdir -p build/fuzz-swift
    swiftc -O -parse-as-library -sanitize=fuzzer,address -module-name JetFuzz dist/swift/*.swift fuzz/swift/fuzz.swift \
      -o build/fuzz-swift/fuzz-swift
    build/fuzz-swift/fuzz-swift "${flags[@]}" "$corpus" "$out/seeds"
    ;;
  dart)
    # libFuzzer can't drive Dart code: the harness mutates the seeds itself and grows no corpus.
    mkdir -p build/fuzz-dart
    dart compile exe --verbosity=error -o build/fuzz-dart/fuzz-dart fuzz/dart/fuzz.dart
    build/fuzz-dart/fuzz-dart --seconds "$seconds" --dict "$out/jet.dict" --crashes "$out/crashes" "$out/seeds"
    ;;
  compare)
    # No libFuzzer here: it makes valid rules itself, and needs every runtime's toolchain.
    python3 fuzz/compare/compare.py --seconds "$seconds" --seeds "$out/seeds" --crashes "$out/crashes"
    ;;
  *)
    echo "unknown runtime '$lang'" >&2
    exit 2
    ;;
esac
