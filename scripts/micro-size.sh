#!/usr/bin/env bash
# Prints how much flash micro-jet's own code takes on a few microcontrollers: scripts/micro-size.sh
#
# Compiles dist/c-micro/microjet.h at -Os with clang for each target and each preset (and the
# minimal one without MICROJET_ERROR_STRINGS), once for each way of loading rules (JSON, bytecode
# only, both), and prints Markdown tables (CI adds it to the job
# summary). Needs only clang: scripts/micro-size/ holds declarations of the few C library
# functions micro-jet calls, so no cross C library is needed. Nothing is linked, so the C
# library's own code (snprintf, strtod, pow, ...) is not counted; most firmware links those
# already. micro-jet has no static data, so the RAM it uses is the buffers the app passes in.
#
# Then the worst-case call stack of the main calls on each target (the full preset): micro-jet
# doesn't recurse, so scripts/micro-stack.py adds up the deepest chain of frames from
# -fstack-usage. The C library functions it calls (snprintf, strtod) are not counted.
set -euo pipefail
cd "$(dirname "$0")/.."

cc=${CC:-clang}
python3 generator/generate.py c-micro >/dev/null
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

targets=(
  "Cortex-M0+|--target=thumbv6m-none-eabi -mcpu=cortex-m0plus"
  "Cortex-M4F|--target=thumbv7em-none-eabi -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16"
  "RISC-V rv32imc (ESP32-C3)|--target=riscv32-unknown-elf -march=rv32imc -mabi=ilp32"
)

kb() { awk -v b="$1" 'BEGIN { printf "%.1f KB", b / 1024 }'; }

presets=(
  "Full|-DMICROJET_PRESET=MICROJET_PRESET_FULL"
  "Numeric|-DMICROJET_PRESET=MICROJET_PRESET_NUMERIC"
  "Minimal|-DMICROJET_PRESET=MICROJET_PRESET_MINIMAL"
  "Minimal without error strings|-DMICROJET_PRESET=MICROJET_PRESET_MINIMAL -DMICROJET_ERROR_STRINGS=0"
)

# One table per way of loading rules: $1 is its heading, $2 the defines that pick it.
table() {
  echo "$1"
  echo
  local header="| Target |" rule="|---|"
  for preset in "${presets[@]}"; do header="$header ${preset%%|*} |"; rule="$rule---:|"; done
  echo "$header Static RAM |"
  echo "$rule---:|"
  for entry in "${targets[@]}"; do
    name=${entry%%|*}
    # shellcheck disable=SC2206
    flags=(${entry#*|})
    row="| $name |"
    ram=0
    for preset in "${presets[@]}"; do
      # shellcheck disable=SC2206
      defines=(${preset#*|} $2)
      "$cc" "${flags[@]}" "${defines[@]}" -Os -ffunction-sections -fdata-sections -ffreestanding -nostdlibinc \
        -isystem scripts/micro-size -isystem "$("$cc" -print-resource-dir)/include" -std=c99 \
        -Wall -Werror -DMICROJET_IMPLEMENTATION -x c -c dist/c-micro/microjet.h -o "$tmp/microjet.o"
      # Berkeley format: text (code and read-only data), data, bss.
      read -r text data bss _ < <(size "$tmp/microjet.o" | tail -1)
      row="$row $(kb "$text") |"
      ram=$((data + bss > ram ? data + bss : ram))
    done
    echo "$row $ram bytes |"
  done
  echo
}

table "**Loads JSON rules** (\`MICROJET_BYTECODE=0\`)" "-DMICROJET_LOAD_JSON=1 -DMICROJET_BYTECODE=0"
table "**Loads bytecode only** (\`MICROJET_LOAD_JSON=0\`)" "-DMICROJET_LOAD_JSON=0 -DMICROJET_BYTECODE=1"
table "**Loads both**" "-DMICROJET_LOAD_JSON=1 -DMICROJET_BYTECODE=1"

echo "| Worst-case stack (full preset) | load JSON | load bytecode | set inputs (JSON) | evaluate | get outputs (JSON) |"
echo "|---|---|---|---|---|---|"
for entry in "${targets[@]}"; do
  name=${entry%%|*}
  # shellcheck disable=SC2206
  flags=(${entry#*|})
  "$cc" "${flags[@]}" -Os -ffunction-sections -fdata-sections -ffreestanding -nostdlibinc -fstack-usage \
    -isystem scripts/micro-size -isystem "$("$cc" -print-resource-dir)/include" -std=c99 \
    -Wall -Werror -DMICROJET_IMPLEMENTATION -x c -c dist/c-micro/microjet.h -o "$tmp/stack.o"
  row="| $name |"
  while IFS=$'\t' read -r _ bytes _; do row="$row $bytes bytes |"; done < <(python3 scripts/micro-stack.py "$tmp/stack.o" "$tmp/stack.su" \
    microjet_load_json microjet_load_bytecode microjet_set_inputs_json microjet_eval microjet_get_outputs_json)
  echo "$row"
done
