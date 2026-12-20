#!/usr/bin/env bash
# Prints how much flash micro-jet's own code takes on a few microcontrollers: scripts/micro-size.sh
#
# Compiles dist/c-micro/microjet.h at -Os with clang for each target, with and without
# MICROJET_ERROR_STRINGS, and prints a Markdown table (CI adds it to the job summary). Needs only
# clang: scripts/micro-size/ holds declarations of the few C library functions micro-jet calls, so
# no cross C library is needed. Nothing is linked, so the C library's own code (snprintf, strtod,
# pow, ...) is not counted; most firmware links those already. micro-jet has no static data, so
# the RAM it uses is the buffers the app passes in.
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

echo "| Target | Flash | Flash without error strings | Static RAM |"
echo "|---|---|---|---|"
for entry in "${targets[@]}"; do
  name=${entry%%|*}
  # shellcheck disable=SC2206
  flags=(${entry#*|})
  sizes=()
  for strings in 1 0; do
    "$cc" "${flags[@]}" -Os -ffunction-sections -fdata-sections -ffreestanding -nostdlibinc \
      -isystem scripts/micro-size -isystem "$("$cc" -print-resource-dir)/include" -std=c99 \
      -Wall -Werror -DMICROJET_IMPLEMENTATION -DMICROJET_ERROR_STRINGS=$strings \
      -x c -c dist/c-micro/microjet.h -o "$tmp/microjet.o"
    # Berkeley format: text (code and read-only data), data, bss.
    read -r text data bss _ < <(size "$tmp/microjet.o" | tail -1)
    sizes+=("$text" "$((data + bss))")
  done
  echo "| $name | $(kb "${sizes[0]}") | $(kb "${sizes[2]}") | ${sizes[1]} bytes |"
done
