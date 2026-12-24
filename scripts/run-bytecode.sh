#!/usr/bin/env bash
# Runs the conformance suite in micro-jet from bytecode another runtime wrote:
#
#   scripts/run-bytecode.sh DIR              e.g. after node conformance/run-js.mjs --write-bytecode DIR
#   scripts/run-bytecode.sh DIR --verify     with the verifier, which must accept all of it
#
# Under AddressSanitizer and UndefinedBehaviorSanitizer. A runtime that writes the same bytes as
# JavaScript doesn't need this: comparing the two directories is enough.
set -euo pipefail
cd "$(dirname "$0")/.."

dir=${1:?usage: scripts/run-bytecode.sh DIR [--verify]}
build=build/run-bytecode flags=
if [ "${2:-}" = --verify ]; then
  build=$build-verify flags=-DMICROJET_VERIFY=1
fi
python3 generator/generate.py c-micro
cmake -S conformance/c-micro -B "$build" -DJET_SANITIZE=ON -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags"
cmake --build "$build" --target run-c-micro
"$build/run-c-micro" conformance/cases --bytecode-dir "$dir"
