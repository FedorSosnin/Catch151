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
  (the battle's `fxPiece`/`fxBurst`); the special in each type's look; the score row and the badge; the cartridge's
  label (`rdPaintLabel()`).
- **In the sketch:** `startRush()`, `rdEvents()` (the sounds, the words, the backlight's flash, the sprites to load, the
  reward and record), `rushTouchDown()` (the special on its badge), `rushButton()` (the card's READY, GO!, then the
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
special reaches them from there), in reach past the dashed line at `RD_REACH_Y` 262, and past the ridge at
`RD_LINE_Y` 372. Yours stands at `RD_ME_Y` 424, high enough that the round screen leaves it the whole field's width
(124 to 344). Every Pokémon is drawn at scale 2 (`RD_SC`); yours no taller than 64 px.

## Waves and difficulty

A wave every 15 s (sooner, 2.5 s after it's cleared). Wave n: 4 + 2n Pokémon, n - 1 of them evolved from wave 3, a big
one every 4th wave, walking 14 + 2.5 (n - 1) px a second (big ones at 0.6 of it). Three families (a basic and its
evolution) are in play, Rattata's first and two of the early eight; one is swapped for a new one every other wave, so
their sprites stay at seven or so in PSRAM (`rdSprite()` keeps ten, loading one a frame under the card).

Yours can knock down 2 HP a second at most (a hit every 0.5 s), less with the walking between them. The HP coming in a
second: 0.4, 0.5, 0.8, 1.8 (the first big one), 1.2, 1.4, 1.6, then 2.6 in wave 8 at 1:45. So it's tight from about 1:30
and past what yours can do by 2:00 (Fedor: "really challenging around 2 minutes").

The bot (`rdBotTilt()`, 0.25 s reactions, 8 px of error; `RDBOT` on the console) over 120 games as Charmander:
overrun at about 2:04, wave 9, 2,900 points, 4 specials. Slower and sloppier (0.6 s, 30 px): about 1:47.

## Matchups

`RD_TYPES` picks: off (every hit 2), full (the battle's chart: 4, 2 or 1, an immune counting as 1) or only the good
side (4 for super effective, else 2: the default). The bot as each of the 151, the same seven games for all:

| Matchups | Worst | Best | Spread |
|---|---|---|---|
| Off | all the same | | 1.00x |
| Full | Bulbasaur, about 750 | Ekans, about 3,000 | about 4x |
| Only the good side | about 2,850 | about 3,350 | about 1.2x |

The big ones are of nine types, and the early families of six, so no one type decides a game (with five Normal or Rock
big ones, the Fighting types scored 1.7x the rest). `RDTYPES n` on a test copy tries the others from the next game.

## The special

The badge (`RD_BADGE_X/Y`, by the hearts) fills from knock-outs: +1, +2, +5, full at 20; about one every 30 s in a
two-minute game. Let go (a tap on the badge, the button, Space): three hits on everything out of the grass, the rest
pushed back 40 px. Its knock-outs score but don't fill it again. The move is yours' strongest of its own type at its
level (`rushSpecialMove()`), or its strongest.

## On the Knomi

Measured on Fedor's Knomi (2026-12-05, `FPS` on the console every 15 s, a bot game as Golduck under `NOSAVE`): about
21 frames a second from wave 1 to wave 10, a frame taking 45 to 49 ms to draw (the slowest 148 ms). That's under the
arcade games' 25 (40 ms a frame), and it doesn't change the game: each frame steps by the time it took, and the bot's
median game is the same at 60, 30, 21 and 12 frames a second (127 to 131 s, wave 9; `the_same_game_at_any_frame_rate`
checks 30 against 12). Nor does a shot miss for it: each one flies to the Pokémon it was aimed at and hits when it
gets there. The board's game went 2:27 to wave 10, 4,065 points, 5 specials.

## Console (test copies, NOSAVE)

`RUSHDEFEND` (the game under its card), `PLAY 9`, `RDBOT` (plays by itself), `RDTYPES n` (0 off, 1 full, 2 good side),
`RDFULL` (the badge full), `RDWAVE n` (wave n next, now).

## Not done

- Not run on the Waveshare yet: its frame rate there (`FPS`) needs a flash.
- The relay with game 9 isn't deployed: until it is, a best stays on the device (as the other games' do offline) and goes
  up on the next connect.
