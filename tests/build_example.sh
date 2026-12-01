#!/usr/bin/env bash
# Build one example config end to end (PLAN 6.9): every image in its
# build.yaml, then the stub, then pack the switching part's two images.
#
# Usage: tests/build_example.sh <example dir> <west workspace> <out dir>
#   <example dir>     e.g. tests/examples/corne (holds build.yaml and config/)
#   <west workspace>  a workspace where `west update` fetched the example's
#                     west.yml (zmk/ and the other projects inside it)
#   <out dir>         build folders go in <out>/build, firmware in <out>/firmware
#
# Needs west, python3 with PyYAML and intelhex, and ZEPHYR_SDK_INSTALL_DIR.
# The switching part's images must have artifact names ending in _central and
# _peripheral; the packed files are named after the shared prefix plus "dual"
# (corne_left_dual_central -> corne_left_dual.uf2).
set -euo pipefail

example=$(realpath "$1")
ws=$(realpath "$2")
mkdir -p "$3"
out=$(realpath "$3")
root=$(realpath "$(dirname "$0")/..")
sdk="${ZEPHYR_SDK_INSTALL_DIR:?set ZEPHYR_SDK_INSTALL_DIR}"
fw="$out/firmware"
mkdir -p "$fw"

# This checkout, then every project in the example's west.yml except zmk and
# zephyr (those come in through zmk/app).
modules="$root"
for p in $(python3 -c '
import sys, yaml
m = yaml.safe_load(open(sys.argv[1]))["manifest"]
print(" ".join(p.get("path", p["name"]) for p in m["projects"] if p["name"] not in ("zmk", "zephyr")))
' "$example/config/west.yml"); do
  modules="$modules;$ws/$p"
done

# board|shield|artifact name, one line per build.yaml entry
mapfile -t entries < <(python3 -c '
import sys, yaml
for e in yaml.safe_load(open(sys.argv[1]))["include"]:
    board, shield = e["board"], e.get("shield", "")
    name = e.get("artifact-name") or "-".join(
        x for x in (shield.replace(" ", "+"), board.split("/")[0]) if x)
    print(f"{board}|{shield}|{name}")
' "$example/build.yaml")

central="" peripheral="" layout=""
for entry in "${entries[@]}"; do
  IFS='|' read -r board shield name <<<"$entry"
  echo "=== $name ($board, $shield)"
  bdir="$out/build/$name"
  (cd "$ws" && west build -p -s zmk/app -d "$bdir" -b "$board" -- \
    -DSHIELD="${shield// /;}" \
    -DZMK_CONFIG="$example/config" \
    -DZMK_EXTRA_MODULES="$modules")
  case $name in
    *_central) central="$bdir/zephyr/zmk.hex"; pack_name=${name%_central}; layout=${board%%/*} ;;
    *_peripheral) peripheral="$bdir/zephyr/zmk.hex" ;;
    *) cp "$bdir/zephyr/zmk.uf2" "$fw/$name.uf2" ;;
  esac
done

[[ -n $central && -n $peripheral ]] || { echo "no *_central / *_peripheral pair in $example/build.yaml" >&2; exit 1; }

"$root/scripts/build_stub.sh" "$sdk/arm-zephyr-eabi/bin/arm-zephyr-eabi" "$root" "$out/build/stub" "$layout"
python3 -I "$root/scripts/pack.py" \
  --board "$layout" \
  --name "$pack_name" \
  --stub "$out/build/stub/stub.hex" \
  --central "$central" \
  --peripheral "$peripheral" \
  --work-dir "$out/build/pack" \
  --out-dir "$fw"
ls -l "$fw"
