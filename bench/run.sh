#!/usr/bin/env bash
# Runs every runtime's benchmarks and writes one result file per runtime.
# Usage: bench/run.sh [dist dir] [results dir] [filter]
#   dist dir     generated runtimes to measure (default: dist, made by generator/generate.py)
#   results dir  where cpp.json, js.json, ... go (default: build/bench)
# Then: python3 bench/report.py show build/bench
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
dist=$(cd "${1:-$root/dist}" && pwd)
mkdir -p "${2:-$root/build/bench}"
out=$(cd "${2:-$root/build/bench}" && pwd)
filter=${3:-}
build=$root/build/bench-cpp-$(echo "$dist" | cksum | cut -d' ' -f1)

echo "::group::C++"
cmake -S "$root/bench/cpp" -B "$build" -DCMAKE_BUILD_TYPE=Release -DJET_INCLUDE_DIR="$dist/cpp/include" >/dev/null
cmake --build "$build" -j >/dev/null
"$build/bench-cpp" --benchmark_repetitions=5 --benchmark_report_aggregates_only=true \
  --benchmark_out="$out/cpp.json" --benchmark_out_format=json "$root/bench/cases" $filter
echo "::endgroup::"

echo "::group::JavaScript"
npm --prefix "$root/bench/js" ci --no-audit --no-fund --silent
node --expose-gc "$root/bench/js/bench.mjs" --runtime "$dist/js/jet.js" --json "$out/js.json" $filter
echo "::endgroup::"
