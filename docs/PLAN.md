# zmk-dual-mode — plan

Read `SPEC.md` first. Section numbers (§) refer to it. Task numbers continue zmk-config `docs/dual-mode/PLAN.md` Phase 6, where 6.1–6.7 and 6.10 are recorded.

## Status (Dec 1, 2026)

| Stage | What | Status |
| --- | --- | --- |
| 1 | Move the code here unchanged (6.1–6.3) | done; every image unchanged |
| 2 | Make it generic (6.4–6.7): dongle shield, per-board layouts, stub and packer per board, `switching-positions` | done; the owner's images unchanged, non-split keyboards build-tested |
| 3 | For other people: README (6.8), CI (6.9), docs moved here (6.10), one layout for every board (6.11), mode page as a log (6.12) | done Dec 1 (6.8, 6.9, 6.11); 6.10 Nov 30; 6.12 Dec 1, tried on hardware Dec 1 |

**Next session (written Dec 1):** every planned task is done. zmk-config pins `5b1efe8` (6.12, zmk-config #40). The owner's Corne runs 6.12 (left half updated from 6.11 with the update file, no init flash, Dec 1).
- Not tried on hardware: a XIAO as the switching part, a keyboard that isn't split, a board other than the nice!nano with the shared layout. CI builds and packs the Corne and Hummingbird examples on every PR.
- Questions the owner settled Dec 1, so they don't come up again: the override key has to be one of the switching part's own keys, because nothing else reaches it at power-on (`switching-positions` stays an optional check); `&dual_mode` itself works from any key. There's no per-board layout override, since it could only win back 4 KiB. zmk-multi-dongle is required on a split keyboard's other half and not used by this module's code.
- Dec 3: the dongle no longer advertises to computers over Bluetooth (#18; README "Showing or hiding the dongle in Bluetooth lists"). zmk-config #47 moves its pin to it. Still to check on hardware, in dongle mode: a phone's Bluetooth scan doesn't list the dongle, and both halves reconnect and type. The owner decided against a key that turns advertising on and off.
- What's left is the "Later" list below; each item needs owner approval first.
- 6.12 (Dec 1), the mode page as a log of records, works on hardware: see the 6.12 note below. A full page (512 switches, then one erase) is covered by the host tests only.

## Rules for agents

1. The design in `SPEC.md` is approved. Do not change a decision (§1) or the flash layout (§3, `include/dual_mode/layout.h`) without asking.
2. Anything the spec leaves open (names, helper structure, error handling): **propose options with a recommendation and wait for approval** before writing it. Prefer small diffs to wholesale rewrites.
3. Stop at every **CHECKPOINT** and report: what changed, build output (`FLASH:` / `RAM:`), anything unverified.
4. Never flash hardware or ask for flashing as part of a task. The owner flashes and reports back.
5. No patches to `zmk/` or `zephyr/`.
6. Firmware changes are checked in zmk-config inside `nix develop` with `DUAL_MODE_DIR=<this checkout> just build all`. A change that shouldn't change the firmware must leave every zmk-config image and both packed left-half files byte for byte the same (compare clean builds).
7. One PR per task, from a branch such as `dual-mode/6.8-readme`, squash-merged with a plain-language title and description (`AGENTS.md`). When zmk-config must follow, merge here first, then move zmk-config's `west.yml` pin in its own PR.

## Stage 3 — for other people

| # | Task | Acceptance |
| --- | --- | --- |
| 6.8 | README (done Dec 1, owner-approved outline): what it does, supported boards and bootloader, adding it to a config (`west.yml`, `build.yaml` with both images and the dongle, `dual_mode_dongle.overlay`/`.keymap`/`.conf`, the `zmk,dual-mode` node, `&dual_mode`), packing (`build_stub.sh`, `pack.py`), flashing order, the power-on override, recovery, adding a board. **Propose the outline first** | — |
| 6.9 | CI here: host tests, the stub for each board, and example builds of a split and a non-split keyboard (both images + dongle, then packed). **Propose the example keyboards and where their configs live** | Green on `main` |

6.9 (Dec 1, owner's choice): Corne on nice!nano (split, with `zmk-multi-dongle` on the right half) and Hummingbird on XIAO nRF52840 (not split), each in `tests/examples/<name>/` (`build.yaml` + `config/`). `.github/workflows/ci.yml` runs the host tests, then `tests/build_example.sh` per example: every image in its `build.yaml`, the stub for its board, and the packed pair, uploaded as one artifact per example. Built locally first in zmk-config's workspace: Corne standalone 231,800 B of 400 KiB, peripheral 191,504 of 352 KiB; Hummingbird standalone 205,080 of 396 KiB, peripheral 197,008 of 352 KiB; stub 476 B for both boards. Its own workflow instead of ZMK's `build-user-config`, which can't take a nested `config_path` and can't pack.

6.11 (Dec 1, owner's choice; SPEC M7): one shared flash layout instead of one per board. `include/dual_mode/layout.h` and `boards/shields/dual_mode/dual_mode_layout.dtsi` replace `include/dual_mode/layouts/` and the per-board overlays; the stub runs from the board's app start up to `0x28000`. `build_stub.sh` and `pack.py --board` look the app start up in `scripts/boards.txt` (nice!nano, nRFMicro, Puchi-BLE, BlueMicro840, Mikoto, nRF52840 M.2 at `0x26000`, checked in ZMK's board files; XIAO at `0x27000`); `pack.py --app-start` / an address takes any other board. XIAO images and packed files unchanged (Hummingbird example compared byte for byte); the nice!nano layout moves up 4 KiB, so the owner's left half needs one init flash and re-pairing.

6.12 (Dec 1, owner's choice): the mode page becomes a log of 512 eight-byte slots (SPEC §5). A switch writes the next blank slot and erases the page only when all are used, so the page lasts about 5 million switches instead of about 10,000. New pure helpers `dual_mode_record_is_blank()` and `dual_mode_record_used()` in `src/mode_record.c`, shared by the stub and `src/mode_store.c`; host tests for a blank, partly used, full and torn page. Packer, `first_install.c` and the flash layout unchanged; an existing single-record page reads the same, so updating needs no init flash. `scripts/dump_mode.py` reads the page back from a `CURRENT.UF2` dump (README "Checking the saved mode"). Built in zmk-config (`DUAL_MODE_DIR=… just build all && just pack-left`): stub 476 → 544 B; the owner's left images +144 B each, central 387,060 B of 405,504, peripheral 336,228 B of 360,448. Tried on hardware Dec 1: the owner updated the left half with the update file (no init flash), and `scripts/dump_mode.py` on `CURRENT.UF2` dumps showed the old single record read as slot 0, then one new slot per switch, alternating modes, over 6 switches (7 used slots). Slot 0 was never erased, and the dumps differed only by the new 8-byte records.

## Later (each needs owner approval first)

- Moving room between the two images (e.g. a smaller dongle-mode image for a bigger standalone one), if someone runs out of space. Dongle-mode images are often much smaller (the examples: about 195 KB of 352 KiB).
- MCUboot boards, other chips.
- Show the mode on screens other than nice-view-art.
