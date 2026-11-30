#!/bin/zsh
# Test copies of Catch 151 for Mac on the save codes' test server (relay/SAVES.md: catch151-saves-test), apart from
# the real app: each has its own save folder and buddy port (it never visits the real pets), no relay, and another
# bundle id. Two at once are two devices:
#   tools/cloud_test.sh        the first ("A")
#   tools/cloud_test.sh B      another, with a save of its own (any name: C, D...)
#   CLOUD_URL=http://127.0.0.1:8787 tools/cloud_test.sh B   on a local server instead (wrangler dev, SAVES.md)
# In A: Settings (hold your Pokemon), then the page before About, SAVE CODE: its three words. In B: LOAD A GAME there
# (or under the four starters on a new copy) and type them. A goes back to the starters. The Terminal window takes the
# game's console commands too: CLOUD opens that page.
# Close a copy with its menu (the Poke Ball) or Cmd-Q: that sends its last minutes, as the real app does.
# Run it in a Terminal window or tab of its own: it runs until it's closed.
set -e
cd "${0:A:h}/.."
NAME=${1:-A}
SRC=build/mac/PokeMacGochi.app
APP=build/mac/CloudTest-$NAME.app  # an app of its own each: starting B never replaces the one A is running from
if [[ ! -d $SRC || -n "$(find src host mac Catch151.ino -newer $SRC/Contents/MacOS/PokeMacGochi -print -quit)" ]]; then
  arch -arm64 zsh mac/build_app.sh
fi
if [[ ! -d $APP || $SRC/Contents/MacOS/PokeMacGochi -nt $APP/Contents/MacOS/PokeMacGochi ]]; then
  rm -rf $APP && cp -R $SRC $APP
  /usr/libexec/PlistBuddy -c "Set :CFBundleIdentifier tv.dsrp.pokemacgochi.cloudtest.${NAME:l}" $APP/Contents/Info.plist
  /usr/libexec/PlistBuddy -c "Set :CFBundleName Cloud Test $NAME" $APP/Contents/Info.plist
  codesign --force --deep --sign - $APP 2>/dev/null
fi
SAVE="$HOME/Library/Application Support/PokeMacGochi-CloudTest-$NAME"
mkdir -p "$SAVE"
PORT=47391  # a buddy port of its own, never the real 47115 (the test copies' usual one for A, others beside it)
[[ $NAME != A ]] && PORT=$((47393 + 2 * ($(printf '%d' "'$NAME") % 16)))
POKEMACGOCHI_SAVE_DIR="$SAVE" POKEMACGOCHI_BUDDY_PORT=$PORT POKEMACGOCHI_RELAY=0 \
  POKEMACGOCHI_CLOUD_URL=${CLOUD_URL:-https://catch151-saves-test.fedor-dd0.workers.dev} \
  $APP/Contents/MacOS/PokeMacGochi --console
