#!/usr/bin/env python3
"""Print the dual-mode mode page from a flash dump (SPEC §5).

Double-tap reset on the switching part, copy CURRENT.UF2 off the bootloader
drive (reading it changes nothing), then:

    python3 scripts/dump_mode.py CURRENT.UF2

Each mode change appends one slot, so N switches after a flash show N more
used slots. Only slot 0 ever being used would mean the page is erased on
every switch.
"""

import struct
import sys

MODE_BASE, PAGE = 0x28000, 0x1000  # DM_MODE_BASE, DM_MODE_SIZE (include/dual_mode/layout.h)
UF2_MAGIC0, UF2_MAGIC1 = 0x0A324655, 0x9E5D5157
NAMES = {1: "STANDALONE", 2: "DONGLE", 0x54494E49: "INIT"}


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    data = open(sys.argv[1], "rb").read()
    page = bytearray(b"\xff" * PAGE)
    seen = False
    for off in range(0, len(data) - 511, 512):  # UF2: 512-byte blocks
        magic0, magic1, _flags, addr, size = struct.unpack_from("<5I", data, off)
        if magic0 != UF2_MAGIC0 or magic1 != UF2_MAGIC1:
            continue
        for i in range(size):
            if MODE_BASE <= addr + i < MODE_BASE + PAGE:
                page[addr + i - MODE_BASE] = data[off + 32 + i]
                seen = True
    if not seen:
        print(f"no data at {MODE_BASE:#x} in {sys.argv[1]}: is it a CURRENT.UF2 dump?")
        return 1

    for slot in range(PAGE // 8):
        magic, mode = struct.unpack_from("<II", page, slot * 8)
        if magic == mode == 0xFFFFFFFF:
            print(f"{slot} used slot(s)")
            return 0
        ok = "DMOD" if magic == 0x444D4F44 else f"bad magic {magic:#x}"
        print(f"slot {slot:3}: {ok} {NAMES.get(mode, hex(mode))}")
    print("page full: the next switch erases it")
    return 0


if __name__ == "__main__":
    sys.exit(main())
