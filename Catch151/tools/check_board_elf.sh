#!/bin/bash
# Checks a board build's .elf (the Knomi's or the XL's): the game's own verifyRollbackLater() must be the one linked
# (src/ota_update.cpp, extern "C"), not the core's weak default. With the core's, every update is marked good the
# moment it starts, so one that fails as it starts never rolls back (so it was until 2.2.23).
# Usage: bash tools/check_board_elf.sh build-knomi/Catch151.ino.elf   (build_knomi_web.sh, build_ws21.sh and CI run it)
set -e
ELF=$1
[[ -f "$ELF" ]] || { echo "check_board_elf: no $ELF" >&2; exit 1; }
DATA=$(arduino-cli config get directories.data)
NM=$(find "$DATA/packages/esp32/tools" -name xtensa-esp32s3-elf-nm -type f 2>/dev/null | sort | tail -1)
[[ -x "$NM" ]] || { echo "check_board_elf: xtensa-esp32s3-elf-nm not found under $DATA" >&2; exit 1; }
if ! "$NM" "$ELF" | grep -q ' T verifyRollbackLater$'; then
  echo "$ELF: verifyRollbackLater() isn't the game's: the core's would mark every update good as it starts" >&2
  exit 1
fi
echo "check_board_elf: $ELF waits to be confirmed (verifyRollbackLater is the game's)"
