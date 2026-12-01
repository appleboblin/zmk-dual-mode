#!/usr/bin/env bash
# Build the dual-mode boot stub (PLAN 3.6). Used by `just build-stub` and CI.
# Usage: scripts/build_stub.sh <arm-zephyr-eabi bin prefix> <zmk-dual-mode root> <out dir>
set -euo pipefail
bin="$1"; root="$2"; out="$3"
mkdir -p "$out"
"$bin-gcc" -mcpu=cortex-m4 -mthumb -Os -std=c11 -Wall -Wextra -Werror \
  -ffreestanding -nostdlib -ffunction-sections -fdata-sections \
  -I "$root/include" -I "$root/stub" \
  -T "$root/stub/stub.ld" -Wl,--gc-sections \
  "$root/stub/stub.c" "$root/stub/crc32.c" "$root/src/mode_record.c" \
  -o "$out/stub.elf"
"$bin-objcopy" -O ihex "$out/stub.elf" "$out/stub.hex"
"$bin-objdump" -d "$out/stub.elf" > "$out/stub.lst"
size=$("$bin-size" -A "$out/stub.elf" | awk '$1==".text"{print $2}')
if (( size > 4064 )); then echo "stub too big: $size B > 4064 B" >&2; exit 1; fi
echo "stub: $size B of 4064 B (last 32 B: manifest)"
