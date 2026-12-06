#!/bin/zsh
# Berry Defend's test copy of Catch 151 for Mac, apart from the real app: its own save folder, its own buddy port (it
# never visits the real pets), and another bundle id. It opens on Berry Defend's card with a Charmander. The test state
# isn't saved (NOSAVE): each launch starts the same.
#   tools/rushdefend_test.sh            Charmander
#   tools/rushdefend_test.sh 95         an Onix (any dex number: a big one is drawn no taller than 64 px)
# Left and right to walk (or click and hold to one side); it attacks by itself. Space, or a click on the badge by the
# hearts, lets the special go once it glows. The Terminal window takes console commands too:
#   RDBOT        it plays by itself (again: stops)
#   RDFULL       the badge full now
#   RDWAVE 8     wave 8 next, now (the hard part)
#   RDTYPES n    the matchups from the next game: 0 off, 1 full, 2 only the good side (the default)
#   RUSHDEFEND   a new game
#   GAMES        the Games menu
# Close it with its menu (the Poke Ball) or Cmd-Q.
set -e
cd "${0:A:h}/.."
SRC=build/mac/PokeMacGochi.app
APP=build/mac/RushDefendTest.app
if [[ ! -d $SRC || -n "$(find src host mac Catch151.ino -newer $SRC/Contents/MacOS/PokeMacGochi -print -quit)" ]]; then
  mac/build_app.sh
fi
if [[ ! -d $APP || $SRC/Contents/MacOS/PokeMacGochi -nt $APP/Contents/MacOS/PokeMacGochi ]]; then
  rm -rf $APP && cp -R $SRC $APP
  /usr/libexec/PlistBuddy -c 'Set :CFBundleIdentifier tv.dsrp.pokemacgochi.rushdefendtest' $APP/Contents/Info.plist
  /usr/libexec/PlistBuddy -c 'Set :CFBundleName Berry Defend Test' $APP/Contents/Info.plist
  codesign --force --deep --sign - $APP 2>/dev/null
fi
SAVE="$HOME/Library/Application Support/PokeMacGochi-RushDefendTest"
mkdir -p "$SAVE"
seed() {
  echo NOSAVE
  echo "TOWERPET ${1:-4} 25 30 10 30"  # a Charmander (or the dex given), level 25
  echo "NEEDS 90 90 90 90"
  echo RUSHDEFEND
}
{ sleep 2; seed "$1"; cat; } |
  POKEMACGOCHI_SAVE_DIR="$SAVE" POKEMACGOCHI_BUDDY_PORT=47391 $APP/Contents/MacOS/PokeMacGochi --console
