// The save codes' server (relay/SAVES.md, the contract the game's client is written against). Every game has a code of
// three short words (LAKE MOON FISH). The device playing it keeps its save here; typing the code on another device
// loads the game there, the first device goes back to the starters, and the game gets a new code. So the code is the
// game's cloud save and its way to another device at once. A Worker of its own (wrangler-saves.toml) with one D1
// database (DB, schema.sql), apart from the buddy relay so a deploy of one never touches the other.
//
// It keeps each game's save, which device has it (a hash of that device's token) and its name, backups and the rate
// limits' counters. Tokens, codes and addresses only as SHA-256 hashes; no names, emails or addresses; it logs nothing.
//
// D1's free plan counts rows written (100,000 a day, everyone together), and that's what runs out first, so each call
// writes as little as it can: an upload is one row (two more every 6 hours or so, for the auto backup). Reads are cheap.
//
// Nothing can race: every write that depends on what was read is one conditional statement (UPDATE ... WHERE gen = ?
// AND holder IS ?) or a D1 batch (one transaction), and a write that finds things changed reads again.
import { WORDS } from './words.js';

// the time, in one place: the tests move it by replacing now()
export const clock = { now: () => Date.now() };

const BODY_MAX = 64 * 1024;
const SAVE_MAX = 48 * 1024, SAVE_LINES = 300;  // (the Lv 100 Club's kept list alone is up to 24 KB of hex)
const SAVE_LINE = /^[A-Za-z0-9_]{1,15} ((?:[0-9a-f]{2})+|-)$/;  // (whole bytes: an even run of hex)
const LABEL = /^[A-Za-z0-9 ]{1,16}$/;
const NICK = /^[\x20-\x7e]{0,15}$/;
const GAME_ID = /^[0-9a-f]{16}$/;
const NEW_GAMES = 20;                        // a day, an address (a home's devices, each START OVER a new game)
const WRONG_CODES = 10;                      // an hour, an address
const WRONG_ALL = 1000;                      // an hour, every address together: no script guesses past this
const UPLOAD_GAP_S = 20;                     // between one game's accepted uploads
const FRESH_S = 60;                          // an upload this recent is the save as it is: a load needn't wait
const TAKE_WAIT_S = 8;                       // how long a load waits for the holder's upload
const TAKE_LAPSE_S = 30;                     // a load that never came back for it: the holder keeps it
const NUDGE_MS = 3000;                       // a lobby slower than this counts as not reaching the holder
const AUTO_BACKUP_S = 6 * 3600, AUTO_KEEP = 12;
const LEFT_S = 365 * 86400;                  // a game no device has, untouched this long, is deleted
const SITES = ['https://catch151.3dprintsos.com'];  // (the old pokewebgochi address is gone: 2026-12-11)
const LOCAL = /^http:\/\/(localhost|127\.0\.0\.1)(:\d{1,5})?$/;

// ----- the calls (SAVES.md's table)
const ROUTES = [
  { method: 'POST', path: /^\/v1\/games$/, run: newGame },
  { method: 'GET', path: /^\/v1\/games\/([^/]+)$/, run: state },
  { method: 'PUT', path: /^\/v1\/games\/([^/]+)$/, run: upload },
  { method: 'POST', path: /^\/v1\/games\/([^/]+)\/code$/, run: newCode },
  { method: 'POST', path: /^\/v1\/games\/([^/]+)\/release$/, run: release },
  { method: 'POST', path: /^\/v1\/load$/, run: load },
];

export default {
  async fetch(request, env) {
    const now = secs();
    const origin = allowedOrigin(request, env);
    if (request.method === 'OPTIONS') return preflight(origin);
    try {
      const [status, body] = await handle(request, env, now);
      return answer(status, body, now, origin);
    } catch (e) {
      if (e instanceof Refusal) return answer(e.status, { error: e.error, ...e.extra }, now, origin);
      // D1 past the day's free limit, or down: the game keeps playing what it has and tries later
      return answer(503, { error: 'unavailable' }, now, origin);
    }
  },

  async scheduled(controller, env) {
    await sweep(env, secs());
  },
};

const secs = () => Math.floor(clock.now() / 1000);

class Refusal {
  constructor(status, error, extra) {
    Object.assign(this, { status, error, extra });
  }
}
const refuse = (status, error, extra = {}) => {
  throw new Refusal(status, error, extra);
};

async function handle(request, env, now) {
  const url = new URL(request.url);
  // a known path with another method is as unknown as any other path
  const route = ROUTES.find((r) => r.method === request.method && r.path.test(url.pathname));
  if (!route) refuse(404, 'not_found');
  const bearer = /^Bearer ([0-9a-f]{64})$/.exec(request.headers.get('Authorization') || '');
  if (!bearer) refuse(401, 'no_token');
  const c = {
    env, request, url, now,
    params: route.path.exec(url.pathname).slice(1),
    tokenHash: await sha256(fromHex(bearer[1])),  // of the 32 bytes, not of their hex
    body: request.method === 'POST' || request.method === 'PUT' ? await readBody(request) : {},
  };
  return route.run(c);
}

async function readBody(request) {
  if (+request.headers.get('Content-Length') > BODY_MAX) refuse(413, 'too_big');
  const bytes = await request.arrayBuffer();
  if (bytes.byteLength > BODY_MAX) refuse(413, 'too_big');
  const text = new TextDecoder().decode(bytes).trim();
  if (!text) return {};  // no body: as {}
  let body;
  try {
    body = JSON.parse(text);
  } catch {
    refuse(400, 'bad_json');
  }
  if (!body || typeof body !== 'object' || Array.isArray(body)) refuse(400, 'bad_json');
  return body;
}

// ----- answers and CORS: only the game's sites (and local pages on the test Worker and wrangler dev) get CORS
// headers; the Knomi and the apps send no Origin
function allowedOrigin(request, env) {
  const o = request.headers.get('Origin');
  return o && (SITES.includes(o) || (env.ALLOW_LOCAL === '1' && LOCAL.test(o))) ? o : null;
}

function corsHeaders(origin) {
  return origin ? { 'access-control-allow-origin': origin, vary: 'Origin' } : { vary: 'Origin' };
}

function preflight(origin) {
  const h = corsHeaders(origin);
  if (origin) {
    Object.assign(h, {
      'access-control-allow-methods': 'GET, POST, PUT',
      'access-control-allow-headers': 'Authorization, Content-Type',
      'access-control-max-age': '86400',
    });
  }
  return new Response(null, { status: 204, headers: h });
}

function answer(status, body, now, origin) {
  return new Response(JSON.stringify({ ...body, now }), {
    status,
    headers: { 'content-type': 'application/json', 'cache-control': 'no-store', ...corsHeaders(origin) },
  });
}

// ----- checks on what the game sends
function checkSave(s) {
  if (typeof s !== 'string' || !s.length || s.length > SAVE_MAX) refuse(400, 'bad_save');
  const lines = (s.endsWith('\n') ? s.slice(0, -1) : s).split('\n');
  if (lines.length > SAVE_LINES || !lines.every((l) => SAVE_LINE.test(l))) refuse(400, 'bad_save');
  return s;
}

// the summary, as stored: compact JSON with exactly these six fields. No summary at all: every default; a field of the
// wrong type or range is refused, not mended
function checkSummary(s) {
  if (s === undefined) s = {};
  if (!s || typeof s !== 'object' || Array.isArray(s)) refuse(400, 'bad_summary');
  const { dex = -1, lv = 0, nick = '', caught = 0, shiny = false, v = 0 } = s;
  const int = (x, lo, hi) => Number.isInteger(x) && x >= lo && x <= hi;
  if (!int(dex, -1, 151) || !int(lv, 0, 100) || !int(caught, 0, 151) || !int(v, 0, 255) ||
      typeof shiny !== 'boolean' || typeof nick !== 'string' || !NICK.test(nick)) refuse(400, 'bad_summary');
  return JSON.stringify({ dex, lv, nick, caught, shiny, v });
}

function checkLabel(l) {
  if (typeof l !== 'string' || !LABEL.test(l)) refuse(400, 'bad_label');
  return l;
}

// ----- codes: three of the words (words.js, the game's src/savecode_words.h), each as likely as any other
const WORD_SET = new Set(WORDS);
function newCodeWords() {
  const pick = () => {
    const top = 65536 - (65536 % WORDS.length);  // (values from here up would favour the first words: skipped)
    for (;;) for (const v of crypto.getRandomValues(new Uint16Array(4))) if (v < top) return WORDS[v % WORDS.length];
  };
  return [pick(), pick(), pick()];
}
// a typed code as it's checked: its letters, upper case; three of the words, or null
export function codeOf(typed) {
  const l = typeof typed === 'string' ? typed.toUpperCase().replace(/[^A-Z]/g, '') : '';
  if (l.length !== 12) return null;
  const w = [l.slice(0, 4), l.slice(4, 8), l.slice(8)];
  return w.every((x) => WORD_SET.has(x)) ? w : null;
}
const codeHash = (words) => sha256(text(words.join('')));

// ----- hashes and random ids (Web Crypto: in Workers and in Node)
const hex = (bytes) => [...bytes].map((b) => b.toString(16).padStart(2, '0')).join('');
const fromHex = (s) => new Uint8Array(s.match(/../g).map((h) => parseInt(h, 16)));
const text = (s) => new TextEncoder().encode(s);
export const sha256 = async (bytes) => hex(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)));
const randomHex = (n) => hex(crypto.getRandomValues(new Uint8Array(n)));

// ----- D1
const q = (c, sql, ...args) => c.env.DB.prepare(sql).bind(...args);
const gameOf = (c, id) => q(c, 'SELECT * FROM games WHERE id = ?', id).first();

// the caller's game: 404 for a game that isn't there; 409 moved for one another device has now (or none: its code
// loads it), with that device's name ("" for none): the caller goes back to the starters
async function mine(c) {
  const id = c.params[0];
  const g = GAME_ID.test(id) ? await gameOf(c, id) : null;
  if (!g) refuse(404, 'not_found');
  if (g.holder !== c.tokenHash) refuse(409, 'moved', { to_label: g.holder === null ? '' : g.label });
  return g;
}

// ----- rate limits: counters by what they count and a hash of the address with the hour or day (never the address
// itself). Devices at one home share an IPv6 /64 and can use any address in it: they count as one
function addressOf(request) {
  const ip = (request.headers.get('CF-Connecting-IP') || '').trim().toLowerCase();
  if (!ip.includes(':')) return ip;
  const [head, tail = ''] = ip.split('::');
  const a = head ? head.split(':') : [], b = tail ? tail.split(':') : [];
  const all = ip.includes('::') ? [...a, ...Array(Math.max(0, 8 - a.length - b.length)).fill('0'), ...b] : a;
  return all.slice(0, 4).map((h) => h.replace(/^0+(?=.)/, '')).join(':') + '::/64';
}

async function limit(c, kind, span, everyone = false) {
  const win = Math.floor(c.now / span);
  const who = everyone ? 'all' : addressOf(c.request);
  return { key: kind + ':' + (await sha256(text(`${kind}|${win}|${who}`))).slice(0, 32), until: (win + 1) * span };
}
const countOf = async (c, lim) => (await q(c, 'SELECT n FROM limits WHERE key = ?', lim.key).first())?.n ?? 0;
const countOne = (c, lim) => q(c, 'INSERT INTO limits (key, n, until) VALUES (?, 1, ?) ON CONFLICT(key) DO UPDATE SET n = n + 1', lim.key, lim.until);

// a new code for a game, in the same batch as what makes or moves it (a code that's taken, 1 in a billion: another)
async function withNewCode(c, write) {
  for (let tries = 0; tries < 5; tries++) {
    const words = newCodeWords();
    try {
      return { words, res: await write(await codeHash(words)) };
    } catch (e) {
      if (!/UNIQUE/i.test(String(e?.message))) throw e;
    }
  }
  throw new Error('no free code');
}

// ----- POST /v1/games: a game this device plays gets its code and its first save here. Any other game this device had
// is let go (START OVER made a new one): no device has that one now, and its code still loads it
async function newGame(c) {
  const label = checkLabel(c.body.label), save = checkSave(c.body.save), summary = checkSummary(c.body.summary);
  const lim = await limit(c, 'game', 86400);
  // (the test pair sets NEW_GAMES higher: test copies make games all day from one address)
  if ((await countOf(c, lim)) >= (+c.env.NEW_GAMES || NEW_GAMES)) refuse(429, 'rate_limited');
  const id = randomHex(8);
  const { words } = await withNewCode(c, (code) => c.env.DB.batch([
    q(c, 'UPDATE games SET holder = NULL, take_by = NULL, take_at = NULL, take_label = NULL WHERE holder = ?', c.tokenHash),
    q(c, 'INSERT INTO games (id, code, holder, label, save, gen, saved_at, summary, created) VALUES (?, ?, ?, ?, ?, 1, ?, ?, ?)',
      id, code, c.tokenHash, label, save, c.now, summary, c.now),
    countOne(c, lim),  // only games made count
  ]));
  return [200, { game: id, code: words.join(' '), gen: 1 }];
}

// ----- GET /v1/games/:id: still this device's? Someone waiting to load it (pending: upload now). ?save=1 adds the save
const waiting = (g, now) => g.take_by !== null && g.take_by !== g.holder && now - g.take_at < TAKE_LAPSE_S;

async function state(c) {
  const g = await mine(c);
  const out = { gen: g.gen, saved_at: g.saved_at, summary: JSON.parse(g.summary), pending: waiting(g, c.now) };
  if (c.url.searchParams.get('save') === '1') out.save = g.save;
  return [200, out];
}

// ----- PUT /v1/games/:id: the holder's upload, one row (two more every 6 hours or so, for the auto backup). When a load
// was waiting for it, the game goes to that device once this is stored, and this one hears it (released: back to the
// starters)
async function upload(c) {
  const save = checkSave(c.body.save), summary = checkSummary(c.body.summary), gen = c.body.gen;
  for (let tries = 0; tries < 3; tries++) {
    const g = await mine(c);
    if (gen !== g.gen) refuse(409, 'stale', { gen: g.gen });  // (an upload whose answer was lost: go on from this gen)
    // (a load waits only on an upload over a minute old, so this never holds one up)
    if (c.now - g.saved_at < UPLOAD_GAP_S) refuse(429, 'rate_limited');
    const to = waiting(g, c.now);
    const keep = g.backup_at === null || c.now - g.backup_at > AUTO_BACKUP_S;
    const guard = 'id = ? AND gen = ? AND holder = ? AND take_by IS ?', args = [g.id, g.gen, c.tokenHash, g.take_by];
    const writes = [];
    if (keep) writes.push(q(c, `INSERT INTO backups (game, at, gen, label, save, summary) SELECT id, ?, gen, label, save, summary FROM games WHERE ${guard}`, c.now, ...args));
    // stored, and handed to the device waiting for it when there is one (its code stays until that device has it)
    writes.push(to
      ? q(c, `UPDATE games SET save = ?, summary = ?, gen = gen + 1, saved_at = ?, backup_at = ?, holder = take_by, label = take_label,
            take_by = NULL, take_at = NULL, take_label = NULL WHERE ${guard}`, save, summary, c.now, keep ? c.now : g.backup_at, ...args)
      : q(c, `UPDATE games SET save = ?, summary = ?, gen = gen + 1, saved_at = ?, backup_at = ?, take_by = NULL, take_at = NULL,
            take_label = NULL WHERE ${guard}`, save, summary, c.now, keep ? c.now : g.backup_at, ...args));
    const res = await c.env.DB.batch(writes);
    if (res[res.length - 1].meta.changes) return [200, to ? { gen: g.gen + 1, released: true, to_label: g.take_label } : { gen: g.gen + 1 }];
    // something changed between the read and the write (a load, another upload): read again and decide again
  }
  throw new Error('the upload kept racing');
}
// ----- POST /v1/games/:id/code: a new code, the old one stops working: NEW CODE, and a device that just loaded the game
// (the code typed works until then, so an answer lost on the way never leaves a game nobody can reach)
async function newCode(c) {
  const g = await mine(c);
  const { words, res } = await withNewCode(c, (code) => q(c, 'UPDATE games SET code = ? WHERE id = ? AND holder = ?', code, g.id, c.tokenHash).run());
  if (!res.meta.changes) await mine(c);  // (moved meanwhile: says so)
  return [200, { code: words.join(' ') }];
}

// ----- POST /v1/games/:id/release: this device doesn't play it any more (START OVER, or it loaded another game). Its
// code still loads it
async function release(c) {
  const g = await mine(c);
  await q(c, 'UPDATE games SET holder = NULL, take_by = NULL, take_at = NULL, take_label = NULL WHERE id = ? AND holder = ?', g.id, c.tokenHash).run();
  return [200, {}];
}

// ----- POST /v1/load {code, label, v}: the typing device. A code that's three of the words and a game's loads it here:
// at once when nobody has it, its last upload is under a minute old, or its device can't be reached; otherwise the
// device that has it is asked (through the relay) for its last minutes, and this one asks again every 2 seconds (202)
// for up to 8. The device that had it goes back to the starters when it hears (its upload's answer, its next call).
// The code keeps working until the loading device, the game safely in, asks for a new one (POST /v1/games/:id/code):
// typed again meanwhile on that device, it hands the same game over again. v: the newest save this copy reads
async function load(c) {
  const label = checkLabel(c.body.label);
  const v = Number.isInteger(c.body.v) ? c.body.v : 0;
  const lim = await limit(c, 'wrong', 3600), all = await limit(c, 'wrong', 3600, true);
  // before looking: past either, guessing gets nothing (a right code too, until the hour is over)
  if ((await countOf(c, lim)) >= WRONG_CODES || (await countOf(c, all)) >= WRONG_ALL) refuse(429, 'rate_limited');
  const words = codeOf(c.body.code);
  const g = words ? await q(c, 'SELECT * FROM games WHERE code = ?', await codeHash(words)).first() : null;
  if (!g) {
    await c.env.DB.batch([countOne(c, lim), countOne(c, all)]);
    refuse(404, 'bad_code');
  }
  if (JSON.parse(g.summary).v > v) refuse(409, 'update_first');  // before it moves: a copy that can't read it keeps none
  for (let tries = 0; tries < 3; tries++) {
    const a = tries ? await gameOf(c, g.id) : g;
    if (!a) refuse(404, 'bad_code');
    if (a.holder === c.tokenHash) return [200, given(a)];
    const mineWaiting = a.take_by === c.tokenHash && a.holder !== null && c.now - a.take_at < TAKE_LAPSE_S;
    if (mineWaiting && c.now - a.take_at < TAKE_WAIT_S) return [202, { pending: true, wait: TAKE_WAIT_S - (c.now - a.take_at) }];
    // the load can wait for the holder: its last upload is over a minute old, and asking reached it
    if (!mineWaiting && a.holder !== null && c.now - a.saved_at > FRESH_S && (await nudge(c.env, a.holder.slice(0, 16))) > 0) {
      const r = await q(c, 'UPDATE games SET take_by = ?, take_at = ?, take_label = ? WHERE id = ? AND gen = ? AND holder = ?',
        c.tokenHash, c.now, label, a.id, a.gen, a.holder).run();
      if (r.meta.changes) return [202, { pending: true, wait: TAKE_WAIT_S }];
      continue;
    }
    // at once (nobody has it, a fresh upload, no lobby, the holder not reachable), or the 8 seconds are up
    const r = await q(c, `UPDATE games SET holder = ?, label = ?, take_by = NULL, take_at = NULL, take_label = NULL
        WHERE id = ? AND gen = ? AND holder IS ? AND take_by IS ?`, c.tokenHash, label, a.id, a.gen, a.holder, a.take_by).run();
    if (r.meta.changes) return [200, given(a)];
  }
  throw new Error('the load kept racing');
}

// the game as a load hands it over
const given = (g) => ({ game: g.id, gen: g.gen, save: g.save, saved_at: g.saved_at, summary: JSON.parse(g.summary) });

// asks the holder to upload now, through the relay's lobby (its devices keep a connection there): how many of the
// holder's connections it reached, 0 on any error or without the binding
export async function nudge(env, pushId) {
  if (!env.LOBBY) return 0;
  let timer;
  try {
    const lobby = env.LOBBY.get(env.LOBBY.idFromName('lobby'));
    const ask = lobby.fetch(new Request('https://lobby/nudge', {
      method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ p: pushId }),
    }));
    const late = new Promise((r) => { timer = setTimeout(r, NUDGE_MS, null); });
    const res = await Promise.race([ask, late]);
    if (!res || !res.ok) return 0;
    const { sent } = await res.json();
    return Number.isFinite(sent) && sent > 0 ? sent : 0;
  } catch {
    return 0;
  } finally {
    clearTimeout(timer);
  }
}

// ----- the daily cron: old counters; each game's newest 12 auto backups stay; a game no device has, untouched for a
// year, goes with its backups. A game a device has is never deleted
export async function sweep(env, now) {
  const c = { env };
  const left = 'SELECT id FROM games WHERE holder IS NULL AND saved_at < ?';
  await env.DB.batch([
    q(c, 'DELETE FROM limits WHERE until <= ?', now),
    q(c, `DELETE FROM backups WHERE id IN (SELECT id FROM
            (SELECT id, ROW_NUMBER() OVER (PARTITION BY game ORDER BY at DESC, id DESC) AS n FROM backups) WHERE n > ?)`, AUTO_KEEP),
    q(c, `DELETE FROM backups WHERE game IN (${left})`, now - LEFT_S),
    q(c, `DELETE FROM games WHERE id IN (${left})`, now - LEFT_S),
  ]);
}
