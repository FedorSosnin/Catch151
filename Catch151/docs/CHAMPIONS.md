# The Lv 100 Club: keep every Pokémon you raise, and the Pokédex's marks

Built from the mockups Fedor approved on 2026-11-29 ("Yes and sent to main for a full build and test of this"; the
lv100-mockup branch, rounds 1 to 13). Code: `src/pet.h`/`src/pet.cpp` (the rules and the kept list), `src/champions_v2.h`
(the screens), with hooks in `Catch151.ino`, `src/starter_v2.h` (the pick) and `src/slide_v2.h`. Tests: `test/test_pet.cpp`
(`club`, `clubflash`).

Fedor asked for:
- "A way to keep all of your pokemon that you have raised to lvl 100 ... if you raise a pikachu and then raise another
  char but want to go back to your pikachu, it should let you swap back without having to raise the pikachu again."
- "A way to see that the pokemon has been raised to 100 in the pokedex. So each one would have something to show a
  shiny, something to show 1,2 or 3 stars, and then that its been leveled to 100."

## What the player sees

Round 9 (Fedor: "go back to the buttons that we had, and that way we don't have to press and hold on the Pokemon to
send them back. You would just be able to open your Pokedex, choose any Pokemon you want there, and either hit raise or
swap if they already have a level"). The buttons open up once your first Pokemon reaches a level, with a message that
explains them ("You would only be able to see those buttons once their original starter Pokemon reaches a certain
level ... they should get a whole message ... kind of like the rules to the game, and it should explain briefly"), at
3 days old ("I think 72 hours. 3 Days").

1. **For the first 3 days** you raise your first Pokémon, as today. The Pokédex has its marks but no buttons. Holding
   your Pokémon still asks, with nothing lost (Fedor: "they would go to the pokedex and youd pick another starter";
   `lv100-6-first-3-days.png`): "Send CHARMANDER to your Pokedex? It keeps its level. Then pick a
   new one." **SEND** (blue) or **KEEP**. SEND catches it into a Poké Ball (three shakes, click): "Sent to the Pokedex!
   It waits at Lv.23." Then "Choose your Pokemon", as today: CHARMANDER first with its LV23 tag (choosing it brings it
   back at 23), then the four starters (the first forms you've caught, once a Pokémon of yours has been 3 days old). The
   goodbye's gold button is gone, since no one leaves now.
2. **The message, at 3 days old**: 72 hours (Lv 73) after your first Pokémon came, on the home, the
   game dimmed under it as under a game's how-to card, two pages ("there can be a button that says next and it takes
   you to a second message that says you can keep raising to 100 to reach lv 100 club or switch now and give an option
   for keep or pick new"):
   - **HOW IT WORKS**: "SPARKY is 3 days old! Now, in your Pokedex:", the two buttons as they look, RAISE "a new one,
     Lv.1" and SWAP "one you raised", and "Each one keeps its level while it waits." NEXT.
   - Under the club's gold board, **LV 100 CLUB**: SPARKY with its marks (stars, a grey LV73 tag), "Keep raising SPARKY
     to Lv.100 to join the Lv 100 Club, or pick a new one now." **KEEP** (green): it stays with you. **PICK NEW**
     (blue): the Pokédex opens, where RAISE is. Either way the buttons are there from now on, and holding your Pokémon
   no longer asks: the Pokédex's buttons do it.
3. **The Pokédex's marks, in the corners** ("A. Corners. Gives the starts space"):
   - top left, a **level tag** on every Pokémon you've raised: grey **LV23** under 100, gold **100** at 100 (the higher of
     its two forms'). One you've only caught has none ("Pokemon that have never been raised, dont have any tags");
   - top right, a gold **sparkle**: you have it shiny;
   - along the bottom, its **stars**: 1, 2 or 3, only the ones it has ("Lets change it all to lit only").
4. **A Pokémon's page**: each form (regular, shiny) has its own row of marks under it
   (sparkle, stars, level tag), and under that its button ("B under the form"):
   - **SWAP** on a form you raised that waits (any level);
   - **RAISE** on a first form you've caught but never raised;
   - none on the one with you, or on an evolved form you've never raised (a new Pokémon starts as its first form, as
     today).
   A form raised to 100 puts the name on the club's **gold board**. The fact stays (it gives way while a button's
   question is up); the Pokémon are a size smaller for the buttons.
5. **SWAP** (`lv100-swap.gif`): "Swap to SPARKY? Back at Lv.100. CHARMANDER goes to your Pokedex,
   Lv.23." YES or BACK. YES goes home: CHARMANDER is caught into a Poké Ball ("they should get hit with a pokeball as if
   we are catching them"): the catch's ball flies in from you, spinning, it turns red and shrinks into it, the ball
   drops, shakes once and clicks shut with the catch's shine. Then SPARKY's ball is thrown out to where it stood, opens
   in a white flash, and SPARKY grows out of it, white at first, with a heart: "SPARKY is back! CHARMANDER is in your
   Pokedex, at Lv.23."
6. **RAISE** (`lv100-raise.gif`): "Raise a BULBASAUR? It starts at Lv.1. CHARMANDER goes to your
   Pokedex, Lv.23." YES goes home for the same catch, and a new BULBASAUR comes out of the ball (V2 has no egg today):
   "Meet BULBASAUR!"
7. **The Lv 100 Club is the Pokédex's last pages** ("Maybe the champions pages just show up after the
   pokedex. So page 18+"). The Pokédex says "Page 1 of 18"; page 17's right arrow goes on to page 18, under a **gold
   board** with a sheen: **LV 100 CLUB 6**, two light stripes across it and every 2.5 s a bright one sweeping over it,
   its words plain ("The words bold looks worse"). Only the Pokémon raised to 100, as each was kept, 9 a page; a pink
   heart on the one with you . With none yet, the Pokédex has its 17 pages, as today.
8. **A champion's card**: tap one on page 18: its name on the gold board, species and Lv.100, its marks
   and its training, and **SWAP**, with the same question.

9. **When one evolves** (`lv100-7-evolving.png`; Fedor: "If a pokemon evolves its level should be
   set at that point in the pokedex and the new evolution starts at the same level"): you see it evolve as today, and
   nothing more ("We just dont need to do the whole pokedex animation for an evolving pokemon"). The form it was waits
   in the Pokédex at the level it evolved at, and the new form goes on from there; evolved later than it could have been
   (2.4.8, Fedor: "the evolution has to start at the initial evolve level"), from the level it could first have evolved
   at, so a form raised to 100 and then evolved isn't a Lv 100 evolution for nothing. Mocked with SPARKY: PIKACHU evolved
   at Lv 30 (PIKACHU's level in the game), and RAICHU was raised on to 100. The Pokédex shows PIKACHU with LV30 and
   RAICHU with 100; PIKACHU's page has SWAP: "Swap to PIKACHU? Back at Lv.30. RAICHU goes to your Pokedex, Lv.100."
   ("you can go back to pickachu at lvl 25 and continue to play with him"). The question uses species names when
   both forms have the same name.

10. **Evolving again** (`lv100-8-evolve-again.png`; Fedor: "I would hide it, if a player chooses
    to evolve it, then lets have a warning that it would overwrite their current Raichu in their pokedex"): SPARKY back
    as a PIKACHU at Lv 30 could evolve, but a RAICHU at Lv 100 waits. The home's EVOLVE button doesn't come by itself.
    Holding it still shows EVOLVE's box ("Your SPARKY is trying to evolve!"), as after "keep form" today; after the 3
    days that's all holding shows. Tapping EVOLVE asks first: "Evolve SPARKY?", the RAICHU that waits with its 100 tag
    and stars, "Your Lv.100 RAICHU will be replaced." **EVOLVE** (red) or **BACK**.

The battle's own catch has the ball and the shakes; the red shrink into the ball and the white flash out of one are
new. Stars are lit only everywhere: built, `drawStars` itself would stop drawing the grey ones, so the catch, the
trade and the next-Pokémon screens change too.

## The rules (Fedor's answers, 2026-11-29)

- **Every Pokémon you raise is kept, whatever its level** ("I think every pokemon is kept whatever its level"). Sent to
  the Pokédex, it waits there with its level. Only the one with you grows.
- **No one leaves** ("It can be let go, but it just goes back to the pokedex. No pokemon should fully disappear"): SWAP
  and RAISE send the one with you back to the Pokédex, and so does the hold's SEND in the first 3 days; there's no
  goodbye any more.
- **The buttons open up once**, when your first Pokémon is 3 days old (72 hours, Lv 73), with the message. They stay
  open from then on, whoever is with you. (If your first one ran away before then, the next one to reach 3 days opens
  them.)
- **Only the 100s are in the Lv 100 Club.** The others wait as regular Pokémon in the Pokédex, with a level tag.
- **One per form** ("Probably one per form? However, if you kept a pickachu for example, instead of evolving to Raichu,
  the pikachu is the champion"): a Pokémon is kept as the form it is. Regular and shiny are two forms. Two of the same
  form ("Yes, both situations sound right"):
  - choosing a form that already waits brings that one back, not a second one (so "Choose your Pokemon" lists it once,
    with its tag);
  - evolving keeps the form it was, at that level ("It should work like that for all pokemon with evolutions"):
    CHARMANDER at 16, then CHARMELEON at 36, while CHARIZARD goes on;
  - one that comes back and could evolve again into a form that already waits doesn't offer EVOLVE by itself ("I
    would hide it"); if the player evolves it anyway (holding, EVOLVE), a warning says the one that waits will be
    replaced, and on EVOLVE it is: the new one is that form's, at its own level. So there's never two of a form.
- **What comes back with it:** everything that made it yours. Its form, shiny, stars (its genes), ATK, DEF and SPD
  training, name, bond, favourite berry found, battle wins, the days you've had it, and its level.
- **While it waits:** it rests. It doesn't age, nothing drops, it can't run away. **When it comes back:** it's happy to
  be back (joy full), and takes over food, energy and hygiene as they are, with any mess on the floor. Those bars are
  yours, not the Pokémon's, so changing who's with you never refills them. This was "It can comeback full" at first; Fedor, after
  2.2.24: "people can game getting energy by switching out their Pokemon and switching it back in ... the energy, the
  hunger, and the hygiene, I think that should stay regardless of whichever Pokemon you switch to", and "Keep joy
  refilling". RAISE and SEND keep them too, or RAISE then SWAP back would refill them (a new one starts at joy 80).
- **The 100 tag** goes only on the form it reached 100 at ("Only on the form it reached 100 at").
- **No nudge:** the old goodbye's gold button ("BLAZE wants to tell you...") is replaced by the message ("a whole
  message, not just the little thing that says that the Pokemon wants to go").
- **A runaway** (proposed): it goes back to the Pokédex too, as a caught form, and you choose your next one as today
  (with nobody on the home, there's no one to swap from).
- **Medals:** each Pokémon still counts once toward the Level 100 medals. Choosing it again doesn't count it again.
- **Trading:** a Pokémon kept with its level isn't traded; trading a form away doesn't take its 100 tag.
- **Old saves:** nothing is lost. The Pokémon raised before this weren't kept by the game, so only the one you have now
  gets a tag (and joins the club if it's 100). The count and the medals stay as they are.

## How it's built

- **The kept list** (`Pet::kept`, `KeptMon`): one per form (regular and shiny are two), 302 at most, in dex order. A kept
  one is everything `hatch` starts over for a new one: species, shiny, genes (its stars), ATK/DEF/SPD training, nick,
  bond, weight, berry found, care mistakes, moves seen, battle wins, good-care minutes, the day it came, its age (its
  level), "keep form", and whether it's counted at 100. While it waits nothing about it changes (it rests); `keptRestore`
  brings it back with joy full, leaving food, energy, hygiene and the floor as they are (so do `raiseNew` and `sendToDex`'s `newEgg(true)`).
- **SWAP** (`swapTo`), **RAISE** (`raiseNew`, a new one of a caught first form, in that form's stars' band),
  **SEND** (`sendToDex`, the first 3 days, then the pick), **evolving** (`evolve` keeps the form it was first; into a
  form that waits, that one is replaced: `evolveTarget` chooses Eevee's branch once, preferring one missing from the
  Pokédex, then one that doesn't wait), **the pick** (`pickAt`, `choosePick`: the kept ones first, then the four
  starters until a Pokémon of yours is 3 days old, or the first forms caught after).
- **The buttons open** (`lvOpen`, saved) the first time the one with you is 72 hours old (`checkOpen`, from the minute's
  tick and from time away), with the message (`lvMsg`, saved until it's answered). They also open the Pokédex pick
  (`pickOk`), which a goodbye used to.
- **The goodbye is gone** (`canFarewellNow`, `wantFarewellButton`, `startFarewell`, `release`, its gold button
  and "Say goodbye?", the console's BYE). A runaway goes as before; its form stays caught, with no level.
- **Lit stars only** (`drawStars`), everywhere: the catch, the trade, the pick.
- **Console:** `SEND`, `SWAP dex [shiny]`, `RAISE dex [shiny]`, `LVOPEN` (as if one got to 3 days: buttons and the
  message), `KEPT` (the list); on a computer's test copy `KEPT dex shiny level [nick]` makes one up.
- **Text:** 30 new strings in all eight languages (`S_LV_*`).

## Storage (decided first, as the brief asked)

The Knomi's and the XL's save is the NVS: 20 KB, 5 pages of 126 entries of 32 bytes, one page kept empty for its own
tidying, so 504 entries usable. Fedor's Knomi (backup of 2026-11-23) used 278 of them, his XL (2026-11-29) 299: the
save itself about 125, the radio's calibration 66, Wi-Fi 60 and the five networks' list 18. That leaves about 205 to 225.
A full kept list is 302 x 40 bytes = 12 KB, about 380 entries, and the NVS writes a changed blob anew before it lets the
old one go, so twice that while it's written. It doesn't fit, and a player tapping RAISE on every first form fills a
big part of it in an afternoon (each leaves a Lv 1 one kept). A cap would mean a Pokémon disappearing, which Fedor ruled
out ("No pokemon should fully disappear").

So on the boards the list lives at the **end of the "ffat" partition** (9.9 MB): the sprites take its first 2.5 MB, and
nothing else uses it. Two slots of 16 KB (flash 0xFE8000 to 0xFF0000), each a 24-byte head ("KPT1", version, record
size, count, a running number, the save's id, the records' CRC-32) and the records, 40 bytes each (`keptPack`): 12,104
bytes at most. A write erases only the sectors it needs in the other slot (one 4 KB sector up to 101 kept), writes the
records, then the head last; a load takes the newer slot whose head and CRC check out, so a cut write leaves the last good
list. The save's id ("kpid" in the NVS, new with each game) ties the list to its game: START OVER clears it, and a new
game on a board whose NVS was erased never finds an older game's list. `tools/pack_flash.py` now stops the sprites 64 KB
short of the partition's end, and an update's sprite write refuses to reach it (`ota_update.cpp`).

Each change is written at once, before the save that changes who's with you (and the record of the one coming back is
left in the list until the next quiet moment): a load that finds the one with you in the list too takes it out, the one
with you winning. A cut anywhere loses nobody (`club.a_cut_before_the_save_loses_nobody`).

The Mac, Windows and the web keep the same bytes, head and all, as one more entry of the save file ("kept").

Backups: the boards' flashing scripts back up the NVS only; the kept list is in the flash at 0xFE8000 (32 KB), which an
app-only flash doesn't touch. Save codes (`relay/SAVES.md`, the branch save-codes) carry the list and `kpid` with the save: `Pet::exportText()` adds
both (the list as it is in memory, never the one with you), and `Pet::importText()` writes the list under that id first,
then the save. `SAVE_VERSION` 2 says a save has them.

## Testing

- Unit tests (`test/test_pet.cpp`, with ASan): SWAP brings everything back, joy full, but leaves the other bars; no swap, raise or send refills food, energy or hygiene; one waits without aging or dropping;
  RAISE starts a first form at Lv 1 in its stars; before 3 days no buttons, SEND keeps it and the pick has it first,
  choosing it brings it back (never a second); a runaway leaves a caught form only; evolving keeps the form it was, and
  into a form that waits replaces it; Eevee's branch; one per form; the club; medals count once; an old save loses
  nothing; a cut before the save; a new game never finds an older list; a full list of 302 and its order; NOSAVE writes
  nothing; the slots (the newer one, a write cut at any point, a bad CRC, another game's id) and a record packed whole.
- Screens: every one drawn by the real game in a test copy, 466 px and the Knomi's 233, beside the mockups.

## Rounds
- **1** (2026-11-28): marks A (corners) and B (one row); a gold 100 button by the Pokédex's X opened the "Champions".
- **2:** Fedor didn't like the button: the club became the Pokédex's pages 18 on.
- **3** (2026-11-29): corners only, lit stars in the grids, SWAP TO, the gold "LV 100 CLUB" board with a sheen; every
  Pokémon kept, one per form; letting one go sends it back to the Pokédex.
- **4:** the gold board on a 100's own page; plain words; level tags on every raised Pokémon, only the 100s in the club;
  lit stars everywhere.
- **5:** both same-form rules; the fact stays (SWAP TO beside the type, or under the form); holding asks "Send to your
  Pokedex?".
- **6:** SWAP, under the form; sent or swapped away = caught into a Poké Ball; a champion comes out of one.
- **7:** the nudge once at 3 days old; RAISE under caught first forms.
- **8:** no buttons in the Pokédex at all: SEND, then "Choose your Pokemon" with the kept ones first, is the one way to
  change who's with you.
- **9:** the buttons again (SWAP, RAISE) and no hold: the Pokédex is the one way to change who's with you, open once
  your first Pokémon reaches a level, with a two-page message explaining it.
- **10:** the buttons open at 3 days old; the message's NEXT goes to a second page: keep raising for the club, KEEP or
  PICK NEW.
- **11:** in the first 3 days holding still asks: SEND catches it into a ball, it waits with its level, and you pick
  another starter. No button under an evolved form never raised.
- **12:** evolving keeps the form it was in the Pokédex at the level it evolved at; the new form goes on from there (no
  higher than where it could first have evolved, 2.4.8), and
  SWAP goes back to the old one. No animation of its own.
- **13:** evolving into a form that already waits: no EVOLVE button by itself; the hold's EVOLVE warns "Your Lv.100
  RAICHU will be replaced."
