# zmk-dual-mode — plan

Read `SPEC.md` first. Section numbers (§) refer to it. Task numbers continue zmk-config `docs/dual-mode/PLAN.md` Phase 6, where 6.1–6.7 and 6.10 are recorded.

## Status (Dec 1, 2026)

| Stage | What | Status |
| --- | --- | --- |
| 1 | Move the code here unchanged (6.1–6.3) | done; every image unchanged |
| 2 | Make it generic (6.4–6.7): dongle shield, per-board layouts, stub and packer per board, `switching-positions` | done; the owner's images unchanged, non-split keyboards build-tested |
| 3 | For other people: README (6.8), CI (6.9), docs moved here (6.10) | done Dec 1 (6.8, 6.9); 6.10 Nov 30 |

## Rules for agents

1. The design in `SPEC.md` is approved. Do not change a decision (§1) or a board's flash layout (§3, `include/dual_mode/layouts/`) without asking.
2. Anything the spec leaves open (names, helper structure, error handling): **propose options with a recommendation and wait for approval** before writing it. Prefer small diffs to wholesale rewrites.
3. Stop at every **CHECKPOINT** and report: what changed, build output (`FLASH:` / `RAM:`), anything unverified.
4. Never flash hardware or ask for flashing as part of a task. The owner flashes and reports back.
5. No patches to `zmk/` or `zephyr/`.
6. Firmware changes are checked in zmk-config inside `nix develop` with `DUAL_MODE_DIR=<this checkout> just build all`. A change that shouldn't change the firmware must leave every zmk-config image and both packed left-half files byte for byte the same (compare clean builds).
7. One PR per task, from a branch such as `dual-mode/6.8-readme`, squash-merged with a plain-language title and description (`CLAUDE.md`). When zmk-config must follow, merge here first, then move zmk-config's `west.yml` pin in its own PR.

## Stage 3 — for other people

| # | Task | Acceptance |
| --- | --- | --- |
| 6.8 | README (done Dec 1, owner-approved outline): what it does, supported boards and bootloader, adding it to a config (`west.yml`, `build.yaml` with both images and the dongle, `dual_mode_dongle.overlay`/`.keymap`/`.conf`, the `zmk,dual-mode` node, `&dual_mode`), packing (`build_stub.sh`, `pack.py`), flashing order, the power-on override, recovery, adding a board. **Propose the outline first** | — |
| 6.9 | CI here: host tests, the stub for each board, and example builds of a split and a non-split keyboard (both images + dongle, then packed). **Propose the example keyboards and where their configs live** | Green on `main` |

6.9 (Dec 1, owner's choice): Corne on nice!nano (split, with `zmk-multi-dongle` on the right half) and Hummingbird on XIAO nRF52840 (not split), each in `tests/examples/<name>/` (`build.yaml` + `config/`). `.github/workflows/ci.yml` runs the host tests, then `tests/build_example.sh` per example: every image in its `build.yaml`, the stub for its board, and the packed pair, uploaded as one artifact per example. Built locally first in zmk-config's workspace: Corne standalone 231,800 B of 400 KiB, peripheral 191,504 of 352 KiB; Hummingbird standalone 205,080 of 396 KiB, peripheral 197,008 of 352 KiB; stub 476 B for both boards. Its own workflow instead of ZMK's `build-user-config`, which can't take a nested `config_path` and can't pack.

## Later (each needs owner approval first)

- More boards with the Adafruit UF2 bootloader (nRFMicro, Puchi-BLE, …): a header and an overlay each (§2).
- MCUboot boards, other chips.
- Show the mode on screens other than nice-view-custom.
