-- The save codes' server's tables (src/saves.js, SAVES.md), in D1 (SQLite).
-- Apply: cd relay && wrangler d1 execute catch151-saves --remote --file schema.sql -c wrangler-saves.toml
--        (--local for wrangler dev's copy; --env test for the test pair's database)
--
-- D1's free plan counts rows written, and every index a write touches is one more row. So the only indexes are the
-- ones lookups need, and none is on a column that changes often (save, gen, saved_at): an upload writes one row. No
-- names, emails or addresses: tokens, codes and addresses are kept only as SHA-256 hashes.
--
-- A database made for the first version (accounts with linked devices) gets migrate-accounts.sql first, once.

-- one a game: its save, its code, and the device that has it
CREATE TABLE IF NOT EXISTS games (
  id TEXT PRIMARY KEY,            -- random, 16 hex
  code TEXT NOT NULL UNIQUE,      -- sha256 (hex) of the code's 12 letters ("LAKEMOONFISH"); a new one each time it's used
  holder TEXT,                    -- sha256 (hex) of the token of the device that has it; NULL: none (that device started
                                  --   over or loaded another game), and its code still loads it
  label TEXT NOT NULL,            -- that device's name (Knomi 5C94, Mac 1A2B, Windows 77C0, Web 9E3D)
  save TEXT NOT NULL,             -- the game's own "key hex" lines
  gen INTEGER NOT NULL,           -- goes up with every upload
  saved_at INTEGER NOT NULL,      -- UTC seconds, as every time here
  summary TEXT NOT NULL,          -- compact JSON: dex, lv, nick, caught, shiny, v
  created INTEGER NOT NULL,
  backup_at INTEGER,              -- the newest auto backup: the 6-hour rule, without reading backups on each upload
  take_by TEXT,                   -- a load waiting for the holder's last upload: the loading device's token hash,
  take_at INTEGER,                --   when it asked,
  take_label TEXT                 --   and its name
);
CREATE INDEX IF NOT EXISTS games_holder ON games (holder);

-- earlier copies of a game's save, one every 6 hours at most, the newest 12 kept. No call reads them: a restore is a
-- wrangler d1 execute
CREATE TABLE IF NOT EXISTS backups (
  id INTEGER PRIMARY KEY,
  game TEXT NOT NULL,
  at INTEGER NOT NULL,
  gen INTEGER NOT NULL,
  label TEXT NOT NULL,            -- the device that had it
  save TEXT NOT NULL,
  summary TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS backups_game ON backups (game, at);

-- the rate limits' counters
CREATE TABLE IF NOT EXISTS limits (
  key TEXT PRIMARY KEY,           -- what it counts, and a hash of the address with the hour or day (or the hour alone,
                                  --   for the wrong codes of everyone together)
  n INTEGER NOT NULL,
  until INTEGER NOT NULL          -- the end of that hour or day: the cron deletes it after
);
