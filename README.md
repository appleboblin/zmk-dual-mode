# zmk-dual-mode

A ZMK module that switches a keyboard between two modes with one key, without reflashing:

- **Standalone:** the keyboard talks to the computer itself, over Bluetooth or USB, as usual.
- **Dongle mode:** a dongle plugged into the computer runs the keymap and sends keys over USB; the keyboard is its peripheral.

It works with split keyboards (one half switches; the other half follows) and with keyboards that aren't split (the whole keyboard switches). The dongle can be any ZMK board with Bluetooth.

**Split keyboards also need [zmk-multi-dongle](https://github.com/kristijanribaric/zmk-multi-dongle)** on the other half, so it can stay paired with both centrals ([below](#the-other-half-split-keyboards)). Keyboards that aren't split don't.

## How it works

The part that switches (one half of a split keyboard, or a whole non-split keyboard) holds two ordinary ZMK firmwares side by side in flash, plus a small boot stub:

| Image | Role |
| --- | --- |
| standalone | the normal firmware: a split central, or a plain keyboard |
| dongle mode | a split peripheral of the dongle |

At power-on the stub reads a saved mode, checks the chosen image's CRC and starts it. `&dual_mode` flips the saved mode and reboots. A packer script joins the stub and both images into one UF2 file.

The design, the flash layout and the reasoning are in [`docs/SPEC.md`](docs/SPEC.md).

## Supported boards

The part that switches needs an nRF52840 with the **Adafruit nRF52 UF2 bootloader 0.7.0 or newer** (older versions can't write the upper part of flash; see below). One flash layout serves every such board. The only thing that differs is the board's **app start**, where the bootloader starts the firmware; the stub and the packer need it, and know these boards by name:

| Board | ZMK board | App start |
| --- | --- | --- |
| nice!nano v2 and its clones (SuperMini, Pro Micro nRF52840) | `nice_nano//zmk` | `0x26000` |
| nRFMicro, Puchi-BLE, BlueMicro840, Mikoto, nRF52840 M.2 | `nrfmicro`, `puchi_ble`, `bluemicro840`, `mikoto`, `nrf52840_m2` | `0x26000` |
| Seeed XIAO nRF52840 | `xiao_ble//zmk` | `0x27000` |

Any other nRF52840 board with this bootloader works too: pass its app start instead of the name ([Other boards](#other-boards)).

Each image gets 396 KiB (standalone) and 352 KiB (dongle mode); the build fails if one doesn't fit.

The dongle and, on a split keyboard, the other half run normal ZMK images and can be any board.

**Check the bootloader first.** Double-tap reset on the part that switches and open `INFO_UF2.TXT` on the drive that appears. If it's older than 0.7.0, update it with the drag-and-drop `update-<board>_bootloader-<version>_nosd.uf2` from [Adafruit_nRF52_Bootloader releases](https://github.com/adafruit/Adafruit_nRF52_Bootloader/releases), then reflash the firmware.

Tested on hardware: a Corne with nice!nano halves and a nice!nano dongle. Non-split keyboards and a XIAO as the part that switches are build-tested only (CI).

## Adding it to your config

Complete working configs are in [`tests/examples/`](tests/examples/): a split Corne on nice!nano and a non-split Hummingbird on XIAO. CI builds and packs both. The steps below use the Corne.

### `config/west.yml`

```yaml
manifest:
  remotes:
    - name: zmkfirmware
      url-base: https://github.com/zmkfirmware
    - name: appleboblin
      url-base: https://github.com/appleboblin
  projects:
    - name: zmk
      remote: zmkfirmware
      revision: main   # better: a pinned commit
      import: app/west.yml
    - name: zmk-dual-mode
      remote: appleboblin
      revision: main   # or a commit
    # Split keyboards: required, lets the other half bond with two centrals
    - name: zmk-multi-dongle
      remote: appleboblin
      revision: main
  self:
    path: config
```

### `build.yaml`

The part that switches is built twice, once per image, with one of this module's shields added. Give these two an `artifact-name` ending in `_central` and `_peripheral`; they are inputs for the packer and don't boot on their own.

```yaml
include:
  - board: nice_nano//zmk
    shield: corne_left dual_mode_standalone
    artifact-name: corne_left_dual_central
  - board: nice_nano//zmk
    shield: corne_left dual_mode_peripheral
    artifact-name: corne_left_dual_peripheral
  - board: nice_nano//zmk
    shield: corne_right
  - board: nice_nano//zmk
    shield: dual_mode_dongle
```

Other shields (a display, for example) go after the keyboard's, as usual. The right half and the dongle are normal builds.

### The dongle

`dual_mode_dongle` is a shield with no keys of its own. Your config gives it the keyboard's layout, keymap and settings, in three files named after the shield:

- `config/dual_mode_dongle.overlay`: the keyboard's matrix transform and physical layout, copied from the keyboard's shield without its kscan (see the examples).
- `config/dual_mode_dongle.keymap`: usually just `#include "corne.keymap"`.
- `config/dual_mode_dongle.conf`: `CONFIG_ZMK_DUAL_MODE=y`, the keyboard's name, and anything else from the keyboard's `.conf` the dongle needs (the dongle doesn't load `corne.conf`, because its shield name doesn't start with `corne`).

The shield's defaults: split central with 2 peripherals, sleep off, battery levels fetched from the halves. A keyboard that isn't split sets `CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS=1`.

### Showing or hiding the dongle in Bluetooth lists

The dongle sends keys over USB, so by default it's hidden: computers and phones can't find it or connect to it over Bluetooth. This doesn't affect its connection to the keyboard.

To show it, add this to `config/dual_mode_dongle.conf`:

```
CONFIG_ZMK_DUAL_MODE_DONGLE_ADVERTISING=y
```

To hide it again, remove the line or set it to `n`. Either way, rebuild and flash only the dongle.

### The keymap

Every image compiles the keymap, so every keyboard image needs `CONFIG_ZMK_DUAL_MODE=y` (in `corne.conf`) and the keymap needs:

```dts
#include <behaviors/dual_mode.dtsi>

/ {
    dual_mode_config: dual_mode_config {
        compatible = "zmk,dual-mode";
        override-key-position = <0>;   // held at power-on: force standalone
        override-hold-ms = <500>;      // optional, default 500
        // Split keyboards: the switching half's key positions. Optional; when
        // set, the build fails if the override key isn't one of them.
        switching-positions = <0 1 2 3 4 5 12 13 14 15 16 17 24 25 26 27 28 29 36 37 38>;
    };
};
```

Don't label the node `dual_mode`; that label is the behavior's. Then put `&dual_mode` on a key, typically on a system layer. It works from any key on either half, and from a combo.

### The other half (split keyboards)

The other half has to stay paired with two centrals: the switching half in standalone mode, and the dongle in dongle mode. Stock ZMK can't do that: a split peripheral keeps one pairing and reconnects only to that central, so without help the other half would stay with whichever it paired with first, and every mode switch would need `settings_reset` on it and a fresh pairing.

[zmk-multi-dongle](https://github.com/kristijanribaric/zmk-multi-dongle) is **required** for this. With it in `west.yml` (above), add to `config/corne_right.conf`:

```
CONFIG_ZMK_SPLIT_BLE_ANY_CENTRAL=y
CONFIG_BT_MAX_PAIRED=2
```

Raise `CONFIG_BT_MAX_PAIRED` by one for each extra dongle. The switching half's dongle-mode image needs neither setting with one dongle; with more, give it `CONFIG_ZMK_SPLIT_BLE_ANY_CENTRAL=y` and `CONFIG_BT_MAX_PAIRED` = the number of dongles.

## Packing

The packer joins the stub and both images. It needs Python 3 with `intelhex` and the Zephyr SDK's ARM toolchain (both are in ZMK's build container).

```sh
zmk-dual-mode/scripts/build_stub.sh "$ZEPHYR_SDK_INSTALL_DIR/arm-zephyr-eabi/bin/arm-zephyr-eabi" \
  zmk-dual-mode build/stub nice_nano
python3 zmk-dual-mode/scripts/pack.py --board nice_nano --name corne_left_dual \
  --stub build/stub/stub.hex \
  --central firmware/corne_left_dual_central.uf2 \
  --peripheral firmware/corne_left_dual_peripheral.uf2 \
  --work-dir build/pack --out-dir firmware
```

It writes two files:

| File | Use |
| --- | --- |
| `corne_left_dual_init.uf2` | first install, or reset: clears the switching part's bonds and starts in standalone |
| `corne_left_dual.uf2` | updates: keeps the current mode and the bonds |

The packer refuses a layout that doesn't match the board's overlay and anything above the bootloader's write limit.

In GitHub Actions, ZMK's reusable workflow can't run extra steps, so add a job after it that downloads the `firmware` artifact, checks out this module, runs the two commands above and uploads the result. [`tests/build_example.sh`](tests/build_example.sh) and [`.github/workflows/ci.yml`](.github/workflows/ci.yml) do the whole thing for the examples; [appleboblin/zmk-config](https://github.com/appleboblin/zmk-config/blob/main/.github/workflows/build.yml) has a `pack-left` job you can copy.

## Flashing

1. Check the switching part's bootloader (0.7.0 or newer, above).
2. Flash the dongle and, on a split keyboard, the other half, as usual. If the other half was bonded before, flash `settings_reset` to it first.
3. Flash `corne_left_dual_init.uf2` to the switching part. It starts in standalone with no bonds; a split keyboard's halves pair as usual.
4. Press `&dual_mode`. The switching part reboots into dongle mode; plug in the dongle and the keyboard pairs with it. On a split keyboard the other half pairs with the dongle too.

After that, `&dual_mode` switches back and forth. When it's pressed in dongle mode, the dongle drops its connections for 15 s (`CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S`), so the other half joins the rebooted standalone half instead of staying on the dongle.

Later updates: flash `corne_left_dual.uf2`; the mode and the bonds stay.

**Never flash `settings_reset` to the switching part.** It overwrites the stub and clears only one of the two images' settings. Use `corne_left_dual_init.uf2` instead.

## Power-on override

Hold the override key while powering on the switching part (or within 2 s of it) for `override-hold-ms`, and it starts in standalone, whatever the saved mode. Use it when the dongle is missing or broken. The key is read by the switching part itself, so it has to be one of its own keys.

## Recovery

| Problem | Fix |
| --- | --- |
| Stuck in dongle mode with no dongle | power-on override |
| Bad pairing on the switching part | flash `<name>_init.uf2` and pair again |
| Bad pairing on the other half or the dongle | flash `settings_reset` to it and pair again |
| Saved mode lost or corrupted | nothing: the stub then starts standalone |
| Firmware doesn't start | double-tap reset always reaches the bootloader; flash `<name>_init.uf2` |
| Going back to a single firmware | flash the keyboard's normal UF2; it overwrites the stub |

### Checking the saved mode

The saved mode is a 4 KiB flash page used as a log: each switch adds one 8-byte record, and the page is erased only after 512 switches, to spare the flash. You can read the page back from the bootloader without changing anything:

1. Double-tap reset on the switching part. The bootloader drive's `CURRENT.UF2` is a copy of its flash; copy it somewhere (e.g. `before.uf2`), then press reset once to leave the bootloader.
2. Switch modes a few times with `&dual_mode` (in dongle mode the dongle has to be plugged in), letting it reboot each time.
3. Copy `CURRENT.UF2` again (`after.uf2`) and read both:

```sh
python3 zmk-dual-mode/scripts/dump_mode.py before.uf2
python3 zmk-dual-mode/scripts/dump_mode.py after.uf2
```

Each switch should add one used slot, alternating between `STANDALONE` and `DONGLE`, and the last one is the current mode. For example, three switches from dongle mode:

```
slot   0: DMOD DONGLE
slot   1: DMOD STANDALONE
slot   2: DMOD DONGLE
slot   3: DMOD STANDALONE
4 used slots
```

## Options (`.conf`)

| Option | Default | |
| --- | --- | --- |
| `CONFIG_ZMK_DUAL_MODE` | `n` | turn the module on |
| `CONFIG_ZMK_DUAL_MODE_OVERRIDE_WINDOW_MS` | `2000` | how long after power-on the override key is read |
| `CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S` | `15` | how long the dongle stays off after `&dual_mode` |
| `CONFIG_ZMK_DUAL_MODE_DONGLE_ADVERTISING` | `n` | let computers find and pair with the dongle over Bluetooth, not just USB |
| `CONFIG_ZMK_DUAL_MODE_LAYER_RELAY` | `y` on the dongle | send the active layer to the peripherals on every change |
| `CONFIG_ZMK_DUAL_MODE_LAYER_DISPLAY` | `n` | on a peripheral: receive the dongle's active layer, for a screen that shows it (e.g. nice-view-art) |

## Other boards

Any nRF52840 board with the Adafruit UF2 bootloader works without changes here, as long as its ZMK devicetree has a `code_partition` and a `storage_partition` at `0xEC000` (all such boards in ZMK do). Find its app start, the first number in `code_partition`'s `reg` in the board's `.dts` (e.g. `reg = <0x00026000 0x000c6000>` → `0x26000`), and pass it in place of the board name:

```sh
zmk-dual-mode/scripts/build_stub.sh <toolchain prefix> zmk-dual-mode build/stub 0x26000
python3 zmk-dual-mode/scripts/pack.py --app-start 0x26000 --name … (the rest as above)
```

A wrong address doesn't damage anything, but the board won't start (or the copy never finishes); double-tap reset and flash a file packed with the right one. The packer refuses a stub built for a different address than the one it's given. A pull request adding the board to `scripts/boards.txt` is welcome.

Boards that start at `0x1000` (MCUboot, or no SoftDevice) aren't supported.

### Moving from an older version

Before December 2026 the nice!nano layout sat 4 KiB lower. After updating the module, flash `<name>_init.uf2` once (not the update file) and pair the switching part again; the XIAO layout didn't change.

## Credits and licence

- [zmk-multi-dongle](https://github.com/kristijanribaric/zmk-multi-dongle) by Kristijan Ribarić, for the other half's two bonds.
- The [Adafruit nRF52 bootloader](https://github.com/adafruit/Adafruit_nRF52_Bootloader), whose UF2 handling this layout is built around.

MIT, see [`LICENSE`](LICENSE).
