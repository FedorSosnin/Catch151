// The save codes' server (src/saves.js, SAVES.md): run with  node --test relay/test/*.test.mjs  (Node 22.13+: node:sqlite)
//
// The Worker's own fetch() and scheduled(), called with real Requests, over schema.sql in an in-memory SQLite that
// answers as D1 does. Time is the module's clock, moved by hand, so expiry, the 20-second upload limit, the 6-hour
// backups, the 8-second load wait and the cron's deletions are checked without waiting.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { DatabaseSync } from 'node:sqlite';
import worker, { clock, sha256, nudge, codeOf } from '../src/saves.js';
import { WORDS } from '../src/words.js';

const HERE = new URL('.', import.meta.url).pathname;
const SCHEMA = readFileSync(HERE + '../schema.sql', 'utf8');

// D1's API over node:sqlite: prepare(sql).bind(...).first() / .all() -> {results} / .run() -> {meta: {changes}}, and
// batch([...]) as one transaction. Like D1 it refuses undefined and booleans as values. It counts rows changed (index
// rows aside), to check the writes the free plan counts. meanwhile(): runs once just before the next write, as another
// device's call landing between a call's read and its write
function d1(db) {
  let writes = 0, meanwhile = null;
  const before = () => {
    const f = meanwhile;
    meanwhile = null;
    if (f) f();
  };
  const exec = (sql, args) => {
    const s = db.prepare(sql);
    if (/^\s*select\b/i.test(sql)) return { results: s.all(...args).map((r) => ({ ...r })), meta: { changes: 0 }, success: true };
    if (/\breturning\b/i.test(sql)) {
      const results = s.all(...args).map((r) => ({ ...r }));
      writes += results.length;
      return { results, meta: { changes: results.length }, success: true };
    }
    const changes = Number(s.run(...args).changes);
    writes += changes;
    return { results: [], meta: { changes }, success: true };
  };
  const statement = (sql, args = []) => ({
    sql, args,
    bind(...a) {
      for (const v of a) if (v === undefined || typeof v === 'boolean') throw new TypeError(`D1_TYPE_ERROR: ${typeof v}`);
      return statement(sql, a);
    },
    first: async () => {
      const r = db.prepare(sql).get(...args);
      return r ? { ...r } : null;
    },
    all: async () => exec(sql, args),
    run: async () => {
      if (!/^\s*select\b/i.test(sql)) before();
      return exec(sql, args);
    },
  });
  return {
    prepare: (sql) => statement(sql),
    async batch(list) {
      before();
      db.exec('BEGIN');
      try {
        const out = list.map((s) => exec(s.sql, s.args));
        db.exec('COMMIT');
        return out;
      } catch (e) {
        db.exec('ROLLBACK');
        throw e;
      }
    },
    get writes() { return writes; },
    set meanwhile(f) { meanwhile = f; },
  };
}

const START = 1_800_000_000;  // UTC seconds
let T = START;
clock.now = () => T * 1000;

function world({ lobby, allowLocal = '0', newGames } = {}) {
  T = START;
  const db = new DatabaseSync(':memory:');
  db.exec(SCHEMA);
  const env = { DB: d1(db), ALLOW_LOCAL: allowLocal };
  if (newGames) env.NEW_GAMES = newGames;
  if (lobby) env.LOBBY = lobby;
  const rows = (sql, ...a) => db.prepare(sql).all(...a).map((r) => ({ ...r }));
  return { db, env, rows };
}

const hex = (b) => [...b].map((x) => x.toString(16).padStart(2, '0')).join('');
const tok = () => hex(crypto.getRandomValues(new Uint8Array(32)));
const tokenHash = (t) => sha256(new Uint8Array(t.match(/../g).map((h) => parseInt(h, 16))));

async function call(env, method, path, { token, body, ip = '203.0.113.7', origin } = {}) {
  const headers = new Headers();
  if (token) headers.set('Authorization', 'Bearer ' + token);
  if (ip) headers.set('CF-Connecting-IP', ip);
  if (origin) headers.set('Origin', origin);
  const init = { method, headers };
  if (body !== undefined) init.body = typeof body === 'string' ? body : JSON.stringify(body);
  const res = await worker.fetch(new Request('https://saves.example' + path, init), env);
  const text = await res.text();
  return { status: res.status, body: text ? JSON.parse(text) : null, headers: res.headers };
}

const SAVE = 'dex 19\nlv 0c\nnick 50494b41\nshiny -\n';
const SUM = { dex: 25, lv: 12, nick: 'PIKA', caught: 30, shiny: false, v: 3 };

// a device's game: a new token, its first save, its code
async function newGame(env, { label = 'Knomi 5C94', save = SAVE, summary = SUM, ip, token = tok() } = {}) {
  const r = await call(env, 'POST', '/v1/games', { token, ip, body: { label, save, summary } });
  assert.equal(r.status, 200, JSON.stringify(r.body));
  return { token, ...r.body };
}
const put = (env, g, gen, save = SAVE, summary = SUM) => call(env, 'PUT', '/v1/games/' + g.game, { token: g.token, body: { gen, save, summary } });
const get = (env, g, token = g.token, q = '') => call(env, 'GET', '/v1/games/' + g.game + q, { token });
const load = (env, token, code, { label = 'Mac 1A2B', v = 3, ip } = {}) => call(env, 'POST', '/v1/load', { token, ip, body: { code, label, v } });
// a code of the words that no game has (each word from its own end of the list)
const NOBODY = [WORDS[0], WORDS[WORDS.length - 1], WORDS[1]].join(' ');

// the LOBBY binding as the relay will have it: what it was asked, and its answer
function lobbyStub(reply) {
  const asks = [];
  return {
    asks,
    idFromName: (name) => ({ name }),
    get: (id) => ({
      async fetch(req) {
        asks.push({ id, url: req.url, method: req.method, body: await req.json() });
        return reply();
      },
    }),
  };
}

test('the words: 4 capital letters each, no two alike, sorted (the game finds them by halving)', () => {
  assert.ok(WORDS.length >= 512 && WORDS.length <= 4096, String(WORDS.length));
  for (const w of WORDS) assert.match(w, /^[A-Z]{4}$/);
  assert.equal(new Set(WORDS).size, WORDS.length);
  assert.deepEqual([...WORDS].sort(), WORDS);
});

test('the game has the same words (src/savecode_words.h): it checks each as it\'s typed', () => {
  const h = readFileSync(HERE + '../../src/savecode_words.h', 'utf8');
  const listed = [...h.slice(h.indexOf('SAVE_WORDS[SAVE_WORDS_N][5] = {')).matchAll(/"([A-Z]{4})"/g)].map((m) => m[1]);
  assert.deepEqual(listed, WORDS);
  assert.match(h, new RegExp(`#define SAVE_WORDS_N ${WORDS.length}\\n`));
  const txt = readFileSync(HERE + '../../tools/savecode_words.txt', 'utf8').trim().split('\n');
  assert.deepEqual(txt, WORDS);  // (made from it by tools/gen_savecode_words.py)
});

test('a typed code: its letters in any case, with spaces, dashes or none; three of the words or nothing', () => {
  const [a, b, c] = [WORDS[3], WORDS[40], WORDS[200]];
  for (const t of [`${a} ${b} ${c}`, `${a}-${b}-${c}`, (a + b + c).toLowerCase(), ` ${a}  ${b}\n${c} `]) assert.deepEqual(codeOf(t), [a, b, c]);
  for (const t of [`${a} ${b}`, `${a} ${b} ${c} ${a}`, `${a} ${b} QQQQ`, '', null, 42]) assert.equal(codeOf(t), null);
});

test('the schema loads (twice: IF NOT EXISTS), and the Worker\'s config is the one the spec asks for', () => {
  const { db } = world();
  db.exec(SCHEMA);
  const tables = db.prepare("SELECT name FROM sqlite_master WHERE type = 'table' ORDER BY name").all().map((r) => r.name);
  assert.deepEqual(tables, ['backups', 'games', 'limits']);
  const toml = readFileSync(HERE + '../wrangler-saves.toml', 'utf8');
  assert.match(toml, /^name = "catch151-saves"$/m);
  assert.match(toml, /^main = "src\/saves\.js"$/m);
  assert.match(toml, /^binding = "DB"$/m);
  assert.match(toml, /^enabled = false {2}# nothing about players is logged$/m);
  assert.match(toml, /^\[env\.test\]\nname = "catch151-saves-test"$/m);
  assert.match(toml, /database_name = "catch151-saves-test"/);
  assert.match(toml, /\[env\.test\.vars\]\nALLOW_LOCAL = "1"\nNEW_GAMES = "200"/);
  // the relay's lobby: the live Worker's alone (the test pair's loads complete at once)
  assert.match(toml, /\[\[durable_objects\.bindings\]\]\nname = "LOBBY"\nclass_name = "Lobby"\nscript_name = "pokeknomigochi-relay"/);
  assert.ok(!/LOBBY/.test(toml.split('\n[env.test]\n')[1]));
  // the first version's tables go once, by their own file
  assert.match(readFileSync(HERE + '../migrate-accounts.sql', 'utf8'), /DROP TABLE IF EXISTS accounts;/);
});

test('every answer has now; unknown paths, no token, a body too big, a body that isn\'t JSON', async () => {
  const { env } = world();
  const token = tok();
  assert.deepEqual((await call(env, 'GET', '/v1/nothing', { token })).body, { error: 'not_found', now: START });
  assert.equal((await call(env, 'DELETE', '/v1/games/0123456789abcdef', { token })).status, 404);  // a known path, another method
  for (const bad of [undefined, 'ABC', tok().toUpperCase(), tok().slice(1)]) {
    const r = await call(env, 'GET', '/v1/games/0123456789abcdef', { token: bad });
    assert.deepEqual([r.status, r.body], [401, { error: 'no_token', now: START }]);
  }
  const big = await call(env, 'POST', '/v1/games', { token, body: JSON.stringify({ label: 'Web 9E3D', pad: 'x'.repeat(65 * 1024) }) });
  assert.deepEqual([big.status, big.body.error], [413, 'too_big']);
  for (const body of ['{', '[1]', '"x"', 'null']) assert.equal((await call(env, 'POST', '/v1/load', { token, body })).body.error, 'bad_json');
  for (const id of ['0123456789abcdef', 'nope', '0123456789ABCDEF']) assert.deepEqual((await call(env, 'GET', '/v1/games/' + id, { token })).body, { error: 'not_found', now: START });
  assert.equal((await call(env, 'GET', '/v1/games/x', { token })).headers.get('content-type'), 'application/json');
});

test('CORS for the game\'s sites, local pages only with ALLOW_LOCAL, and nobody else', async () => {
  const pre = async (env, origin) => worker.fetch(new Request('https://saves.example/v1/load', { method: 'OPTIONS', headers: { Origin: origin } }), env);
  const { env } = world();
  for (const site of ['https://catch151.3dprintsos.com', 'https://pokewebgochi.3dprintsos.com']) {
    const r = await pre(env, site);
    assert.equal(r.status, 204);
    assert.equal(r.headers.get('access-control-allow-origin'), site);
    assert.equal(r.headers.get('access-control-allow-methods'), 'GET, POST, PUT');
    assert.equal(r.headers.get('access-control-allow-headers'), 'Authorization, Content-Type');
    assert.equal(r.headers.get('access-control-max-age'), '86400');
    assert.equal((await call(env, 'POST', '/v1/load', { token: tok(), origin: site, body: {} })).headers.get('access-control-allow-origin'), site);
  }
  for (const o of ['https://evil.example', 'http://localhost:8791']) {
    const r = await pre(env, o);
    assert.equal(r.status, 204);
    assert.equal(r.headers.get('access-control-allow-origin'), null);
  }
  const local = world({ allowLocal: '1' }).env;
  for (const o of ['http://localhost:8791', 'http://127.0.0.1:5173']) assert.equal((await pre(local, o)).headers.get('access-control-allow-origin'), o);
  assert.equal((await pre(local, 'http://localhost.evil.example')).headers.get('access-control-allow-origin'), null);
});

test('a new game: a code of three of the words, gen 1; only hashes of the token and the code are kept', async () => {
  const { env, rows } = world();
  const g = await newGame(env);
  assert.match(g.game, /^[0-9a-f]{16}$/);
  assert.deepEqual(codeOf(g.code), g.code.split(' '));
  assert.equal(g.gen, 1);
  const [row] = rows('SELECT * FROM games');
  assert.equal(row.holder, await tokenHash(g.token));
  assert.equal(row.code, await sha256(new TextEncoder().encode(g.code.replace(/ /g, ''))));
  assert.deepEqual([row.label, row.save, row.gen, row.saved_at, JSON.parse(row.summary)], ['Knomi 5C94', SAVE, 1, START, SUM]);
  const all = JSON.stringify(rows('SELECT * FROM games'));
  assert.ok(!all.includes(g.token) && !all.includes(g.code.split(' ')[0] + g.code.split(' ')[1]));
  // its state: no one waiting; the save only when asked for
  assert.deepEqual((await get(env, g)).body, { gen: 1, saved_at: START, summary: SUM, pending: false, now: START });
  assert.equal((await get(env, g, g.token, '?save=1')).body.save, SAVE);
});

test('twenty new games a day from one address (an IPv6 /64 is one), then 429; the next day, twenty more', async () => {
  const { env } = world();
  for (let i = 0; i < 20; i++) await newGame(env, { ip: `2001:db8:1:2:${i}::9` });
  const r = await call(env, 'POST', '/v1/games', { token: tok(), ip: '2001:db8:1:2::1', body: { label: 'Web 9E3D', save: SAVE } });
  assert.deepEqual([r.status, r.body.error], [429, 'rate_limited']);
  await newGame(env, { ip: '2001:db8:1:3::1' });  // another /64
  T += 86400;
  await newGame(env, { ip: '2001:db8:1:2::1' });
  // the test pair: NEW_GAMES
  const t = world({ newGames: '200' }).env;
  for (let i = 0; i < 25; i++) await newGame(t);
});

test('the save, the summary and the label are checked; the summary is stored with exactly its six fields', async () => {
  const { env, rows } = world();
  const bad = async (body, error) => assert.equal((await call(env, 'POST', '/v1/games', { token: tok(), body: { label: 'Web 9E3D', save: SAVE, ...body } })).body.error, error);
  for (const save of ['', 'x', 'joy 2F', 'joy 2', 'a'.repeat(16) + ' 00', 'k 00\n\nk 00', 'k ' + '00'.repeat(25000), 7, null]) await bad({ save }, 'bad_save');
  await bad({ save: Array.from({ length: 301 }, (_, i) => `k${i} 00`).join('\n') }, 'bad_save');
  for (const label of ['', 'x'.repeat(17), 'Knomi-5C94', 'Knömi', 3]) await bad({ label }, 'bad_label');
  for (const summary of [[], 'x', { dex: 152 }, { lv: 101 }, { lv: 1.5 }, { nick: 'x'.repeat(16) }, { nick: 'é' }, { shiny: 1 }, { v: 256 }, { caught: -1 }]) await bad({ summary }, 'bad_summary');
  // the biggest save the game makes (a full Lv 100 Club): taken
  const full = 'kept ' + '0a'.repeat(12104) + '\n' + SAVE;
  await newGame(env, { save: full, summary: { dex: 4, extra: 'x' } });
  const g = rows("SELECT summary FROM games WHERE save LIKE 'kept %'")[0];
  assert.equal(g.summary, '{"dex":4,"lv":0,"nick":"","caught":0,"shiny":false,"v":0}');
});

test('uploads: gen + 1, only from the device that has it at its gen, one every 20 seconds; auto backups every 6 hours', async () => {
  const { env, rows } = world();
  const g = await newGame(env);
  assert.equal((await put(env, g, 1, 'a 01')).status, 429);  // 20 seconds after the first save too
  T += 20;
  assert.deepEqual((await put(env, g, 1, 'a 01')).body, { gen: 2, now: T });
  T += 20;
  const stale = await put(env, g, 1, 'a 02');
  assert.deepEqual([stale.status, stale.body], [409, { error: 'stale', gen: 2, now: T }]);
  assert.equal((await put(env, g, '2', 'a 02')).body.error, 'stale');
  assert.equal((await call(env, 'PUT', '/v1/games/' + g.game, { token: tok(), body: { gen: 2, save: 'x 01' } })).body.error, 'moved');
  assert.equal((await put(env, g, 2, 'a 02')).body.gen, 3);
  // the first upload kept the first save as a backup; the next ones within 6 hours keep none
  assert.deepEqual(rows('SELECT gen, save, label FROM backups'), [{ gen: 1, save: SAVE, label: 'Knomi 5C94' }]);
  T += 6 * 3600 + 1;
  await put(env, g, 3, 'a 03');
  assert.deepEqual(rows('SELECT gen, save FROM backups ORDER BY id').map((b) => b.gen), [1, 3]);
  assert.deepEqual((await get(env, g, g.token, '?save=1')).body.save, 'a 03');
});

test('a code typed on another device, nobody to ask: the game goes there at once, and the first device hears it moved', async () => {
  const { env } = world();
  const a = await newGame(env);
  T += 30;
  await put(env, a, 1, 'a 01');
  T += 5;
  const b = tok();
  const r = await load(env, b, a.code.toLowerCase().replace(/ /g, '-'));
  assert.deepEqual(r.body, { game: a.game, gen: 2, save: 'a 01', saved_at: START + 30, summary: SUM, now: START + 35 });
  // the first device: moved, to the second one's name; its uploads aren't taken
  assert.deepEqual((await get(env, a)).body, { error: 'moved', to_label: 'Mac 1A2B', now: START + 35 });
  assert.equal((await put(env, a, 2, 'a 02')).body.error, 'moved');
  const b1 = { token: b, game: a.game };
  assert.equal((await get(env, b1)).body.gen, 2);
  // the code works until the new device asks for a new one: typed again, the same game (an answer lost on the way)
  assert.equal((await load(env, b, a.code)).body.game, a.game);
  const fresh = (await call(env, 'POST', `/v1/games/${a.game}/code`, { token: b, body: {} })).body.code;
  assert.notEqual(fresh, a.code);
  assert.deepEqual(codeOf(fresh), fresh.split(' '));
  assert.equal((await load(env, tok(), a.code)).body.error, 'bad_code');
  // the new code loads it on a third device, and the second hears it
  T += 60;
  const c = tok();
  assert.equal((await load(env, c, fresh, { label: 'Web 9E3D' })).body.game, a.game);
  assert.deepEqual((await get(env, b1)).body, { error: 'moved', to_label: 'Web 9E3D', now: T });
  // NEW CODE is only the holder's
  assert.equal((await call(env, 'POST', `/v1/games/${a.game}/code`, { token: b, body: {} })).body.error, 'moved');
});

test('a copy that can\'t read the save is refused before the game moves; it stays where it was', async () => {
  const { env } = world();
  const a = await newGame(env, { summary: { ...SUM, v: 4 } });
  const r = await load(env, tok(), a.code, { v: 3 });
  assert.deepEqual([r.status, r.body.error], [409, 'update_first']);
  assert.equal((await get(env, a)).body.gen, 1);
  assert.equal((await load(env, tok(), a.code, { v: 4 })).status, 200);
});

test('wrong codes: 10 an hour from an address, counted before looking (a right code is refused too); 1000 an hour from everyone', async () => {
  const { env } = world();
  const a = await newGame(env);
  const me = tok();
  for (const code of [NOBODY, 'QQQQ QQQQ QQQQ', 'LAKE', '', 12]) assert.equal((await load(env, me, code)).body.error, 'bad_code');
  for (let i = 0; i < 5; i++) assert.equal((await load(env, me, NOBODY)).status, 404);
  const r = await load(env, me, a.code);
  assert.deepEqual([r.status, r.body.error], [429, 'rate_limited']);
  assert.equal((await load(env, tok(), a.code, { ip: '198.51.100.9' })).status, 200);  // another address: its own ten
  T += 3600;
  // everyone together: past 1000 wrong codes in an hour, nobody's code is looked up until the hour is over
  for (let i = 0; i < 1000; i++) await load(env, me, NOBODY, { ip: `10.${i >> 8}.${i & 255}.1` });
  const b = await newGame(env, { ip: '192.0.2.1' });
  assert.equal((await load(env, tok(), b.code, { ip: '192.0.2.200' })).status, 429);
  T += 3600;
  assert.equal((await load(env, tok(), b.code, { ip: '192.0.2.200' })).status, 200);
});

test('a load waits for the device that has it: the lobby reaches it, it uploads, the load completes with that save', async () => {
  const lobby = lobbyStub(() => Response.json({ sent: 1 }));
  const { env } = world({ lobby });
  const a = await newGame(env);
  const b = tok();
  T += 61;
  const first = await load(env, b, a.code);
  assert.deepEqual([first.status, first.body], [202, { pending: true, wait: 8, now: START + 61 }]);
  // the nudge: to the relay's lobby, with the holder's push id (the first 16 hex of its token's SHA-256)
  assert.deepEqual(lobby.asks, [{ id: { name: 'lobby' }, url: 'https://lobby/nudge', method: 'POST', body: { p: (await tokenHash(a.token)).slice(0, 16) } }]);
  assert.equal((await get(env, a)).body.pending, true);
  T += 2;
  assert.deepEqual((await load(env, b, a.code)).body, { pending: true, wait: 6, now: START + 63 });
  assert.equal(lobby.asks.length, 1);  // asked once
  const up = await put(env, a, 1, 'fresh 01');
  assert.deepEqual(up.body, { gen: 2, released: true, to_label: 'Mac 1A2B', now: START + 63 });
  assert.deepEqual((await get(env, a)).body, { error: 'moved', to_label: 'Mac 1A2B', now: START + 63 });
  T += 1;
  assert.deepEqual((await load(env, b, a.code)).body, { game: a.game, gen: 2, save: 'fresh 01', saved_at: START + 63, summary: SUM, now: START + 64 });
});

test('a load waits 8 seconds at most; at once after a fresh upload, or when the lobby can\'t reach the device', async () => {
  const lobby = lobbyStub(() => Response.json({ sent: 2 }));
  const { env } = world({ lobby });
  const a = await newGame(env);
  T += 61;
  const b = tok();
  assert.equal((await load(env, b, a.code)).status, 202);
  T += 8;
  const done = await load(env, b, a.code);
  assert.deepEqual([done.status, done.body.save], [200, SAVE]);
  assert.equal((await put(env, a, 1, 'late 01')).body.error, 'moved');  // its last minutes, too late
  // a fresh upload: at once, nobody asked
  const c = await newGame(env);
  T += 30;
  await put(env, c, 1, 'c 01');
  const n = lobby.asks.length;
  assert.equal((await load(env, tok(), c.code)).status, 200);
  assert.equal(lobby.asks.length, n);
  // the lobby can't reach it
  const quiet = world({ lobby: lobbyStub(() => Response.json({ sent: 0 })) }).env;
  const d = await newGame(quiet);
  T += 61;
  assert.equal((await load(quiet, tok(), d.code)).status, 200);
  const broken = world({ lobby: lobbyStub(() => { throw new Error('down'); }) }).env;
  const e = await newGame(broken);
  T += 61;
  assert.equal((await load(broken, tok(), e.code)).status, 200);
});

test('a load nobody came back for lapses after 30 seconds: the holder isn\'t asked to let go, its uploads keep it', async () => {
  const lobby = lobbyStub(() => Response.json({ sent: 1 }));
  const { env } = world({ lobby });
  const a = await newGame(env);
  T += 61;
  assert.equal((await load(env, tok(), a.code)).status, 202);
  T += 30;
  assert.equal((await get(env, a)).body.pending, false);
  assert.deepEqual((await put(env, a, 1, 'a 01')).body, { gen: 2, now: T });
  assert.equal((await get(env, a)).body.gen, 2);
});

test('a device starting over lets its game go: no device has it, and its code still loads it anywhere', async () => {
  const { env } = world();
  const a = await newGame(env);
  const again = await newGame(env, { token: a.token, save: 'new 01' });  // START OVER: a new game, from the same device
  assert.notEqual(again.game, a.game);
  assert.deepEqual((await get(env, a)).body, { error: 'moved', to_label: '', now: T });
  T += 5;
  assert.deepEqual((await load(env, tok(), a.code)).body.save, SAVE);
  // the same by asking: release
  const b = await newGame(env, { ip: '198.51.100.1' });
  assert.deepEqual((await call(env, 'POST', `/v1/games/${b.game}/release`, { token: b.token, body: {} })).body, { now: T });
  assert.equal((await get(env, b)).body.error, 'moved');
  assert.equal((await call(env, 'POST', `/v1/games/${b.game}/release`, { token: b.token, body: {} })).body.error, 'moved');
  assert.equal((await load(env, tok(), b.code)).status, 200);
});

test('nothing races: a write landing between a call\'s read and its own is seen, and the call decides again', async () => {
  const { env, db } = world();
  const a = await newGame(env);
  T += 30;
  // a load lands just before the holder's upload writes: the upload hears it moved
  env.DB.meanwhile = () => db.prepare("UPDATE games SET holder = ?, label = 'Web 9E3D'").run('f'.repeat(64));
  assert.deepEqual((await put(env, a, 1, 'a 01')).body, { error: 'moved', to_label: 'Web 9E3D', now: T });
  // an upload lands just before a load writes: the load goes again, and hands over that upload
  const b = await newGame(env, { ip: '198.51.100.1' });
  T += 30;
  env.DB.meanwhile = () => db.prepare('UPDATE games SET gen = gen + 1, save = ? WHERE id = ?').run('up 01', b.game);
  const r = await load(env, tok(), b.code);
  assert.deepEqual([r.status, r.body.gen, r.body.save], [200, 2, 'up 01']);
});

test('the daily cron: old counters, 12 auto backups a game, a game no device has untouched for a year', async () => {
  const { env, rows } = world();
  const a = await newGame(env);
  for (let i = 0; i < 15; i++) {
    T += 6 * 3600 + 1;
    await put(env, a, i + 1, `a ${(i + 1).toString(16).padStart(2, '0')}`);
  }
  await load(env, tok(), NOBODY);
  const left = await newGame(env, { ip: '198.51.100.1' });
  await call(env, 'POST', `/v1/games/${left.game}/release`, { token: left.token, body: {} });
  T += 3600 * 25;
  await worker.scheduled({}, env);
  assert.equal(rows('SELECT COUNT(*) AS n FROM backups WHERE game = ?', a.game)[0].n, 12);
  assert.equal(rows('SELECT COUNT(*) AS n FROM limits')[0].n, 0);
  assert.equal(rows('SELECT COUNT(*) AS n FROM games')[0].n, 2);
  T += 365 * 86400;
  await worker.scheduled({}, env);
  assert.deepEqual(rows('SELECT id FROM games').map((g) => g.id), [a.game]);  // a game a device has stays, however old
});

test('writes are few: a state call writes nothing, an upload one row (two with its auto backup)', async () => {
  const { env } = world();
  const a = await newGame(env);
  T += 30;
  await put(env, a, 1, 'a 01');  // (its first backup)
  T += 30;
  let w = env.DB.writes;
  await get(env, a);
  assert.equal(env.DB.writes - w, 0);
  w = env.DB.writes;
  await put(env, a, 2, 'a 02');
  assert.equal(env.DB.writes - w, 1);
  T += 6 * 3600 + 1;
  w = env.DB.writes;
  await put(env, a, 3, 'a 03');
  assert.equal(env.DB.writes - w, 2);  // (the backup's row and the game's)
});

test('nudge(): the lobby\'s count, 0 without a binding, on an error or after 3 seconds', async () => {
  assert.equal(await nudge({}, '0011223344556677'), 0);
  assert.equal(await nudge({ LOBBY: lobbyStub(() => Response.json({ sent: 2 })) }, '0011223344556677'), 2);
  assert.equal(await nudge({ LOBBY: lobbyStub(() => new Response('no', { status: 500 })) }, '0011223344556677'), 0);
  assert.equal(await nudge({ LOBBY: lobbyStub(() => Response.json({ sent: 'x' })) }, '0011223344556677'), 0);
});
