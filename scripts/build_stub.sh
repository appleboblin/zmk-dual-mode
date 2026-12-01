#!/usr/bin/env bash
# Build the dual-mode boot stub for one board (PLAN 3.6, 6.6, 6.11).
# Usage: scripts/build_stub.sh <arm-zephyr-eabi bin prefix> <zmk-dual-mode root> <out dir> <board or app start>
# <board or app start>: a board in scripts/boards.txt (e.g. nice_nano), or the
# board's app start address (e.g. 0x26000): where its bootloader starts the
# firmware, the start of code_partition in its devicetree.
set -euo pipefail
bin="$1"; root="$2"; out="$3"; board="$4"
layout="$root/include/dual_mode/layout.h"
if [[ $board == 0x* ]]; then
  start=$board
else
  start=$(awk -v b="$board" '$1 == b { print $2 }' "$root/scripts/boards.txt")
  [[ -n $start ]] || { echo "board '$board' isn't in scripts/boards.txt: pass its app start (e.g. 0x26000) instead" >&2; exit 1; }
fi
end=$(sed -n 's/^#define DM_STUB_END //p' "$layout")
if (( start % 0x1000 != 0 || start < 0x1000 || start > end - 0x1000 )); then
  echo "app start $start: must be a multiple of 0x1000 below $end - 0x1000" >&2; exit 1
fi
mkdir -p "$out"
"$bin-gcc" -E -P -x c -include "$layout" -DDM_STUB_BASE="$start" "$root/stub/stub.ld" -o "$out/stub.ld"
"$bin-gcc" -mcpu=cortex-m4 -mthumb -Os -std=c11 -Wall -Wextra -Werror \
  -ffreestanding -nostdlib -ffunction-sections -fdata-sections \
  -include "$layout" -DDM_STUB_BASE="$start" -I "$root/include" -I "$root/stub" \
  -T "$out/stub.ld" -Wl,--gc-sections \
  "$root/stub/stub.c" "$root/stub/crc32.c" "$root/src/mode_record.c" \
  -o "$out/stub.elf"
"$bin-objcopy" -O ihex "$out/stub.elf" "$out/stub.hex"
"$bin-objdump" -d "$out/stub.elf" > "$out/stub.lst"
size=$("$bin-size" -A "$out/stub.elf" | awk '$1==".text"{print $2}')
max=$(( end - start - 32 ))
if (( size > max )); then echo "stub too big: $size B > $max B" >&2; exit 1; fi
echo "stub ($board, at $start): $size B of $max B (last 32 B: manifest)"
