#!/usr/bin/env bash
# Tests micro-jet in every configuration CI covers: scripts/test-micro.sh
#
#   * every test with gcc, and with clang under AddressSanitizer and UndefinedBehaviorSanitizer
#   * the shared suite with each feature left out (MICROJET_DOUBLES=0, ...), with the verifier and
#     with the smaller presets: every case that needs a missing feature must load as unsupported
#
# All of them also compile without error strings, with -Werror. The configurations build next to
# each other, one per CPU core; the output of one that fails is printed. JOBS=1 runs one at a time.
set -euo pipefail
cd "$(dirname "$0")/.."

out=build/micro
strict=(-std=c99 -Wall -Wextra -Wpedantic -Wshadow -Werror -c -I dist/c-micro conformance/c-micro/impl.c)

full() {  # cc cxx sanitize
  local dir=$out/$1
  CC=$1 CXX=$2 cmake -S conformance/c-micro -B "$dir" -DJET_SANITIZE="$3"
  cmake --build "$dir"
  ctest --test-dir "$dir" --output-on-failure
  "$1" -DMICROJET_ERROR_STRINGS=0 "${strict[@]}" -o "$dir/impl.o"
}

feature() {  # -DMICROJET_...
  local dir=$out/${1#-D}
  cmake -S conformance/c-micro -B "$dir" -DJET_SANITIZE=ON -DCMAKE_C_FLAGS="$1" -DCMAKE_CXX_FLAGS="$1"
  cmake --build "$dir" --target run-c-micro
  # The API and wrapper tests use every feature, so only the shared suite runs here.
  "$dir/run-c-micro" conformance/cases
  case "$1" in
    *ALLOCATOR=0 | *MINIMAL) ;;
    *) "$dir/run-c-micro" conformance/cases --alloc ;;
  esac
  clang "$1" "${strict[@]}" -o "$dir/impl.o"
  clang "$1" -DMICROJET_ERROR_STRINGS=0 "${strict[@]}" -o "$dir/impl.o"
}

# One configuration, started by the xargs below. It runs in a shell of its own (--run), since bash
# doesn't stop at the first failing command inside an if.
if [ "${1:-}" = --run ]; then
  shift
  set -x
  "$@"
  exit
elif [ "${1:-}" = --one ]; then
  shift
  log=$out/logs/${*// /_}.log
  if scripts/test-micro.sh --run "$@" >"$log" 2>&1; then
    echo "ok      $*"
  else
    printf 'FAILED  %s\n%s\n' "$*" "$(cat "$log")"
    exit 1
  fi
  exit
fi

mkdir -p "$out/logs"
python3 generator/generate.py c-micro --line-directives
xargs -P "${JOBS:-$(getconf _NPROCESSORS_ONLN)}" -L 1 scripts/test-micro.sh --one <<'CONFIGURATIONS'
full gcc g++ OFF
full clang clang++ ON
feature -DMICROJET_DOUBLES=0
feature -DMICROJET_STRINGS=0
feature -DMICROJET_LISTS=0
feature -DMICROJET_DATES=0
feature -DMICROJET_HOST_FUNCTIONS=0
feature -DMICROJET_ALLOCATOR=0
feature -DMICROJET_BYTECODE=0
feature -DMICROJET_VERIFY=1
feature -DMICROJET_PRESET=MICROJET_PRESET_NUMERIC
feature -DMICROJET_PRESET=MICROJET_PRESET_MINIMAL
CONFIGURATIONS
