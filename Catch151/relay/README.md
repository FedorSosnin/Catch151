# Buddy relay

Browsers can't send the Knomi's local Wi-Fi messages (UDP broadcasts on port 47115), so Catch 151 in a browser meets its buddies through this relay: a Cloudflare Worker with one Durable Object that passes the same 65-byte buddy messages (`buddy.h`) between devices on the same home network.

- **Grouping:** devices are grouped by public address: their IPv4, or their IPv6 /64 plus the IPv4 they report (computers and phones often connect over IPv6, Knomis over IPv4).
- **What it passes:** only well-formed buddy messages, at most 8 a second per device and 16 a second per address (all its connections together), 16 devices per group from the group's own address. It logs nothing, and every check on the messages stays on the devices.
- **What it keeps:** the leaderboard (`src/board.js`): each minigame's best ten, with the gamer tag each came with and the day, and the heaviest fish anyone has landed in Reel Fishing (its weight, its kind and if it was shiny), and the record for each kind of fish (since 2.2.11). One entry a device, kept by a hash of its id; nothing about who or where. Each device sends its own bests (`BM_SCORE` messages, and `BM_FISH` for its heaviest fish and, since 2.2.11, its heaviest of each kind, a few a second, to the relay alone and never passed on) when it connects, at each game's end, and when its gamer tag changes. A score past what its game can reach is ignored, as is a weight its kind can't reach (over 1.2 times its Pokédex weight) or a Pokémon that isn't a Beach fish.
- **The board on the devices (2.2.15):** a device's Games menu has a page for each game's best three. It asks when the menu opens (a `BM_BOARD`, type 19, to the relay alone: one game, or `0xFF` for all) and the relay answers each game in a `BM_BOARD` of its own, to that device alone (`boardReply()` in `src/board.js`): the three scores, the tags as the board shows them (`****` for a rude one; none without a tag), each one's month and day, and Reel Fishing's first fish. Copies older than this drop it, and a relay older than this passes the ask on to the devices in its home, which drop it too.
- **The first of a game:** when a device's best is the first of its game's ten, the relay answers on its connection with a `BM_SCORE` of its own (from `0xFFFFFFFF`, to that device): the game gives it the High Score medal, the golden cartridge, once. Copies older than the leaderboard drop it.
- **Started over (2.2.10):** only scores and fish marked as made since then (the message's `turn` byte = `BOARD_SEASON`, `src/buddy.h`; `SEASON` in `src/board.js`) count, kept under `scores1`, `fishTop1` and `fishKinds1` (each kind's record: it started from `fishTop1`'s fish). The board before it (from 2.2.9's all-time records, some from games still changing) is still in storage as `scores`, `fishTop` and `fish`, and nothing reads it. The heaviest fish in `/stats` comes from the new board.
- **No tag, no place (2.2.19):** a score or fish sent without a gamer tag isn't taken, and the game stops sending them until a tag is picked (it asks after each scored game until then). Entries kept from before without a tag are hidden everywhere (`/stats`, `/board.svg`, the devices' pages), not deleted: one shows again with its tag once its device picks one, as a device sends all its bests when its tag changes. Each game's ten are ten with tags.
- **Gamer tags:** up to four characters. A tag on the rude-word list (the same as the game's, `src/gamertag.h`, read through stand-ins like 5 for S) shows as `****`; the list here can grow without an update to the game. `node --test relay/test/*.test.mjs` checks the board's rules, and that both lists match.
- **Cost:** it tells each device how many others share its group (`{"n": 2}`), and a device that is alone sends nothing. A `ping` text keeps quiet connections open and is answered without waking the object. Cloudflare's free plan covers it; if it ever runs out, only relay buddies pause until the next day, and the games keep working.

- **Live count:** [`/stats`](https://catch151-relay.fedor-dd0.workers.dev/stats) says how many devices are connected right now, all kinds together: `{"online": 12}`. That's every Knomi on Wi-Fi, Mac and Windows app and open browser tab, so it counts players who are playing now, not everyone who has the game. Only connections heard from in the last two minutes count (each device pings every 45 s), so one whose Wi-Fi dropped without closing isn't counted. It's only the number, refreshed at most once a minute, and it's the one count: the leaderboard page and the README's badge show it, and the board's picture has none.
- **Biggest fish:** `/stats` also has the heaviest fish, in pounds as the game shows it: `{"online": 12, "fish": {"lb": 308.6, "kind": "Cloyster", "shiny": false, "day": "2026-11-16"}, "biggest": "308.6 lb Cloyster"}` (`"biggest": "none yet"` until the first). (The README showed `biggest` on a badge until 2.2.10; the minigame leaderboard has it now.)

- **Leaderboard:** `/stats` has it too, as `"board": {"games": [{"game": 6, "name": "Pinball", "top": [{"tag": "FED", "score": 48250, "shown": "48,250", "day": "2026-11-16"}, ...]}, ...], "fish": [{"tag": "ZOE", "lb": 551.2, "kind": "Gyarados", "shiny": false, "day": "2026-11-16"}, ...], "kinds": [{"dex": 54, "kind": "Psyduck", "lb": 46.3, "shiny": true, "tag": "ZOE", "day": "2026-11-18"}, {"dex": 55, "kind": "Golduck", "lb": null}, ...]}` (`kinds`: every kind, in Pokédex order; `lb` null for one nobody has landed yet), and as a picture, [`/board.svg`](https://catch151-relay.fedor-dd0.workers.dev/board.svg): each game's best in the game's own font with its cartridge (`src/board_art.js`, made by `tools/relay_board_art.sh`), kept five minutes. The README shows the picture, and the website's [scores page](https://fedorsosnin.github.io/Catch151/leaderboard/) the top tens and each fish's record.

## Against misuse (2026-11-28)

The relay can't tell the game from a script that sends the same messages, so nothing here can prove a score is real. What it does is keep any one address from doing much, keep each home's group its own, and keep the free plan's storage writes for everyone (`src/index.js`; `relay/test/hardening.test.mjs` checks each):

- **A home's group stays its own.** A computer or phone on IPv6 says which IPv4 it shares (`?v4=`, looked up from api4.ipify.org), and that can't be checked. At most 4 connections join a group on their word, and they never count toward the 16 of the group's own address, so a stranger can't fill a home's group and lock its Knomis out ("group full"). One address (an IPv4, or an IPv6 /48) can join at most 4 different IPv4s on its word in a day, so nobody can go round homes collecting their devices' ids. Past either limit the connection still works, in its own group only.
- **Rate limits by address, not by connection.** All of one address's connections together pass 16 messages a second, so opening more connections doesn't buy more.
- **The board's changes:** at most 200 a day from one address (a new gamer tag re-sends about 30 at once). Storage writes are capped at 20,000 a day for everyone together (the free plan's are 100,000). Past either cap the board holds still and buddies meet as usual. A device sends all its bests each time it connects, so a best turned away is taken later. Sending the same bests again changes nothing and writes nothing. The day's limits are kept in storage (key `limits`), so a quiet spell that empties the object's memory doesn't reset them; nothing in them outlives the day, and the board itself still keeps nothing about who or where.

### Taking an entry off

For a fake score, the relay has a small admin. It's there only once its key is set as a secret of the Worker that holds the lobby, which you do once, typing the key when asked:

```bash
cd relay && wrangler secret put ADMIN_KEY
```

Then, with the key in an environment variable (`read -s CATCH151_ADMIN_KEY; export CATCH151_ADMIN_KEY` keeps it out of your shell history):

```bash
curl -s -H "Authorization: Bearer $CATCH151_ADMIN_KEY" https://pokeknomigochi-relay.fedor-dd0.workers.dev/admin/board
```

That shows everything kept, each entry with its `id` (a hash of its device's id). To take one off every board, and its kinds' fish records, and not take that device's reports again:

```bash
curl -s -X POST -H "Authorization: Bearer $CATCH151_ADMIN_KEY" -d '{"id":"<id>"}' https://pokeknomigochi-relay.fedor-dd0.workers.dev/admin/remove
```

`/admin/unblock` with the same body takes its reports again, and `/admin/forget` forgets its key (below). A kind's fish record taken off stays empty until that kind is landed again. Without the secret, or with a wrong key, `/admin/*` answers 404, as if it weren't there. A script can make up new ids, so this is for cleaning up after one, not stopping it; the address limits above keep it slow.

### A device's own key (2.2.23)

Knowing a device's id is no longer enough to send scores under it, or a new tag with them (ids aren't shown anywhere, but a device's buddies in its group see them):

- Each device has an 8-byte key of its own. A board works its key out from its chip's unique id (written into its eFuses at the factory, never erased) and its MAC, so it's the same after anything, a wiped save or a whole flash erased; a chip without a unique id makes a random key once and keeps it in NVS (namespace `buddy`, apart from the pet's save). A computer or a browser makes a random one and keeps it with its id in the save folder (`buddy.prefs`). (`src/buddy_net.cpp`, `host/host_buddy.cpp`.)
- It sends the key in its `BM_SCORE` and `BM_FISH` messages, in `reg[0..7]` (offset 46), which those two don't use otherwise (`src/buddy.h` `BUDDY_KEY_LEN`). They go to the relay alone and it passes neither on, so buddies never see the key.
- The relay keeps a hash of the first key an id comes with (storage key `key:<id>`, a change counted against the address's day). After that, a message for that id without the same key changes nothing (`keyOk()`; `relay/test/hardening.test.mjs`).
- Copies older than 2.2.23 send no key. Their messages are taken as before, until their device updates and its key is kept; then nothing without it is taken for that id.
- If a device ever comes with a new key for its id (a board without a unique id whose whole flash was erased: its id is its MAC, and stays), the relay stops taking its scores. To let its next key in: `curl -s -X POST -H "Authorization: Bearer $CATCH151_ADMIN_KEY" -d '{"id":"<id>"}' https://pokeknomigochi-relay.fedor-dd0.workers.dev/admin/forget`. A computer or a browser with a new save folder gets a new id along with its key, so nothing is needed there.

The fish and the board need the `Lobby` class's code, which runs in `pokeknomigochi-relay`: deploy both (`wrangler deploy`, then `wrangler deploy -c wrangler-catch151.toml`) before a release whose copies send them.

- **Save codes' instant hand-over:** a device adds its push id to the relay's address (`?p=`, 16 hex), and the save codes' Worker (`catch151-saves`, [SAVES.md](SAVES.md)) reaches the lobby through its own `LOBBY` binding to ask the device playing a game to send its last minutes now, when that game's code is typed on another device: a `BM_CLOUD` message (type 20) from the relay alone, to the connections with that push id. Only that Worker reaches `/nudge`; this Worker passes on `/ws`, and `/admin/` with its key, alone, and the relay never passes a `BM_CLOUD` from a device on. The saves themselves are the other Worker's, in its own database: nothing about them is here.

Deploy with [Wrangler](https://developers.cloudflare.com/workers/wrangler/): `cd relay && wrangler deploy`.

**Two addresses, one lobby (since 2.2.0, the rename to Catch 151):** `pokeknomigochi-relay` (`wrangler.toml`) holds the
lobby, and the copies up to 2.1.4 connect to it. `catch151-relay` (`wrangler-catch151.toml`, deploy with
`wrangler deploy -c wrangler-catch151.toml`) runs the same code (`src/catch151.js`) and reaches the same lobby through
its `LOBBY` binding's `script_name`, so copies on either address meet. Never rename `wrangler.toml`'s Worker: that
would start a second, empty lobby.
