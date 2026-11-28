#!/bin/bash
# Regenerates web/knomi/firmware/ (firmware + sprites) for the Knomi web installer.
# Usage: bash tools/build_knomi_web.sh   (from the Catch151 folder, the sketch)
set -e
cd "$(dirname "$0")/.."
FQBN="esp32:esp32:esp32s3:CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"
B=build-knomi
OUT=web/knomi/firmware

arduino-cli compile --fqbn "$FQBN" --output-dir "$B" \
  --build-property "compiler.cpp.extra_flags=-DBOARD_KNOMI_V2" \
  --build-property "compiler.c.extra_flags=-DBOARD_KNOMI_V2" .
bash tools/check_board_elf.sh "$B/Catch151.ino.elf"
python3 -I tools/pack_flash.py "$B/sprites.tpkz"

mkdir -p "$OUT"
cp "$B/Catch151.ino.bootloader.bin" "$OUT/bootloader.bin"
cp "$B/Catch151.ino.partitions.bin" "$OUT/partitions.bin"
DATA=$(arduino-cli config get directories.data)
cp "$(ls "$DATA"/packages/esp32/hardware/esp32/*/tools/partitions/boot_app0.bin | tail -1)" "$OUT/boot_app0.bin"
cp "$B/Catch151.ino.bin" "$OUT/firmware.bin"
cp "$B/sprites.tpkz" "$OUT/sprites.bin"
du -ch "$OUT"/*.bin | tail -1

# what Knomis read for Wi-Fi updates (ota.h): the version, the firmware's size and sha256 (it only boots once it's that
# one) and the sprites' (downloaded again only when they changed), signed (tools/sign_update_json.sh): a Knomi takes
# nothing from an update.json whose signature doesn't check out
VER=$(sed -n 's/^#define FW_VERSION "\(.*\)"/\1/p' Catch151.ino)
FSIZE=$(wc -c < "$OUT/firmware.bin" | tr -d ' ')
FSHA=$(shasum -a 256 "$OUT/firmware.bin" | cut -d' ' -f1)
SIZE=$(wc -c < "$OUT/sprites.bin" | tr -d ' ')
SHA=$(shasum -a 256 "$OUT/sprites.bin" | cut -d' ' -f1)
printf '{\n  "version": "%s",\n  "firmware_size": %s,\n  "firmware_sha256": "%s",\n  "sprites_size": %s,\n  "sprites_sha256": "%s"\n}\n' \
  "$VER" "$FSIZE" "$FSHA" "$SIZE" "$SHA" > web/knomi/update.json
zsh tools/sign_update_json.sh web/knomi/update.json
sed -i.bak "s/\"version\": \"[^\"]*\"/\"version\": \"$VER-knomi\"/" web/knomi/manifest.json && rm web/knomi/manifest.json.bak
echo "update.json: v$VER"
