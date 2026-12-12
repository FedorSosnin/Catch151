# Save codes server (`catch151-saves`)

Every game has a code of three short words, like **LAKE MOON FISH**, on Settings' **Save Code** page. The device
playing the game keeps its save here. Typing the code on another device (**LOAD A GAME**, in Settings or under the
four starters on the first screen) loads the game there; the first device goes back to the four starters, and the game
gets a new code. So the code is the game's cloud save and its way to another device in one, and it works until it's
used, however long that takes (Fedor, 2026-11-30: "If the code doesnt expire and saves until its used, that acts as a
cloud save ... a great way to have saves and transfers all in one"). No accounts, no passwords, nothing personal.

This replaced the first version (accounts with linked devices, a holder, "Bring it here"), which never shipped.

A Cloudflare Worker (`src/saves.js`, `wrangler-saves.toml`) with one D1 database (`schema.sql`), separate from the
buddy relay so a deploy of one never touches the other. Cloudflare's free plan covers it; past a daily limit, requests
fail until 00:00 UTC and every device keeps playing what it has. Nothing is ever charged on the free plan.

Test pair: `catch151-saves-test` with its own database (`wrangler-saves.toml`'s `[env.test]`), which test copies of
the game reach through `POKEMACGOCHI_CLOUD_URL` (`tools/cloud_test.sh`). Local: `wrangler dev -c wrangler-saves.toml
--env test` (a local D1: apply `schema.sql` to it first with
`wrangler d1 execute catch151-saves-test --local --file schema.sql -c wrangler-saves.toml --env test`). A database made
for the first version gets `migrate-accounts.sql` once, before `schema.sql`.

## The codes

- Three words of four capital letters from `src/words.js` (691 common, kind words a young child can read and spell:
  `tools/savecode_words.txt`, made into `words.js` and the game's `src/savecode_words.h` by
  `tools/gen_savecode_words.py`; the tests check the two match). About 330 million codes.
- Each word as likely as any other; a code nobody else's game has (stored as `sha256` of its 12 letters, never the
  words themselves).
- Typed codes are read by their letters alone: case, spaces, dashes don't matter. Twelve letters that are three of the
  words, or it's `404 bad_code`.
- A code changes when it's used (the loading device asks for a new one once the game is safely in), and on NEW CODE.
  Until then the old one keeps working, so an answer lost on the way never leaves a game nobody can reach.
- **Guessing:** 10 wrong codes an hour from an address (an IPv6 /64 is one), and 1,000 an hour from everyone together;
  past either, nobody's code is looked up until the hour is over (a right one too). With 10,000 games, one address
  would need years of guessing to hit one; the cap on everyone stops a script using many addresses.

## What it stores

- **games:** a random id, the code's hash, the hash of the token of the device that has it (`holder`; none after that
  device started over or loaded another game: its code still loads it), that device's name (`Knomi 5C94`, `XL 3F0A`,
  `Mac 1A2B`, `Windows 77C0`, `Web 9E3D`), the save (the game's own `key hex` text), a counter `gen` that goes up with
  every upload, when it was saved, a short summary (species, nickname, level, Pokédex count, shiny, the save's version),
  and a load waiting for its holder's last minutes.
- **backups:** earlier saves of a game, one every 6 hours at most, the newest 12 kept. No call reads them: a restore is
  a `wrangler d1 execute`.
- **limits:** counters for the rate limits, keyed by a hash of the address and the hour or day.

No names, emails or addresses. Observability is off, as on the relay: nothing about players is logged. A game a device
has is never deleted. A game no device has (its device started over, or loaded another game) is deleted with its
backups after a year untouched, by the daily cron, which also deletes old counters and backups past the newest 12.

## Tokens

Each device makes its own 32 random bytes and keeps them (NVS namespace `c151cloud` on a board, `c151cloud.prefs` in
the save folder on a computer and in the browser), with its game's id and code. It sends them as
`Authorization: Bearer <64 lowercase hex>` on every call. The server stores only `sha256(token)` (hex): the SHA-256 of
the 32 bytes themselves, not of their 64-character hex text.

Push id (the instant hand-over through the relay): the first 16 hex characters of that SHA-256.

## Calls

JSON in and out. Every answer has `now` (the server's UTC seconds). Errors are `{"error": "<code>", "now": …}` with
the status shown. A body over 64 KB is `413 too_big`. A body that isn't a JSON object is `400 bad_json` (no body at all
is `{}`). An unknown path, or a known one with another method, is `404 not_found`. When the database fails (past the
free plan's daily limit, or down) the answer is `503 unavailable`: try again later. Every call needs a well-formed
Bearer token (`401 no_token` otherwise).

`save` is the game's text: lines `key hex` joined by `\n`, at least one, at most 48 KB and 300 lines, each matching
`^[A-Za-z0-9_]{1,15} ((?:[0-9a-f]{2})+|-)$` (a trailing `\n` is allowed). Otherwise `400 bad_save`. The biggest a game
makes is about 26 KB: its keys, and the Lv 100 Club's list of every Pokémon raised (`kept`, up to 24 KB of hex) with
the game's own id (`kpid`).

`summary` is `{"dex": -1..151, "lv": 0..100, "nick": "", "caught": 0..151, "shiny": false, "v": 0..255}`, `nick` at
most 15 printable ASCII characters, `v` the save's version (`SAVE_VERSION`) on the device that sent it. Missing fields
default; a wrong type or range is `400 bad_summary`. It's stored as compact JSON with exactly these six fields.

`label` is 1 to 16 characters of `[A-Za-z0-9 ]`, otherwise `400 bad_label`.

For the calls on one game (`/v1/games/:id…`): `404 not_found` for a game that isn't there; `409 moved` for one this
token doesn't have, with `to_label`, the name of the device that has it now ("" for none): the caller goes back to the
four starters.

| Call | Body / query | What it does |
|---|---|---|
| `POST /v1/games` | `{label, save, summary}` | A game this device plays gets its id, its code and its first save, `gen` 1. Any other game this token had is let go (START OVER made this one): no device has it now, and its code still loads it. At most 20 new games an address a day (`429 rate_limited`; the test pair's `NEW_GAMES` var raises it). Answers `{game, code, gen: 1}` (`code`: "LAKE MOON FISH"). |
| `GET /v1/games/:id` | `?save=1` adds the save | `{gen, saved_at, summary, pending}`. `pending`: a load is waiting for this device's last minutes (upload now). |
| `PUT /v1/games/:id` | `{gen, save, summary}` | The upload. Only from its holder at its `gen` (`409 stale` with `{gen}` otherwise: an upload whose answer was lost, go on from there). One every 20 seconds (`429 rate_limited`). Then `gen` + 1, the save, `saved_at`, the summary; the save it replaced goes to backups if the newest is over 6 hours old. Answers `{gen}`, plus `released: true, to_label` when a load was waiting: stored, the game is the loading device's now, and this one goes back to the starters. |
| `POST /v1/games/:id/code` | | A new code; the old one stops working. NEW CODE, and the loading device once the game is in. `{code}` |
| `POST /v1/games/:id/release` | | This device doesn't play it any more. Its code still loads it. `{}` |
| `POST /v1/load` | `{code, label, v}` | The typing device. See *Loading*. |

`OPTIONS` answers CORS for the game's site, `https://catch151.3dprintsos.com` (the old
`https://pokewebgochi.3dprintsos.com` no longer: it's gone), plus any `http://localhost:<port>` or `http://127.0.0.1:<port>` when the
Worker's `ALLOW_LOCAL` var is `"1"` (the test Worker and `wrangler dev`). Methods GET, POST, PUT; headers Authorization
and Content-Type; `Access-Control-Max-Age: 86400` (a `204`). Every answer to those origins carries
`Access-Control-Allow-Origin` too. Other origins get no CORS headers (the Knomi and the apps send none).

### Loading (`POST /v1/load`)

- The wrong-code limits are checked first, then the code: not three of the words, or no game's, is `404 bad_code`
  (counted).
- A game whose summary's `v` is newer than the caller's `v` is `409 update_first`, before anything moves: a copy that
  can't read a save never takes the game.
- This device has it already: `200` with it again (`{game, gen, save, saved_at, summary}`).
- When the device that has it can be asked: its last upload is over a minute old, the Worker has a `LOBBY` binding,
  and asking reached it (`nudge()` returns more than 0): the game notes this device waiting (`take_by`, `take_at`,
  `take_label`) and answers `202 {pending: true, wait: 8}`. The device calls again every 2 seconds; each call answers
  `202` with `wait` the seconds left. The holder's upload hands the game over (`released`), and the waiting device's
  next call gets `200` with that save. After 8 seconds without it, the next call takes the game as it is.
- A load nobody came back for lapses 30 seconds after `take_at`: the holder's uploads no longer let go.
- Otherwise (nobody has it, a fresh upload, no lobby, the holder not reachable) it moves at once: `200` with the game.
- The game is this device's from then on (its name as the game's `label`), and the device that had it hears `moved` at
  its next call. The typed code works until this device asks for a new one (`POST /v1/games/:id/code`), which it does
  once the save is in.

`nudge(env, pushId)`: when `env.LOBBY` exists, `POST https://lobby/nudge` with `{"p": pushId}` to the lobby
(`env.LOBBY.get(env.LOBBY.idFromName('lobby'))`) and returns its `{"sent": n}`; 0 on any error, with no answer
within 3 seconds, or without the binding. The lobby (`relay/src/index.js`) sends a `BM_CLOUD` message to each relay
connection that carries that push id (`?p=` on the relay's address, which every copy of the game adds), and the game
uploads at once. The live Worker has the binding (`wrangler-saves.toml`); the test pair doesn't, so its loads complete
at once. Deploy the relay before the Worker that binds to it.

## The game's side (`src/cloud.cpp`, `src/cloud_v2.h`)

- A game gets its code once a starter is chosen and the device is online (`POST /v1/games`). Its id, code and the
  game's own id (`kpid`) are kept in `c151cloud`; a start that finds another `kpid` in the save (START OVER, or the save
  erased) lets the old game go and gets the new one its own code.
- The device uploads about once an hour if the save changed, when it closes, sleeps, hides or turns its screen off
  (30 seconds apart at least), soon after a SWAP, a RAISE, an evolution or a catch, and at once when the relay says a
  load is waiting.
- It asks whether the game is still here when it starts, and on a touch after a minute without a word from the server.
  `moved` (or `released`): the save and the kept list are cleared as START OVER clears them (the device's language and
  sound stay), the game restarts on the four starters, and says where the game went.
- LOAD A GAME on a device with a game asks first ("Load another game here?"): that game is let go, and its code still
  loads it. The keyboard checks each word as it's finished. The save comes in through `Pet::importText()`: checked
  whole (its version, its keys, the kept list's head, CRC and records), the list written first on a board (the flash
  slot the old game's isn't in), then the save. The game restarts on it, then asks for its new code and shows it.
- A board confirms a freshly installed update before that restart (`otaConfirmBoot()`), so it isn't rolled back.

## Writes and cost

Writes are what the free plan counts (100,000 rows a day, index rows included), so an upload is one row (two more
every 6 hours or so, for the backup) and a state call writes nothing. A player on all day is about 25 writes, so the
free plan covers about 4,000 of them playing all day, far more playing a few hours. D1 counts rows, not bytes: a
bigger save costs nothing more. Storage: a typical game is about 2 KB, so 500 MB holds around 200,000 games; a game
with a full Lv 100 Club and all its backups is about 340 KB.
