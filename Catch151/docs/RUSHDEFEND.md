# Berry Defend

The tenth cartridge, beside Pic Snap on the Games menu's third page (the hill's brown). Wild Pokémon rush out of the
tall grass in waves for the pile of berries behind yours; yours walks along the bottom and attacks by itself; don't let
them cross the ridge (Fedor, 2026-12-05, first called Wave Defend, then Rush Defend; Berry Defend from 2026-12-06, with
the berries: "We need to give the pokemon a reason why they are rushing over to us"). The code keeps its first names
(`rushdefend.h`, `rd*`, `GAME_RUSH`, the console's `RUSHDEFEND`, the save's `rdhi`). The player's rules are in
[HOW_IT_WORKS.md](HOW_IT_WORKS.md#berry-defend).

Fedor picked each part from mockups (the shared notes' `wave-defend/`): layout B, the wild ones out of the tall grass
in rows; a sandstone hill on the left and a lake on the right, the field between them wider; every Pokémon at its real
size beside the others, but a big one of yours (Onix, Gyarados) at most 64 px tall; a low ridge for the line they
mustn't cross; the special move; super-effective matchups after testing with and without; the name Rush Defend (Berry Defend since, with the berries).

## Where it is

- **The rules** are `src/rushdefend.h` (no drawing), checked by `test/test_rushdefend.cpp`: the field on the round
  screen, the waves, the attack (its reach, its way, twice a second), the hearts, the wave bonus, the special, the
  matchups, the lines swapped in, and whole games by a bot that plays like a person.
- **The drawing** is `src/rushdefend_v2.h` (`rdDraw()`): the scene, painted once into a picture of the screen (`rdPic`,
  434 KB of PSRAM, kept like Pinball's); the wild ones and yours; the dotted line, the crosshair and the move's pieces
  (the battle's `fxPiece`/`fxBurst`); the special in each type's look; the score row; the special's bar and button (`rdSpecialBtn()`); the cartridge's
  label (`rdPaintLabel()`).
- **In the sketch:** `startRush()`, `rdEvents()` (the sounds, the words, the backlight's flash, the sprites to load, the
  reward and record), `rushTouchDown()` (the special on its button), `rushButton()` (the card's READY, GO!, then the
  special), `renderRush()`. Steering is `playerTilt()`, as Berry Drop's: the tilt, or a finger held to one side (yours
  walks toward it), or the arrow keys.
- **Saved:** the record as `rdhi`, the leaderboard's best as `lbrd` with the Pokémon it was made with as `lbrx`. It goes to
  the relay as game 9 with that species in the score message's dex (offset 22); the relay keeps it with the entry,
  `/stats` names it, the devices' board reply carries the three at offsets 56..58 (`src/buddy.h` `boardFrom()`), and the
  game's leaderboard page shows the first's Pokémon under its tag.
- **Its song:** `RUSHDEFEND` in `tools/music/songs.py`, a D-minor march at 150 bpm (-24 dBFS), played a little faster
  each wave (`musicTempo`).

## The field

Screen px on the 466 canvas (`rushdefend.h`): the wild ones come out at `RD_GRASS_Y` 98, are out of the grass at 128 (the
special reaches them from there), in yours' reach from `RD_REACH_Y` 136 (the whole field), and past the ridge at
`RD_LINE_Y` 348. Yours stands at `RD_ME_Y` 396, the special's button under it (151 to 315 across, 410 to 444 down, inside
the round screen). Every Pokémon is drawn at scale 2 (`RD_SC`); yours no taller than 64 px.

Fedor's first games on his Knomi (2026-12-05) changed three things: the reach was only the field's lower half (from a
dashed line at 262) and a big one took 12 hits, so "wave 5 is very intense too quickly. The pokemon with health bars take
so long that you lose everytime we see one. I think we might have to allow our pokemon to shoot way further down the
field"; and the special's badge by the hearts wasn't clear ("Maybe the bar is horizontal and once it fills, there is a
button just like the move button when you battle under your pokemon"). Now yours reaches the whole field, a big one
takes 8 hits, and the special is a bar that becomes its move's button.

## The berries

A stockpile at the bottom, behind yours (`rdBerryPile()`): 19 of the game's own Razz, Oran and Pinap Berries, Berry
Match's pieces at 36 px (their 18 x 18 icons in 2 px cells, sharp on the Knomi), in three rows in the bottom of the
round screen, the front one running off its edge. All of it is under yours' feet, so its walk left and right stays
clear: the first pile heaped up behind it, and Fedor: "That berry pile is under your pokemon. It needs to not be in the
way. The pokemon should have a clear path to walk left and right." One getting past walks down into it and a third of it
goes, from the back: 19, 12, 6 left with 3, 2, 1 hearts. "GOT PAST!" names it now (Fedor: "the got past message should include the pokemon name. 'Ratata got past!'"):
`S_RD_PAST_FMT`, the name in the player's language (`dexName()`), smaller when it's long.

The special's button under yours covered nearly all of the pile, so it's over the lake now; there, or on the hill, the
pile is all in view.

## Steering by tilt

Tilting, a gentle tilt settles yours under the nearest one in reach (`src/tiltsnap.h`, `rdSnapX()`): within 34 px, pulled
in about 63% of the way in a seventh of a second, no faster than it walks. Tilting past 0.45, or away from it, it goes
where it's tilted. A finger and the arrow keys put it exactly where they mean, so they aren't helped (Fedor: "using your
finger or keyboard keys is MUCH more accurate and easier. It makes it less fun for those that are on a small device").
`playerTilt()` says which it was (`tiltBySensor`: the Knomi's and the XL's accelerometer, a phone's in the browser; on a
computer the arrow keys come the same way, told apart by `hostTiltIsSensor()`). The bot isn't snapped.
Berry Drop (the berry), Volley Ball (where the ball comes down, `vbSnapX()`) and PikaSurf (the open lane, `surfSnapX()`)
have it too, the same snap (Fedor: "Berry Defend's snap feels great. Lets follow that model to start"); not Reel
Fishing's aim ring nor a battle's throw (Fedor: "its good the way it is, nothing for the pokeball throw either").
`docs/HOW_IT_WORKS.md`'s Tilting has them.

## Waves and difficulty

A wave every 15 s (sooner, 2.5 s after it's cleared). Wave n: 4 + 2n Pokémon, n - 1 of them evolved from wave 3, a big
one every 4th wave (16 HP: 8 hits), walking 14 + 2.5 (n - 1) px a second (big ones at 0.6 of it). After wave 12 they stop
growing (`RD_WAVE_CAP`): 28 a wave, 11 evolved, at `RD_VMAX`. Three families (a basic and its
evolution) are in play, Rattata's first and two of the early eight; one is swapped for a new one every other wave, so
their sprites stay at seven or so in PSRAM (`rdSprite()` keeps ten, loading one a frame under the card).

Yours can knock down 2 HP a second at most (a hit every 0.5 s), less with the walking between them, and now from the
moment one leaves the grass: about 9 s to work on a basic one in wave 5 before it reaches the ridge, where it was about 5.

The bot (`rdBotTilt()`; `RDBOT` on the console), 150 games each as Charmander, Golduck and Onix, the matchups as played:

| The bot | Before (half the field, 12 hits) | Now |
|---|---|---|
| As a person on the Knomi's small screen (0.9 s to react, 45 px out) | 1:15, overrun in wave 5 (only 4 in 10 got past it) | 2:12, wave 9, about 3,200 points, 3 specials; all get past wave 5 |
| Careless (0.6 s, 30 px) | 1:57, wave 8 | 2:56, wave 12, about 5,700 |
| Careful (0.25 s, 8 px) | 2:09, wave 9 | 3:15, wave 13, about 7,400, 6 specials |

The person-like bot lost in wave 5 as Fedor did, so it's the one tuned for: hard at about two minutes ("really
challenging around 2 minutes"), and a careful player goes on past three
(`a_person_on_a_small_screen_lasts_about_two_minutes_a_careful_player_longer`).

Then Fedor, at wave 10 on the XL: "wave 10 might be actually impossible. I think all the waves despite how hard they
are should be 'possible' if you are on point and sharp", and "It would be great if you can stack specials, save them for
a pinch, maybe waves 10 and on you can only beat with a special". He was right: two hits a second is about 30 a wave,
and wave 9 needs about 30, wave 10 about 33, before any walking; growing on, by wave 19 even a perfect bot saving its
specials was overrun. So the specials stack (up to three, below) and the waves stop growing after the 12th. A sharp bot
(0.12 s to react, 3 px out) saving its specials for a pinch (one about to get past that won't fall in time, or the third
kept with eight out) plays ten minutes and more in every game; never letting one go, it's overrun by wave 11
(`every_wave_can_be_beaten_when_sharp_from_the_tenth_only_with_specials`). With the stacking and the cap (60 games each,
Charmander, matchups off):

| The bot | Then | Now |
|---|---|---|
| As a person (0.9 s, 45 px), its specials when many are out | 2:03, wave 9 | 2:25, wave 10, 5 specials |
| Careful (0.25 s, 8 px), the same | 3:03, wave 13 | about 4:00, wave 15 to 18 |
| Sharp (0.12 s, 3 px), saved for a pinch | overrun by wave 19 even when perfect | 20 minutes and more (all 60) |
| Sharp, never letting one go | | 2:26, wave 10 |

Since the waves stop growing, a careful player's games are long and turn on small edges: a careful bot lasts a minute
longer drawn at 12 frames a second than at 30 (the person-like bot the same at 60, 30 and 12), so
`the_same_game_at_any_frame_rate` plays it as a person.

## Matchups

`RD_TYPES` picks: off (every hit 2), full (the battle's chart: 4, 2 or 1, an immune counting as 1) or only the good
side (4 for super effective, else 2: the default). The careful bot as each of the 151, the same seven games for all
(the first numbers from before the whole field's reach):

| Matchups | Worst | Best | Spread (before) |
|---|---|---|---|
| Off | all the same | | 1.00x |
| Full | Sandshrew, about 3,600 | Abra, about 6,900 | about 1.9x (4x) |
| Only the good side | Pidgey, about 6,500 | Geodude, about 10,600 | about 1.6x (1.2 to 1.4x) |

Longer games give a type more time to meet what it's good against, so the good side spreads more than it did; a
Normal type never hits anything super effectively. It's still the closer of the two. Since the waves stop growing, the
careful bot's games are much longer and the spread is wider again: full about 5x (Mankey to Abra), only the good side
about 3.7x (Pidgey to Sandshrew). Not tuned again yet.

The big ones are of nine types, and the early families of six, so no one type decides a game (with five Normal or Rock
big ones, the Fighting types scored 1.7x the rest). `RDTYPES n` on a test copy tries the others from the next game.

## The special

A bar over the lake fills from knock-outs: +1, +2, +5, full at 20; about one every 40 s. Specials stack: up to three
kept (`RD_CHARGES`), the bar filling toward the next meanwhile (what's over a full one carries on), a gold x2 or x3 on the
button's top edge, a thin strip along its foot for the next; the third kept, knock-outs don't fill it. It's the move's button greyed,
with its name on it, yours' type's colour coming in from the left; full, it's that move's button as in a battle, a
glow beating round it, and yours sparkles. Let go (a tap on it, the Knomi's button, Space): three hits on everything out
of the grass, the rest pushed back 40 px. Its knock-outs score but don't fill it again. The move is yours' strongest of
its own type at its level (`rushSpecialMove()`), or its strongest. A finger on the bar while it fills steers as anywhere
else; one that lets the special go doesn't.

Full, it makes a moment of it (Fedor, after playing it on the XL: "the game is pretty intense and your finger is kind of
on the button sliding left to right and you kind of forget that you have this superpower ... it should be pretty exciting
that you earned it, because it's really intense and you need to press it quickly in most cases"). Its move's name drops
in from the top on a big move button in its type's colour and lands with a thump, the screen's edge glowing gold (red is
one getting past), a fanfare (`SFX_RD_READY`: a quick run up, then a ta-DA) and the Knomi's backlight flashing; under the
name SPECIAL READY!, or the first time in a game how to let it go. A second later it flies down into its button, which
lands with a jump and a ring (`rdReadyFx()`, 0.7 s in all: first 1.4 s, then "The special available message blocks
the screen just a bit too long. lets half it"). A second or third kept: HYDRO PUMP x2. One kept and one within 70 px of
the ridge, the button jumps with a ring and the ta-DA plays, at most every 3 s (`RD_NUDGE_S`, `RD_PINCH_PX`, `RDE_NUDGE`,
`SFX_RD_NUDGE`): first it was every 5 s whatever was happening, which nagged one saved on purpose. The button works
from the moment the bar is full, the banner still up.

Where the button goes: over the lake, Fedor's pick once the berry pile was in (under yours it hid nearly all of it),
100 x 56 where the round screen is widest, the name on two lines when it's long. Tried first: under yours (`RDBTN 0`)
and on the hill (`RDBTN 1`), still there on a test copy (Fedor: "Unless that will get in the way? We also have the left
and right areas to try").

## The words over the field

WAVE 3, A BIG ONE!, RATTATA GOT PAST!, WAVE 2 CLEAR!, the move's name: one at a time, a more pressing one taking the
place of another, a less pressing one waiting its turn (up to three). WAVE n CLEAR! comes at every wave's end, by its
number (`S_RD_CLEAR_FMT`), its bonus (50 times the wave) only if none of it got past (`clearBonus`; the medal's sound,
else the level's). Fedor: "It stops saying 'wave clear' and goes into later waves. It should say that every time". It
wasn't only that one got past: a word said during a frame had a time a millisecond past the frame's own, the unsigned
difference wrapped round, and the word's time was over at once, so any word was shown or not by chance. Now signed.

## Drawing fast enough at wave 10

Fedor: "The game seems to start to lag around wave 9 or 10". Each wild one was drawn a `fillRect` a pixel, twenty or
more of them by then (and more when they pile up); now `rdPmd()` writes the screen's pixels straight, and the berry pile
too (`rdBerry()`, not Berry Match's turned pieces' sums for every cell).

On the XL after (2026-12-06, 31889df, a bot game under `NOSAVE`, `FPS` and `PROF` every 15 s for five minutes: the careful
bot, past wave 20 by then, the waves no longer growing after the 12th): 24.7 frames a second at first (35 to 37 ms a
frame), 24.2 to 24.4 around waves 9 to 12 (38 to 39 ms), 23.0 to 23.7 to the end (40 to 42 ms). The slowest frames, 115
to 146 ms, were the ones where a new line's two sprites (or a big one's) were unpacked together, every other wave: now
one a frame at most (`rdSpritesFrame()`, `rdSpritesWarmOne()` in play too; Fedor: "Yes, smooth them out"), the others
drawn from their thumbnails a frame or two meanwhile, and one that didn't load waits on its own, not holding up the rest.
One sheet still unpacks in one go (40 to 150 ms), so a hiccup is shorter, not gone.

Measured again on the XL after (01703eb; the slowest frame in a window after each moment, three times over, no bot): a
quiet field 39 to 44 ms; a wave's start with a new line's sprites 42 to 72 ms (it was 115 to 146); the special let go 47
to 86 ms; one kept, its banner, 117 to 150 ms. That last was the banner's thump flashing the whole screen white (a blend
of all 217,000 pixels for a few frames): now only the banner flashes. The game's end screen draws at about 11 frames a
second (90 ms): not looked at yet. No sprite failed
to load; the PSRAM's largest free piece went as low as 850 KB, less than an Onix's or a Gyarados's sheet, which would
have been drawn from its thumbnail then. The careful bot keeps the field thinner than a person being overrun does, so a
crowd's worst isn't in these numbers.

## Invisible ones (fixed 2026-12-06)

Fedor's XL: "a bunch of invisible pokemon I couldn't see. They got past in the end. Sometimes my attack was hitting random
places". A wild one is drawn from its sprite sheet, unpacked into PSRAM (`rdSprite()`: ten slots); a big one's is up to
970 KB (Onix, Gyarados), the rest about 270 KB, and the XL's PSRAM is in pieces beside the pet's, its visitors', the
scene's picture and the screen. One that didn't load was drawn as nothing, but walked, was aimed at and got past; and the
slot it was tried in, empty then, was picked again each frame, so it was never tried with more room. Now: no room, every
sprite nothing in play needs goes and it's tried again; the ones nothing needs go at each wave too; still not, it's drawn
from its thumbnail (always in PSRAM), not nothing, and tried again half a second on. The console says so
(`rushdefend: #95's sprite didn't load (PSRAM free ..., largest ...)`). `RDNOSPRITES` on a test copy loads none, to see it
(the host test checks one is drawn).

## On the Knomi

Measured on Fedor's Knomi (2026-12-05, `FPS` on the console every 15 s, a bot game as Golduck under `NOSAVE`): about
21 frames a second from wave 1 to wave 10, a frame taking 45 to 49 ms to draw (the slowest 148 ms). That's under the
arcade games' 25 (40 ms a frame), and it doesn't change the game: each frame steps by the time it took, and the bot's
median game is the same at 60, 30, 21 and 12 frames a second (127 to 131 s, wave 9; `the_same_game_at_any_frame_rate`
checks 30 against 12). Nor does a shot miss for it: each one flies to the Pokémon it was aimed at and hits when it
gets there. The board's game went 2:27 to wave 10, 4,065 points, 5 specials.

## Console (test copies, NOSAVE)

`RUSHDEFEND` (the game under its card), `PLAY 9`, `RDBOT` (plays by itself), `RDTYPES n` (0 off, 1 full, 2 good side),
`RDFULL` (the bar full), `RDWAVE n` (wave n next, now), `RDBTN n` (the special's button under yours 0, on the hill 1,
over the lake 2: the default), `RDNOSPRITES` (no sprite loads, as with no room: each drawn from its thumbnail; again to undo).

**A test copy for a phone:** `WEB_TEST=1 webgame/build.sh` builds the web version into `build/webtest` with a bar on top:
the Pokémon to play as, the button's place, a new game, wave 5 and the bot, nothing saved, no cloud save or relay.
Serve it on the home network (`python3 -m http.server 8151 --bind 0.0.0.0 --directory build/webtest`) and open the
Mac's address on the phone. (Over plain http a phone won't share its tilt: a finger steers.)

## Not done

- The README's pictures (`rushdefend.gif`, `rushdefend-end.png`) are from before the bar, the whole field's reach, the
  berries and the name: to take again once the button's place is settled (its alt text still has the badge).
- The music page (`web/music/`) still names the song Rush Defend until it's built again (`tools/build_music_page.sh`).
- The Knomi's numbers above are from before those changes too (the same drawing, less of it at the bottom).
- The relay with game 9 isn't deployed: until it is, a best stays on the device (as the other games' do offline) and goes
  up on the next connect.
