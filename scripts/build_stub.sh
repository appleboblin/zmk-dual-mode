#!/usr/bin/env bash
# Build the dual-mode boot stub for one board (PLAN 3.6, 6.6).
# Usage: scripts/build_stub.sh <arm-zephyr-eabi bin prefix> <zmk-dual-mode root> <out dir> <board>
# <board> names include/dual_mode/layouts/<board>.h, e.g. nice_nano.
set -euo pipefail
bin="$1"; root="$2"; out="$3"; board="$4"
layout="$root/include/dual_mode/layouts/$board.h"
[[ -f $layout ]] || { echo "no dual-mode layout for board '$board': $layout" >&2; exit 1; }
mkdir -p "$out"
"$bin-gcc" -E -P -x c -include "$layout" "$root/stub/stub.ld" -o "$out/stub.ld"
"$bin-gcc" -mcpu=cortex-m4 -mthumb -Os -std=c11 -Wall -Wextra -Werror \
  -ffreestanding -nostdlib -ffunction-sections -fdata-sections \
  -include "$layout" -I "$root/include" -I "$root/stub" \
  -T "$out/stub.ld" -Wl,--gc-sections \
  "$root/stub/stub.c" "$root/stub/crc32.c" "$root/src/mode_record.c" \
  -o "$out/stub.elf"
"$bin-objcopy" -O ihex "$out/stub.elf" "$out/stub.hex"
"$bin-objdump" -d "$out/stub.elf" > "$out/stub.lst"
size=$("$bin-size" -A "$out/stub.elf" | awk '$1==".text"{print $2}')
max=$(( $(sed -n 's/^#define DM_STUB_SIZE //p' "$layout") - 32 ))
if (( size > max )); then echo "stub too big: $size B > $max B" >&2; exit 1; fi
echo "stub ($board): $size B of $max B (last 32 B: manifest)"
