# zmk-dual-mode — design spec

Moved here from zmk-config `docs/dual-mode/SPEC.md` (PLAN 6.10, Nov 30 2026). That file keeps what is specific to the owner's Corne: hardware, flash sizes, pairing with two dongles, the nice!view, the XIAO screen dongle and build targets. Section numbers in code comments (`SPEC §5.x`) refer to the old zmk-config numbering; the table at the end maps them to this file.

## In short

- **What it does:** one key, `&dual_mode`, switches a keyboard between **standalone** (the keyboard talks to the computer over Bluetooth or USB) and **dongle mode** (a dongle runs the keymap and talks to the computer over USB), without reflashing.
- **How:** the part that switches (a split keyboard's half, or a whole non-split keyboard) holds two ZMK firmwares plus a small boot stub that picks one at power-on from a saved mode, after checking the chosen firmware's CRC. The packer (`scripts/pack.py`) builds its two UF2 files.
- **Works with:** any split or non-split ZMK keyboard. The dongle can be any ZMK board with BLE. The switching part needs an nRF52840 with the Adafruit UF2 bootloader ≥ 0.7.0 (§3; the packer knows the app start of nice!nano, XIAO nRF52840 and other common boards by name, `scripts/boards.txt`).
- **Tested on hardware:** a Corne with nice!nano halves and a nice!nano dongle (owner, Nov 28). Non-split keyboards and a XIAO as the switching part are build-tested only.

## 1. Decisions

From the original design (zmk-config SPEC §2):

| ID | Decision |
| --- | --- |
| D2a | Mode switch = `&dual_mode` key on the SYS layer: persist flag, reboot. |
| D3 | Left-half dual-role = **Option A**: two stock ZMK images + boot stub (sizes verified, §6). Option B is fallback only. |
| D5 | Dongle output is USB only. No host BT profiles paired on the dongle. |
| D6 | Power-on override key forces **standalone**. Key position is set at build time in `config/corne.keymap`. |
| D7 | `&bt` keys in dongle mode act on the dongle's unused profiles — accepted, no mode-aware keys. |

For the module (Nov 30):

| ID | Decision |
| --- | --- |
| M1 | New repo `appleboblin/zmk-dual-mode` holds all of dual-mode: the `dual-mode` code (C4), the dongle shield (C1), the flash-layout shields (C2), the boot stub (C3) and the packer (C5). zmk-config keeps the keymap, the `.conf` files, `build.yaml` and the `west.yml` pins. |
| M2 | Move first, unchanged (stage 1), then make it generic (stage 2). Stage 1 must not change any image, so any later difference comes from stage 2. |
| M3 | Switching half, first version: nRF52840 boards with the Adafruit nRF52 UF2 bootloader. Since 6.11 one layout serves every such board (M7). MCUboot and other chips later. Dongle mode alone (halves + dongle, no switching) works on any ZMK board with BLE. |
| M4 | Names in code stay `dual_mode` (`&dual_mode`, `CONFIG_ZMK_DUAL_MODE*`, `<dual_mode/…>` headers), so keymaps and nice-view-custom (now nice-view-art) need no change. |
| M5 | Non-split keyboards too (owner, Nov 30): in dongle mode the keyboard is the dongle's one peripheral; in standalone mode it is a normal keyboard with no split. The part that switches is "the switching part": a split keyboard's half, or the whole non-split keyboard. Build-tested only (the owner has no non-split keyboard); the module's CI builds a non-split example (PLAN 6.9). |
| M6 | Shield names start with `dual_mode_`. The dongle is `dual_mode_dongle` (owner, Nov 30); it defaults to 2 peripherals, sleep off and battery fetching on, all overridable in the user's `dual_mode_dongle.conf`. A non-split config sets 1 peripheral. |

| M7 | One shared flash layout for every board (owner, Dec 1, PLAN 6.11): everything at or above `0x28000`, the stub from the board's app start up to it. Replaces the per-board layouts of 6.6, so any Adafruit-bootloader nRF52840 board works without a module change. Costs the nice!nano 4 KiB of standalone image (400 → 396 KiB) and a one-time init flash and re-pair. No per-board override: it could only win back those 4 KiB. |

Non-goals: runtime-configurable override key, ZMK Studio, mode-aware `&bt` keys, automatic dongle detection, patches to `zmk/` or `zephyr/`.

## 2. Pieces

| Piece | Where | Runs on |
| --- | --- | --- |
| Dongle shield `dual_mode_dongle` | `boards/shields/dual_mode_dongle/` | the dongle |
| Switching-part shields `dual_mode_standalone`, `dual_mode_peripheral` | `boards/shields/dual_mode/`, with the shared layout `dual_mode_layout.dtsi` | the switching part (one shield per image) |
| Flash layout | `include/dual_mode/layout.h`: the only place the addresses are written; the layout devicetree, the stub and the packer read it. The board's app start, which only the stub and packer need, comes from `scripts/boards.txt` or is passed by hand | — |
| Firmware code: mode store, `&dual_mode`, power-on override, layer relay, hand-off | `src/`, `include/dual_mode/`, `dts/` | every image that compiles the keymap |
| Boot stub | `stub/`, built by `scripts/build_stub.sh <…> <board>` | the switching part |
| Packer | `scripts/pack.py --board <board> --name <name>` | the computer |

Not in this module but required on a split keyboard: [zmk-multi-dongle](https://github.com/kristijanribaric/zmk-multi-dongle) on the other half (`CONFIG_ZMK_SPLIT_BLE_ANY_CENTRAL=y`, `CONFIG_BT_MAX_PAIRED` ≥ 2). A stock ZMK split peripheral keeps one bond and reconnects only to that central, so without it the other half can't follow the switching half between the standalone central and the dongle. A non-split keyboard has no other half and doesn't need it.

Adding a board: nothing in the module, if it is an nRF52840 with the Adafruit UF2 bootloader whose devicetree has `code_partition` and `storage_partition` (`0xEC000`). Its app start (the start of `code_partition`) goes to `build_stub.sh` and `pack.py --app-start`, or as one line in `scripts/boards.txt`. The packer checks `dual_mode_layout.dtsi`'s `partition@` node names against the header.

"Central image" and "peripheral image" below mean the standalone and dongle-mode images. On a split keyboard the standalone image is the split central; on a non-split keyboard it has no split at all.

## 3. Flash layout (nRF52840, 4 KiB pages; the same on every board)

App area under the Adafruit UF2 bootloader: from the board's app start to `0xEC000`. The app start is where the SoftDevice ends and the bootloader jumps: `0x26000` with S140 v6 (nice!nano, nRFMicro, Puchi-BLE, BlueMicro840, Mikoto, …), `0x27000` with S140 v7 (XIAO nRF52840). Everything but the stub sits at or above `0x28000`, so one layout fits both (M7, PLAN 6.11).

| Region | Start | End (excl.) | Size | Contents |
| --- | --- | --- | --- | --- |
| stub | app start | `0x28000` | 8 KiB (`0x26000`) / 4 KiB (`0x27000`) | C3 boot stub; manifest in the last 32 B (`0x27FE0`) |
| mode | `0x28000` | `0x29000` | 4 KiB | mode record (§5.4) |
| central image | `0x29000` | `0x8C000` | 396 KiB | ZMK `corne_left` central |
| peripheral image | `0x8C000` | `0xE4000` | 352 KiB | ZMK `corne_left` peripheral |
| peripheral settings | `0xE4000` | `0xEC000` | 32 KiB | NVS for peripheral image |
| central settings | `0xEC000` | `0xF4000` | 32 KiB | existing `storage_partition` |
| bootloader | `0xF4000` | — | — | untouched |

Headroom of the owner's Corne (Dec 1): central 386,916 B in 405,504 (18 KiB free); peripheral 336,084 B in 360,448 (24 KiB free). Build must fail if an image exceeds its partition (Zephyr linker does this when `zephyr,code-partition` is set).

Each image overlay must:
- Include `dual_mode_layout.dtsi`, which deletes the board's `code_partition` and adds the regions above (the stub area gets no partition: its start differs by board, and no image uses it).
- Set `chosen { zephyr,code-partition = <its image>; zephyr,settings-partition = <its settings>; }`.
- Declare the `mode` partition with a node label `dual_mode_partition` so C4 can open it via `FIXED_PARTITION_ID(dual_mode_partition)`.
- Keep `CONFIG_USE_DT_CODE_PARTITION=y` (already set by board) so `CONFIG_FLASH_LOAD_OFFSET` follows the partition.

Separate settings partitions mean BT bonds are per-role: central image stores host + right-half bonds; peripheral image stores the dongle bond. This is intended.

Until 6.11 the nice!nano had its own layout 4 KiB lower (stub `0x26000`, mode `0x27000`, central image `0x28000`, 400 KiB) and the XIAO had today's. Moving a switching part from that layout needs one flash of the init file (the mode page moved), which clears its bonds.

## 4. Boot stub

- Bare-metal, no Zephyr. Linked at the board's app start (`build_stub.sh` passes it), ≤ the stub area minus the 32-byte manifest.
- Behavior: read the current mode record (the last used slot of the page at `0x28000`, §5). `DONGLE` → target `0x8C000`; anything else (blank page, invalid, `STANDALONE`) → target `0x29000`.
- Jump: load MSP from `target[0]`, set `SCB->VTOR = target`, branch to `target[1]`. Zephyr also sets VTOR itself in `prep_c.c`; setting it in the stub is harmless and needed for early faults.
- Must not touch `GPREGRET` (bootloader uses it for DFU entry) and must not write flash.
- Validate target (same rules as the bootloader's own check): MSP `target[0]` must satisfy `0x20000000 <= msp <= 0x20040000` (upper bound inclusive: the stack starts one past RAM end) and be 4-byte aligned; reset vector `target[1]` must have the Thumb bit set and `(target[1] & ~1)` must lie inside the target partition. On failure, fall back to central; if central also fails, spin (the bootloader stays reachable by double-tap reset).

## 5. Mode record

- Location: `dual_mode_partition`, one 4 KiB page used as a log of 512 eight-byte slots (since PLAN 6.12).
- Format of a slot: `uint32_t magic = 0x444D4F44` ("DMOD"), `uint32_t mode` (`1 = STANDALONE`, `2 = DONGLE`). A blank slot is all `0xFF`.
- Current record: the last slot before the first blank one (`dual_mode_record_used()`, shared by the stub and the firmware). A blank page, a missing magic or an unknown mode ⇒ STANDALONE (safe default: needs no dongle). A slot half written by a power cut isn't blank, so it counts as used and reads STANDALONE.
- Write = 8 bytes into the first blank slot, via Zephyr `flash_area_*`; only when all 512 are used is the page erased first and the record written to slot 0. Only C4 writes it.
- Why a log: flash wears by erasing (nRF52840: 10,000 erase cycles per page), not by programming erased bytes. Until 6.12 every switch erased the page (about 10,000 switches); now one erase covers 512 switches (about 5 million). A page with a single record in slot 0, as written before 6.12 or by the init file, is a valid log, so updating needs no init flash.
- The packer (C5) emits two UF2s from the same images:
  - `corne_left_dual.uf2` (**update**): no blocks for the mode page or either settings partition, so reflashing keeps the current mode and both roles' bonds.
  - `corne_left_dual_init.uf2` (**first install / reset**): additionally writes an INIT record (`magic`, `mode = 0x54494E49` "INIT") into slot 0 and leaves the rest of the mode page blank. The stub boots the central image for it; the central image erases both settings partitions at `POST_KERNEL` (before `settings_load()`) and appends STANDALONE in slot 1 (`src/first_install.c`). The settings partitions can't be erased by UF2: they sit above the bootloader's `0xEA000` limit (§6.1). A corrupted or erased record only means STANDALONE, never a wipe.
- Verified in the Adafruit bootloader source (`0ee8343`): UF2 writes are read-modify-write per 4 KiB page, untouched pages are preserved, and `0xFF` blocks leave a page erased. UF2 installs store `bank_0_crc = 0`, so the bootloader does no CRC check and runtime writes to the mode page cannot invalidate the app.
- The stock `settings_reset` image does **not** work for this layout: it is linked at the app start (overwriting the stub) and clears only `0xEC000`. Use `corne_left_dual_init.uf2` instead.

The file names above are zmk-config's (`pack.py --name corne_left_dual`); the packer writes `<name>.uf2` and `<name>_init.uf2`.

## 6. Firmware code

Built into: left central image, left peripheral image, dongle, right half. All four compile the shared keymap, which references `&dual_mode`, so all four need the behavior node and driver (see below).

**Kconfig**
- `CONFIG_ZMK_DUAL_MODE` (bool) — enables the module.
- `CONFIG_ZMK_DUAL_MODE_STORE` (bool, default y if `dual_mode_partition` exists in DT) — mode store + override. Off on dongle and right half, where the behavior is a no-op.
- `CONFIG_ZMK_DUAL_MODE_OVERRIDE_WINDOW_MS` (int, default 2000) — boot window in which the override is honored.

**Devicetree binding `zmk,dual-mode`** (one config node, declared in `config/corne.keymap`). Its label must **not** be `dual_mode`; that label belongs to the behavior.

```dts
/ {
    dual_mode_config: dual_mode_config {
        compatible = "zmk,dual-mode";
        override-key-position = <LT5>;   // must be a left-half position
        override-hold-ms = <500>;
    };
};
```

**Behavior `&dual_mode`** (`zmk,behavior-dual-mode`, `#binding-cells = <0>`)
- Defined once in a module dtsi (`config/dts/behaviors/dual_mode.dtsi`, node `dual_mode: dualmode` under `/behaviors`; node names ≤ 8 characters, because the BLE split protocol truncates the behavior name to `ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN` = 9 bytes; found at Checkpoint 3: `dual_mode` arrived as `dual_mod` and the half ignored it), included by `corne.keymap`. The keymap is compiled as a devicetree overlay into **every** image (left central, left peripheral, right, dongle; confirmed in the Phase 1 peripheral build log), so the node must exist in all of them. The node name must be identical everywhere, because split invokes look behaviors up by device name.
- Locality `BEHAVIOR_LOCALITY_CENTRAL` (changed Nov 28, owner request: the key may go on **any** key, either half, or a combo). It runs on whichever device is central:
  - Left half, store enabled (standalone central): toggle the mode (STANDALONE ⇄ DONGLE), write record, `sys_reboot(SYS_REBOOT_COLD)`. On a failed write: no reboot, mode unchanged.
  - Dongle (split central, store disabled): forward the press to every peripheral slot with `zmk_split_central_invoke_behavior()`. The left half (peripheral image, store enabled) acts on it; the right half (store disabled) ignores it. Unconnected slots return an error, ignored.
  - Right half (peripheral, store disabled): no-op, returns `ZMK_BEHAVIOR_OPAQUE`.
- The override key (below) must still be a left-half key: the left half reads it alone at power-on.

**Power-on override**
- Event listener on `zmk_position_state_changed`, active only during the first `OVERRIDE_WINDOW_MS` after boot, only for events whose position == `override-key-position` and source is local.
- If the key stays pressed for `override-hold-ms`: in the peripheral (dongle-mode) image, write STANDALONE and reboot. In the central image: no-op (already standalone).
- Build-time check: `BUILD_ASSERT` that `override-key-position` is one of `switching-positions`, when that is set (PLAN 6.7; until then the check was hard-coded to the Corne's left half, 0–5, 12–17, 24–29, 36–38).
- Works in both images because the left half generates its own position events in either role (`physical_layouts.c` raises them on every role). Do not read the kscan directly.
- In the peripheral image the press may also be forwarded to the dongle and typed. Acceptable; if the agent can consume it for that position during the window without fighting the split listener's ordering, propose how first.

**Display** (nice-view-art): no change required in Option A — each image already renders its role's widgets. Optional later: show `DONGLE` / `STANDALONE`.

Since PLAN 6.5–6.7: which image is being built comes from the shields (`ZMK_DUAL_MODE_STANDALONE_IMAGE` / `ZMK_DUAL_MODE_PERIPHERAL_IMAGE`), not from the split role, and the override-key check uses the node's optional `switching-positions` list instead of the Corne's left half.

## 7. Dongle

- Shield `dual_mode_dongle`: mock kscan, so the dongle has no keys of its own. The user's config supplies the keyboard's physical layout and matrix transform in `config/dual_mode_dongle.overlay`, the keymap in `config/dual_mode_dongle.keymap` (usually just `#include` of the keyboard's keymap), and settings in `config/dual_mode_dongle.conf`.
- Kconfig defaults, all overridable in the user's conf: split central, `ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS=2` (a non-split keyboard sets 1), `ZMK_SLEEP=n`, `ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING=y`, keyboard name "Dongle".
- The shield name doesn't start with the keyboard's name, so ZMK doesn't load the keyboard's own `.conf` into the dongle. Settings the dongle needs from it (HID report type, USB wake, `ZMK_DUAL_MODE=y`, TX power) go in `dual_mode_dongle.conf`. A dongle with a screen gets the display from its screen shield.
- No Bluetooth advertising to computers (D5): ZMK advertises as a Bluetooth keyboard until a computer connects, so the dongle showed up as a second keyboard. `src/dongle_advertising.c` replaces `bt_le_adv_start()` in the dongle's image with a linker `--wrap`. `CONFIG_ZMK_DUAL_MODE_DONGLE_ADVERTISING=y` brings advertising back.
- Hand-off pause (zmk-config SPEC §5.7): `&dual_mode` in dongle mode passes through the dongle, which forwards it, waits 0.5 s, then disables its BLE central transport (disconnects every peripheral, stops scanning) for `CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S` (default 15 s) through ZMK's `zmk_split_transport_central` API. On a split keyboard this lets the other half join the rebooted standalone central instead of staying on the dongle. Not covered: the power-on override (it bypasses the dongle).

## 8. Layer relay and dongle detection

The dongle-mode image has no keymap state of its own, so the dongle sends it the active layer. This is the generic half of zmk-config SPEC §5.10 (C7a); the nice!view drawing (C7b) is in nice-view-art, which reads `<dual_mode/layer.h>` from this module when its `NICE_VIEW_ART_PERIPHERAL_DONGLE` option is on.

Constraint: in dongle mode the keymap runs on the dongle. ZMK's layer event and `keymap.c` are central-only, and the split protocol has no layer message (central commands: poll, invoke behavior, physical layout, HID indicators). So the layer must be sent explicitly.

**Layer relay** (`src/layer_relay.c`, `src/behavior_dual_mode_layer.c`; no ZMK patches)
- Hidden behavior node `dm_layer` (`zmk,behavior-dual-mode-layer`, one param = layer index), defined in `dual_mode.dtsi` so every image has it. Not bound to any key.
- Dongle (`CONFIG_ZMK_DUAL_MODE_LAYER_RELAY`, default y on the split central without the store): a `zmk_layer_state_changed` listener calls `zmk_split_central_invoke_behavior()` with `&dm_layer <zmk_keymap_highest_layer_active()>` for every peripheral slot. When a peripheral connects (`BT_CONN_CB` `connected`, role central), it sends again every `RESEND_INTERVAL_MS` (0.5 s) for 15 s. ZMK drops a send to a half whose GATT characteristics aren't discovered yet and raises no event when discovery ends, so repeated sends are how a reconnecting half gets the current layer about 0.5 s after it is ready. On the owner's Corne (Dec 5), with sends at 3, 6 and 9 s instead, the dongle icon appeared after about 4 or 10 s, so discovery can take more than 6 s. Slots that aren't connected return an error, which is ignored. No left/right slot mapping needed.
- Peripherals: the `dm_layer` driver raises a new event `dual_mode_layer_changed { uint8_t layer; }` only when `CONFIG_ZMK_DUAL_MODE_LAYER_DISPLAY=y`. Set in `corne_left_dual_peripheral.conf` and, since Nov 28 (branch `dual-mode/right-dongle-indicator`), in `corne_right.conf`.
- Dongle detection: only a dongle sends layers (the standalone left central has the store, so the relay is off), so "a layer arrived on this connection" means "connected to a dongle". On disconnect from its central (`BT_CONN_CB` `disconnected`, role peripheral) the half resets the layer to `DUAL_MODE_LAYER_UNKNOWN` and raises the event. nice-view-art draws the dongle icon only while the layer is known, otherwise the BT rune (nice-view-art `2985f45`). So the right half shows the BT rune on the left central and the dongle icon + layer on a dongle. After connecting, the layer arrives within about 0.5 s of discovery finishing; until then the screen shows the BT rune.
- Cost: one small BLE write per layer change.

## 9. Bootloader requirement (found on hardware Nov 28)

The left nice!nano runs **UF2 Bootloader 0.5.0** (Apr 2021, `INFO_UF2.TXT`), not the `0ee8343` source checked in the spike. Its virtual disk maps flash `0x01000–0xAD000` only (`CURRENT.UF2` = 2752 blocks). Dump of the left half after flashing `corne_left_dual_init.uf2` and switching to dongle mode:

- stub, mode record (`DONGLE`), central image: byte-identical to the build.
- peripheral image `0x8C000–0xAD000`: identical except the page `0xAC000–0xAD000`, which is **erased** (0xFF).
- everything from `0xAD000` up (rest of the peripheral image to `0xDD720`, both settings partitions) is outside the bootloader's range and can't be checked via UF2.

Reading: this bootloader drops UF2 blocks at or above `0xAD000`, so the upper ~190 KiB of the peripheral image and the init file's settings wipe were never written, and the last page below the limit was left erased (consistent with the write never completing). Standalone works because the central image ends at `0x86764`. Dongle mode jumps into a truncated image and hangs (blank nice!view, no USB). The stub's vector-table check can't detect a truncated body.

Not affected: right half (ends `0x77B08`), dongle (`0x61500`), stock single-image left (`0x84780`).

Confirmed in the bootloader source (`adafruit/Adafruit_nRF52_Bootloader`, read Nov 28 via the GitHub API):

| Version | `USER_FLASH_END` (nRF52840) | Source |
| --- | --- | --- |
| 0.5.0, 0.6.x | `0xAD000` (hard-coded) | `src/usb/uf2/uf2cfg.h` |
| 0.7.0 – 0.11.0 | `BOOTLOADER_REGION_START − DFU_APP_DATA_RESERVED` = `0xF4000 − 10×4096` = **`0xEA000`** | `uf2cfg.h`, `Makefile`/`CMakeLists.txt` ("App reserved 40KB (8+32) to match circuitpython for 840") |

- 0.5.0 `write_block()`: a block outside `[USER_FLASH_START, USER_FLASH_END)` returns `-1` and is not counted, so `numWritten` never reaches `numBlocks`, the write never completes and the last cached page is never committed. This explains the erased `0xAC000` page.
- No version accepts UF2 writes at or above `0xEA000`. The `0xEA000–0xF4000` area (40 KiB) is reserved for application data and only writable at runtime.
- A drag-and-drop self-update exists: `update-nice_nano_bootloader-<ver>_nosd.uf2` (UF2 family `0xd663823c`; 0.5.0 already handles that family). Latest: 0.11.0 (2026-05-21). The new bootloader is staged inside the app area, so the application must be reflashed afterwards.

Consequences for Option A (approved Nov 28; left bootloader updated to 0.11.0 the same day, `CURRENT.UF2` now ends at `0xEA000`; fixes 2 and 3 implemented):
1. The left half needs bootloader ≥ 0.7.0. Then `corne_left_dual.uf2` fits (highest address `0xDD720` < `0xEA000`).
2. `corne_left_dual_init.uf2` can't erase the settings partitions by UF2 (`0xE4000–0xF4000` crosses `0xEA000`). Instead: init writes `0xFF` over the mode page only, and the central image wipes both settings partitions at runtime when it boots with an erased mode page (first install), before settings load, then writes STANDALONE.
3. The packer refuses any block at or above `0xEA000`, so this can't recur silently.
4. Optional: the stub checks an image integrity value (e.g. CRC32 + length written by the packer) before jumping, so a truncated image falls back to central instead of hanging.

In short: the switching part needs Adafruit UF2 bootloader ≥ 0.7.0 (`DM_UF2_WRITE_END` in the board header), and the packer refuses any block at or above it.

## 10. Confirmed in source (Nov 28)

- Adafruit nRF52 bootloader (`0ee8343`): UF2 installs set `bank_0_crc = 0` (no CRC check); per-page read-modify-write; completion triggers when `numWritten >= numBlocks` (why UF2s must never be concatenated).
- ZMK `reset_settings_nvs.c` also honors `zephyr,settings-partition`.
- The keymap overlay is applied to peripheral builds too.
- `src/behavior.c` and `behavior_reset.c` (locality `EVENT_SOURCE`) are compiled on every role.
- `settings_nvs.c` honors `chosen { zephyr,settings-partition }`.
- nice!nano code partition `0x26000`, size `0xC6000`; storage `0xEC000`, size `0x8000`.

## 11. How the module came to be (zmk-config PLAN Phase 6)

Goal: dual-mode as a ZMK module anyone can add to their own config, for any split or non-split keyboard (M5). The dongle can be any ZMK board with BLE. The half that switches between standalone and dongle mode needs an nRF52840 with the Adafruit UF2 bootloader (M3). zmk-config becomes one user of the module.

| ID | Decision |
| --- | --- |
| M1 | New repo `appleboblin/zmk-dual-mode` holds all of dual-mode: the `dual-mode` code (C4), the dongle shield (C1), the flash-layout shields (C2), the boot stub (C3) and the packer (C5). zmk-config keeps the keymap, the `.conf` files, `build.yaml` and the `west.yml` pins. |
| M2 | Move first, unchanged (stage 1), then make it generic (stage 2). Stage 1 must not change any image, so any later difference comes from stage 2. |
| M3 | Switching half, first version: nRF52840 boards with the Adafruit nRF52 UF2 bootloader. Since 6.11 one layout serves every such board (M7). MCUboot and other chips later. Dongle mode alone (halves + dongle, no switching) works on any ZMK board with BLE. |
| M4 | Names in code stay `dual_mode` (`&dual_mode`, `CONFIG_ZMK_DUAL_MODE*`, `<dual_mode/…>` headers), so keymaps and nice-view-custom (now nice-view-art) need no change. |
| M5 | Non-split keyboards too (owner, Nov 30): in dongle mode the keyboard is the dongle's one peripheral; in standalone mode it is a normal keyboard with no split. The part that switches is "the switching part": a split keyboard's half, or the whole non-split keyboard. Build-tested only (the owner has no non-split keyboard); the module's CI builds a non-split example (PLAN 6.9). |
| M6 | Shield names start with `dual_mode_`. The dongle is `dual_mode_dongle` (owner, Nov 30); it defaults to 2 peripherals, sleep off and battery fetching on, all overridable in the user's `dual_mode_dongle.conf`. A non-split config sets 1 peripheral. |

### 11.1 Stage 1: move

Target layout:

```
zmk-dual-mode/
├── zephyr/module.yml        # name: zmk-dual-mode; cmake, kconfig, board_root, dts_root
├── CMakeLists.txt, Kconfig  # from config/dual-mode/ (+ the config/ module entry points)
├── src/, include/dual_mode/, tests/
├── dts/bindings/, dts/behaviors/dual_mode.dtsi
├── boards/shields/corne_dongle/, boards/shields/corne_left_dual/   # unchanged in stage 1
├── stub/
└── scripts/pack_left.py, scripts/build_stub.sh
```

zmk-config after stage 1:
- `west.yml` pins `zmk-dual-mode` (remote `appleboblin`) to a commit.
- `config/zephyr/module.yml`, `config/CMakeLists.txt` and `config/Kconfig` go: nothing is left in the `config/` module (§5.9 becomes history).
- Justfile: the stub, packer and host-test recipes run from the module checkout. `DUAL_MODE_DIR=<path>` swaps in a local checkout, like `TERM_SCREEN_DIR`.
- CI `pack-left` job: checks out `zmk-dual-mode` at the commit pinned in `west.yml` and runs its stub build and packer.
- Files are copied into the new repo, not moved with their git history: carrying history over needs a history rewrite (`git filter-repo`), which the repo rules forbid. The first commit names the zmk-config commit it was copied from.

### 11.2 Stage 2: generic

Each item below leaves something open. The agent proposes options with a recommendation before writing it (PLAN rule 2).

| Piece | Now | Generic |
| --- | --- | --- |
| Dongle shield (C1) | `corne_dongle`, Corne layouts copied in | Done in PLAN 6.4: `dual_mode_dongle` (M6), mock kscan, split central. The user's config supplies the physical layout and matrix transform in `config/dual_mode_dongle.overlay`, which ZMK applies after the shield |
| Flash layout (C2) | `corne_left_dual_{central,peripheral}`, nice!nano addresses | Done in PLAN 6.5: shields `dual_mode_standalone` and `dual_mode_peripheral` in one folder `boards/shields/dual_mode/`, with one layout per board in `boards/<board>_<soc>_<variant>.overlay` (`nice_nano_nrf52840_zmk`, `xiao_ble_nrf52840_zmk`), which Zephyr picks by board. A board without one fails with `undefined node label 'central_partition'`, next to a comment saying what to add. Hidden options `ZMK_DUAL_MODE_STANDALONE_IMAGE` / `_PERIPHERAL_IMAGE` say which image is built, so the first-install wipe and the override work when the standalone image has no split (M5). `dual_mode_peripheral.conf` in the shield sets the peripheral role, because a Kconfig default loses to the keyboard shield's. Because the folder is named `dual_mode`, ZMK also loads a user's `config/dual_mode.conf` into both images (owner, Nov 30) |
| Stub and packer (C3, C5) | nice!nano addresses as constants | Done in PLAN 6.6: one header per board, `include/dual_mode/layouts/<board>.h` (`nice_nano.h`, `xiao_ble.h`), is the only place the addresses are written. The board's layout overlay includes it, `build_stub.sh … <board>` compiles and links the stub against it, and `pack.py --board <board>` reads it and checks the overlay's `partition@` node names against it (owner, Nov 30) |
| Power-on override check | `BUILD_ASSERT` on the Corne's left positions | Done in PLAN 6.7: optional `switching-positions` array in the `zmk,dual-mode` node (owner, Nov 30). When set, the build fails unless `override-key-position` is in it; left out, there is no check (a non-split keyboard needs none). zmk-config lists the Corne's left half as `CORNE_LEFT_KEYS` in `corne.keymap`, so term-screen's `left-positions` (term PLAN 4.1) can reuse the same macro |
| Packer output names | `corne_left_dual{,_init}.uf2` | Done in PLAN 6.6: `pack.py --name <name>` writes `<name>.uf2` and `<name>_init.uf2`; zmk-config passes `corne_left_dual`, so its files keep their names |

Consequences for zmk-config:
- Done in PLAN 6.4: `dual_mode_dongle` doesn't start with `corne_`, so `corne.conf` no longer loads into the dongles (§5.6, §5.11 conf layering). `config/dual_mode_dongle.conf` repeats what they need from it (keyboard name, `ZMK_DUAL_MODE`, HKRO, USB wake, TX power). `CONFIG_ZMK_DISPLAY=y` no longer reaches the dongles, so `corne_dongle_nice_nano.conf` and term SPEC I3 went away.
- `build.yaml` targets and the term-screen build (term SPEC §2) use `dual_mode_dongle`.

### 11.3 Stage 3: for other people

- README in the module: what it does, supported boards, how to add it to a config, how to add a board layout, flashing and recovery.
- CI in the module repo: host tests, the stub, and a build of an example config.
- The general design moves from this file into the module's `docs/`. This file keeps the Corne-specific parts (hardware, sizes, pairing notes).

## 12. Old section numbers

Code comments still say `SPEC §…` with zmk-config's numbering:

| zmk-config SPEC | Here |
| --- | --- |
| §2 (D2a, D3, D5–D7), §11 (M1–M6) | §1 |
| §5.1 | §2 |
| §5.2 | §3 |
| §5.3 | §4 |
| §5.4 | §5 |
| §5.5 | §6 |
| §5.6, §5.7 (hand-off) | §7 |
| §5.10 (C7a) | §8 |
| §6.1 | §9 |
| §11 | §11 |
