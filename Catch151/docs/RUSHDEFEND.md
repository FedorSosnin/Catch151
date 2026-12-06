# Rush Defend

The tenth cartridge, beside Pic Snap on the Games menu's third page (the hill's brown). Wild Pokémon rush out of the
tall grass in waves; yours walks along the bottom and attacks by itself; don't let them cross the ridge (Fedor,
2026-12-05, first called Wave Defend). The player's rules are in [HOW_IT_WORKS.md](HOW_IT_WORKS.md#rush-defend).

Fedor picked each part from mockups (the shared notes' `wave-defend/`): layout B, the wild ones out of the tall grass
in rows; a sandstone hill on the left and a lake on the right, the field between them wider; every Pokémon at its real
size beside the others, but a big one of yours (Onix, Gyarados) at most 64 px tall; a low ridge for the line they
mustn't cross; the special move; super-effective matchups after testing with and without; the name Rush Defend.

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

## Waves and difficulty

A wave every 15 s (sooner, 2.5 s after it's cleared). Wave n: 4 + 2n Pokémon, n - 1 of them evolved from wave 3, a big
one every 4th wave (16 HP: 8 hits), walking 14 + 2.5 (n - 1) px a second (big ones at 0.6 of it). Three families (a basic and its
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
Normal type never hits anything super effectively. It's still the closer of the two.

The big ones are of nine types, and the early families of six, so no one type decides a game (with five Normal or Rock
big ones, the Fighting types scored 1.7x the rest). `RDTYPES n` on a test copy tries the others from the next game.

## The special

A bar under yours fills from knock-outs: +1, +2, +5, full at 20; about one every 40 s. It's the move's button greyed,
with its name on it, yours' type's colour coming in from the left; full, it's that move's button as in a battle, a
glow beating round it, and yours sparkles. Let go (a tap on it, the Knomi's button, Space): three hits on everything out
of the grass, the rest pushed back 40 px. Its knock-outs score but don't fill it again. The move is yours' strongest of
its own type at its level (`rushSpecialMove()`), or its strongest. A finger on the bar while it fills steers as anywhere
else; one that lets the special go doesn't.

Where the button goes is still being tried (Fedor: "Unless that will get in the way? We also have the left and right
areas to try"): under yours (the default), on the hill (`RDBTN 1`) or over the lake (`RDBTN 2`), each 100 x 56 where the
round screen is widest, the name on two lines when it's long.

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
over the lake 2).

**A test copy for a phone:** `WEB_TEST=1 webgame/build.sh` builds the web version into `build/webtest` with a bar on top:
the Pokémon to play as, the button's place, a new game, wave 5 and the bot, nothing saved, no cloud save or relay.
Serve it on the home network (`python3 -m http.server 8151 --bind 0.0.0.0 --directory build/webtest`) and open the
Mac's address on the phone. (Over plain http a phone won't share its tilt: a finger steers.)

## Not done

- The README's pictures (`rushdefend.gif`, `rushdefend-end.png`) are from before the bar and the whole field's reach:
  to take again once the button's place is settled.
- The Knomi's numbers above are from before those changes too (the same drawing, less of it at the bottom).
- The relay with game 9 isn't deployed: until it is, a best stays on the device (as the other games' do offline) and goes
  up on the next connect.
