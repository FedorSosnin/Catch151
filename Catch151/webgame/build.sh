#!/bin/zsh
# Builds Catch 151 for Web into web/play/ (published with the web installers by GitHub Pages):
# the game compiled to WebAssembly with the host layer, the Knomi's compressed sprite pack
# (1.2 MB instead of the 40 MB folder) and the CJK fonts. Needs Emscripten (brew install emscripten).
#   webgame/build.sh
#   WEB_OUT=/some/folder webgame/build.sh    somewhere that isn't published
#   WEB_TEST=1 webgame/build.sh              a test copy in build/webtest (never published): no cloud save, no relay,
#                                            and a bar on top that sets up the game under test (webgame/test_bar.html),
#                                            nothing saved (NOSAVE). Serve it on this computer's network to try it on a
#                                            phone: python3 -m http.server 8151 --bind 0.0.0.0 --directory build/webtest
set -e
cd "${0:A:h}/.."
TEST=${WEB_TEST:-}
if [[ -n $TEST ]]; then OUT=${WEB_OUT:-build/webtest}; else OUT=${WEB_OUT:-web/play}; fi
EXTRA=()
EXPORTS=""
if [[ -n $TEST ]]; then EXTRA=(-DWEB_TEST); EXPORTS=",_webConsole"; fi
B=build/web
rm -rf $B/res
mkdir -p $OUT $B/res/fonts
python3 -I tools/pack_flash.py $B/res/sprites.tpkz >/dev/null
cp host/fonts/*.u8g2 $B/res/fonts/
python3 -I host/gen_sketch_unit.py Catch151.ino $B/sketch_unit.cpp

em++ -std=c++17 -O2 -DBOARD_HOST -DBOARD_KNOMI_V2 $EXTRA -I host -I host/shim -I . -I src \
  webgame/main.cpp \
  host/host_canvas.cpp host/host_prefs.cpp host/host_cloud.cpp host/host_runtime.cpp host/host_board.cpp host/host_buddy.cpp host/host_audio.cpp \
  src/pet.cpp src/i18n.cpp src/cloud.cpp src/sdmon.cpp src/ota_update.cpp $B/sketch_unit.cpp \
  -sUSE_ZLIB=1 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -lidbfs.js \
  -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_webCloudDone,_webCloudPause,_webCloudPush,_webStart,_webFrame,_webPointer,_webHover,_webHoverAt,_webTilt,_webArrows,_webButton,_webTyping,_webTypeKey,_webSave,_webSoundOn,_webSetSound,_webMusicLevel,_webSetMusicLevel,_webMusicHidden,_webAudio,_webAudioRate,_webTiltSensor,_webRelayUp,_webRelayPeers,_webRelayIn,_webRelayUrl,_webRelayV4Url,_webNetTime,_webAutoUpdate,_webSetAutoUpdate,_webHolidays,_webSetHolidays,_webQuietForUpdate$EXPORTS \
  -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,HEAPU8,HEAP16,UTF8ToString \
  --preload-file $B/res@/res \
  -o $OUT/pokewebgochi.js
# one id for this build: the page asks for its files with it (no mix of old and new from caches),
# and a tab left open compares it with version.json to offer the new version. The page counts too, so
# a change to it alone is a new version
BUILD=$(cat webgame/shell.html $OUT/pokewebgochi.js $OUT/pokewebgochi.wasm $OUT/pokewebgochi.data | shasum | cut -c1-10)
sed "s/__BUILD__/$BUILD/g" webgame/shell.html > $OUT/index.html
if [[ -n $TEST ]]; then  # the test copy: no relay, and its bar, started with the game
  python3 -I - "$OUT/index.html" webgame/test_bar.html <<'PY'
import sys
page, bar = sys.argv[1], open(sys.argv[2]).read()
s = open(page).read()
for a, b in (("const relayAllowed = ", "const relayAllowed = false && "), ("    Module._webStart();\n", "    Module._webStart();\n    if (window.testStart) testStart();\n"),
             ("</body>", bar + "</body>")):
    assert s.count(a) == 1, a
    s = s.replace(a, b)
open(page, "w").write(s)
PY
fi
printf '{"build":"%s"}\n' "$BUILD" > $OUT/version.json
cp webgame/assets/* $OUT/  # icons, the shared-link preview, the home-screen manifest
du -ch $OUT/* | tail -1
