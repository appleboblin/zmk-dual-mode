#!/usr/bin/env python3
"""Pack the switching part of a dual-mode keyboard into UF2s (PLAN 3.7, 6.6, 6.11; SPEC §3, §5).

Merges the boot stub, the standalone (central) image and the dongle-mode
(peripheral) image into one image, then writes two UF2s (same encoding as
Zephyr's uf2conv.py), named after --name:

  <name>.uf2       update: no blocks for the mode page or either settings
                   partition, so mode and bonds are kept
  <name>_init.uf2  first install / reset: also writes the INIT record over
                   the mode page; the standalone image then wipes both
                   settings partitions at boot (first_install.c)

The addresses come from include/dual_mode/layout.h, the same header the
layout devicetree and the stub use, plus the board's app start (--board, from
scripts/boards.txt, or --app-start), where the stub goes. The packer also
checks the devicetree's partition@ node names against the header.

The UF2 bootloader only accepts blocks below DM_UF2_WRITE_END (0xEA000 for
bootloader >= 0.7.0 on nRF52840); a block above it is dropped and the whole
write never completes (SPEC §6.1). Both files must stay below that.

Fails on any image outside its partition, a wrong start address, an overlap
or a block past the bootloader limit, and checks the finished UF2s block by
block.
"""

import argparse
import re
import struct
import sys
import zlib
from pathlib import Path

from intelhex import IntelHex

FAMILY_NRF52840 = 0xADA52840
UF2_MAGIC_START0 = 0x0A324655
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
UF2_BLOCK = 512

ROOT = Path(__file__).resolve().parent.parent

# (name, start, end exclusive), set from the layout header and the app start
# by use_layout(): STUB, MODE, CENTRAL, PERIPHERAL, PERIPHERAL_SETTINGS,
# CENTRAL_SETTINGS, PRESERVED (regions the update file must not touch),
# UF2_WRITE_END and MANIFEST_ADDR (last 32 bytes of the stub area,
# stub/manifest.h).
HEADER = ROOT / "include" / "dual_mode" / "layout.h"
LAYOUT_DTSI = ROOT / "boards" / "shields" / "dual_mode" / "dual_mode_layout.dtsi"
BOARDS = ROOT / "scripts" / "boards.txt"
REGIONS = [("MODE", "mode"), ("CENTRAL", "central"), ("PERIPHERAL", "peripheral"),
           ("PERIPHERAL_SETTINGS", "peripheral settings"), ("CENTRAL_SETTINGS", "central settings")]

MANIFEST_MAGIC = 0x464D4D44  # "DMMF"

# Mode record written by the init file (include/dual_mode/mode.h)
DUAL_MODE_MAGIC = 0x444D4F44
DUAL_MODE_RECORD_INIT = 0x54494E49
INIT_RECORD = struct.pack("<II", DUAL_MODE_MAGIC, DUAL_MODE_RECORD_INIT)


def fail(msg):
    sys.exit(f"pack: error: {msg}")


def app_start(board, address):
    """The board's app start: --app-start, or --board looked up in scripts/boards.txt."""
    if address is not None:
        return int(address, 0)
    for line in BOARDS.read_text().splitlines():
        fields = line.split("#")[0].split()
        if fields and fields[0] == board:
            return int(fields[1], 0)
    fail(f"board '{board}' isn't in {BOARDS.name}: pass --app-start with its app start "
         f"(the start of code_partition in the board's devicetree, e.g. 0x26000)")


def use_layout(start):
    """Read include/dual_mode/layout.h and the app start into the region globals."""
    defs = {k: int(v, 0) for k, v in re.findall(r"^#define (DM_\w+) (0x[0-9A-Fa-f]+|\d+)\s*$",
                                                 HEADER.read_text(), re.M)}
    stub_end = defs["DM_STUB_END"]
    if start % 0x1000 or not 0x1000 <= start <= stub_end - 0x1000:
        fail(f"app start {start:#x}: must be a multiple of 0x1000 below {stub_end - 0x1000:#x}")
    g = globals()
    g["STUB"] = ("stub", start, stub_end)
    for key, name in REGIONS:
        try:
            g[key] = (name, defs[f"DM_{key}_BASE"], defs[f"DM_{key}_BASE"] + defs[f"DM_{key}_SIZE"])
        except KeyError as e:
            fail(f"{HEADER.name}: missing {e.args[0]}")
    g["PRESERVED"] = [MODE, PERIPHERAL_SETTINGS, CENTRAL_SETTINGS]
    g["UF2_WRITE_END"] = defs["DM_UF2_WRITE_END"]
    g["MANIFEST_ADDR"] = stub_end - 32
    check_layout_dtsi(defs)


def check_layout_dtsi(defs):
    """The partition@<addr> node names in the layout devicetree must match the header."""
    nodes = re.findall(r"partition@([0-9a-f]+) \{\s*reg = <DM_(\w+)_BASE ", LAYOUT_DTSI.read_text())
    if not nodes:
        fail(f"no partitions found in {LAYOUT_DTSI.name}")
    for addr, key in nodes:
        if int(addr, 16) != defs.get(f"DM_{key}_BASE"):
            fail(f"{LAYOUT_DTSI.name}: node partition@{addr} has reg DM_{key}_BASE = "
                 f"{defs.get(f'DM_{key}_BASE', 0):#x} ({HEADER.name})")


def uf2_to_intelhex(path):
    """Payload of a UF2 file as IntelHex (for CI, which only has UF2 artifacts)."""
    ih = IntelHex()
    for addr, payload in read_uf2(path, family=None).items():
        ih.puts(addr, payload)
    return ih


def load(path, region):
    name, start, end = region
    if not path.is_file():
        fail(f"{name} image not found: {path}")
    ih = uf2_to_intelhex(path) if path.suffix.lower() == ".uf2" else IntelHex(str(path))
    # Drop the entry-point record: each image has its own, the bootloader
    # ignores them, and intelhex refuses to merge two different ones.
    ih.start_addr = None
    lo, hi = ih.minaddr(), ih.maxaddr() + 1
    # Fill alignment gaps inside the image with 0xFF (as Zephyr's zmk.bin and
    # zmk.uf2 do), so the flashed bytes are exactly what the manifest CRC covers.
    for a in range(lo, hi):
        if a not in ih._buf:
            ih[a] = 0xFF
    if lo != start:
        fail(f"{name} image starts at {lo:#07x}, expected {start:#07x} ({path})")
    if hi > end:
        fail(f"{name} image ends at {hi:#07x}, past its partition end {end:#07x} ({path})")
    return ih, lo, hi


def to_uf2(ih, uf2_path):
    """One 256-byte block per 256-aligned chunk that has data; unused bytes
    in a block are 0x00. Byte-identical to `uf2conv.py -c -f 0xADA52840`."""
    chunks = sorted({a & ~0xFF for a in ih.addresses()})
    out = bytearray()
    for blockno, addr in enumerate(chunks):
        data = bytes(ih[a] if a in ih._buf else 0 for a in range(addr, addr + 256))
        out += struct.pack("<8I", UF2_MAGIC_START0, UF2_MAGIC_START1, 0x2000, addr, 256,
                           blockno, len(chunks), FAMILY_NRF52840)
        out += data + bytes(UF2_BLOCK - 32 - 256 - 4) + struct.pack("<I", UF2_MAGIC_END)
    uf2_path.write_bytes(out)


def read_uf2(path, family=FAMILY_NRF52840):
    """Return {target address: 256-byte payload}, checking every header."""
    data = path.read_bytes()
    if len(data) % UF2_BLOCK:
        fail(f"{path.name}: size {len(data)} is not a multiple of {UF2_BLOCK}")
    count = len(data) // UF2_BLOCK
    blocks = {}
    for i in range(count):
        blk = data[i * UF2_BLOCK:(i + 1) * UF2_BLOCK]
        m0, m1, flags, addr, size, blockno, numblocks, fam = struct.unpack("<8I", blk[:32])
        (mend,) = struct.unpack("<I", blk[-4:])
        if (m0, m1, mend) != (UF2_MAGIC_START0, UF2_MAGIC_START1, UF2_MAGIC_END):
            fail(f"{path.name}: block {i}: bad magic")
        if not flags & 0x2000 or (family is not None and fam != family):
            fail(f"{path.name}: block {i}: family {fam:#x}, flags {flags:#x}")
        if blockno != i or numblocks != count or size != 256:
            fail(f"{path.name}: block {i}: blockno {blockno}, numblocks {numblocks}, size {size}")
        if addr in blocks:
            fail(f"{path.name}: two blocks for {addr:#07x}")
        blocks[addr] = blk[32:32 + 256]
    return blocks


def in_region(addr, region):
    return region[1] <= addr < region[2]


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    where = ap.add_mutually_exclusive_group(required=True)
    where.add_argument("--board", help="a board in scripts/boards.txt, e.g. nice_nano")
    where.add_argument("--app-start", help="the board's app start, e.g. 0x26000 (start of code_partition "
                       "in its devicetree), for a board not in scripts/boards.txt")
    ap.add_argument("--name", required=True, help="output name: writes <name>.uf2 and <name>_init.uf2")
    ap.add_argument("--stub", type=Path, required=True, help="stub .hex")
    ap.add_argument("--central", type=Path, required=True, help="central image .hex or .uf2")
    ap.add_argument("--peripheral", type=Path, required=True, help="peripheral image .hex or .uf2")
    ap.add_argument("--work-dir", type=Path, required=True, help="for the merged .hex files")
    ap.add_argument("--out-dir", type=Path, required=True, help="for the two .uf2 files")
    args = ap.parse_args()
    use_layout(app_start(args.board, args.app_start))

    images = [
        (STUB, *load(args.stub, STUB)),
        (CENTRAL, *load(args.central, CENTRAL)),
        (PERIPHERAL, *load(args.peripheral, PERIPHERAL)),
    ]

    stub_hi = images[0][3]
    if stub_hi > MANIFEST_ADDR:
        fail(f"stub ends at {stub_hi:#07x}, overlapping the manifest at {MANIFEST_ADDR:#07x}")

    def image_crc(ih, lo, hi):
        return zlib.crc32(bytes(ih.tobinarray(start=lo, end=hi - 1)))

    (_, c_ih, c_lo, c_hi), (_, p_ih, p_lo, p_hi) = images[1], images[2]
    fields = struct.pack("<5I", MANIFEST_MAGIC, c_hi - c_lo, image_crc(c_ih, c_lo, c_hi),
                         p_hi - p_lo, image_crc(p_ih, p_lo, p_hi))
    manifest = IntelHex()
    manifest.puts(MANIFEST_ADDR, fields + struct.pack("<I", zlib.crc32(fields)))

    merged = IntelHex()
    merged.merge(manifest, overlap="error")
    for (name, _, _), ih, lo, hi in images:
        try:
            merged.merge(ih, overlap="error")
        except Exception as e:  # intelhex raises AddressOverlapError
            fail(f"{name} image overlaps another image: {e}")

    print(f"Manifest at {MANIFEST_ADDR:#07x}: central {c_hi - c_lo} B crc {image_crc(c_ih, c_lo, c_hi):#010x}, "
          f"peripheral {p_hi - p_lo} B crc {image_crc(p_ih, p_lo, p_hi):#010x}")
    print("Address map:")
    for name, start, end in [STUB, MODE, CENTRAL, PERIPHERAL, PERIPHERAL_SETTINGS, CENTRAL_SETTINGS]:
        used = next(((lo, hi) for (n, _, _), _, lo, hi in images if n == name), None)
        if used:
            lo, hi = used
            detail = f"{hi - lo:>7} B used, {end - hi:>6} B free"
        elif name == "mode":
            detail = "kept (update) / INIT record (init)"
        else:
            detail = "kept; wiped at runtime after an init flash"
        print(f"  {start:#07x}-{end:#07x}  {name:<20} {detail}")

    args.work_dir.mkdir(parents=True, exist_ok=True)
    args.out_dir.mkdir(parents=True, exist_ok=True)

    update_hex = args.work_dir / f"{args.name}.hex"
    init_hex = args.work_dir / f"{args.name}_init.hex"
    update_uf2 = args.out_dir / f"{args.name}.uf2"
    init_uf2 = args.out_dir / f"{args.name}_init.uf2"

    merged.write_hex_file(str(update_hex))

    init = IntelHex()
    init.merge(merged)
    for name, start, end in PRESERVED:
        if any(s < end and e > start for s, e in merged.segments()):
            fail(f"an image has data in the {name} region")
    _, mode_start, mode_end = MODE
    init.puts(mode_start, INIT_RECORD + b"\xff" * (mode_end - mode_start - len(INIT_RECORD)))
    init.write_hex_file(str(init_hex))

    to_uf2(merged, update_uf2)
    to_uf2(init, init_uf2)

    # Check the results block by block.
    upd = read_uf2(update_uf2)
    ini = read_uf2(init_uf2)
    for uf2, blocks in ((update_uf2, upd), (init_uf2, ini)):
        top = max(blocks) + 256
        if top > UF2_WRITE_END:
            fail(f"{uf2.name}: data up to {top:#07x}, past the bootloader's UF2 limit "
                 f"{UF2_WRITE_END:#07x}; the bootloader would never finish writing it")
    for addr in upd:
        for region in PRESERVED:
            if in_region(addr, region) or in_region(addr + 255, region):
                fail(f"{update_uf2.name}: block at {addr:#07x} touches the {region[0]} region")
    for addr in range(mode_start, mode_end, 256):
        if addr not in ini:
            fail(f"{init_uf2.name}: mode page block at {addr:#07x} missing")
    if ini[mode_start][:len(INIT_RECORD)] != INIT_RECORD:
        fail(f"{init_uf2.name}: mode page does not start with the INIT record")
    for addr in ini:
        if addr not in upd and not mode_start <= addr < mode_end:
            fail(f"{init_uf2.name}: unexpected block at {addr:#07x}")
    for addr, payload in upd.items():
        if ini.get(addr) != payload:
            fail(f"{init_uf2.name}: block at {addr:#07x} differs from the update file")

    print(f"Wrote {update_uf2} ({len(upd)} blocks)")
    print(f"Wrote {init_uf2} ({len(ini)} blocks)")


if __name__ == "__main__":
    main()
