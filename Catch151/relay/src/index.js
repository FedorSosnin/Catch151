// The buddy relay: lets Catch 151 in a browser (which can't send the Knomi's local Wi-Fi
// messages) meet Knomis, Macs and other browsers on the same home network.
//
// It only passes along the game's own buddy messages (65 bytes, "PKG1", see buddy.h) between
// devices that share an internet address, as devices on one home Wi-Fi do. Battles, trades and
// every check on the messages stay on the devices, exactly as on the Wi-Fi. It stores one thing:
// the heaviest fish anyone has landed (below).
//
//   wss://<relay>/ws?v4=<the device's public IPv4, when it connects over IPv6>
//
// A computer or phone usually connects over IPv6, where every device has its own address, while a
// Knomi uses the home's shared IPv4: devices look their IPv4 up and send it, and are grouped by it.
// Text frames from the relay tell each device how many others share its group: {"n": 2}. A device
// that is alone sends nothing, which keeps the relay within Cloudflare's free plan.
//
//   https://<relay>/stats  ->  {"online": 12}
//
// How many devices are connected right now, all of them together (Knomis on Wi-Fi, the Mac and
// Windows apps, open browser tabs). Only the number: nothing about who or where.
//
// And the heaviest fish anyone has landed in Reel Fishing: {"online": 12, "fish": {...}, "biggest":
// "621.7 lb Gyarados"}. Each device tells the relay its own heaviest (a BM_FISH message, only to the
// relay) when it connects and when it lands a heavier one; the relay keeps the heaviest of all.
//
// And the leaderboard (board.js): each game's best ten, with the gamer tag each came with and the day
// ({"board": {"games": [...], "fish": [...], "kinds": [...]}} in /stats), from BM_SCORE messages (and
// BM_FISH for the fish: each device's heaviest, and since 2.2.11 its heaviest of each kind, for each
// kind's record), and as a picture for the README:
//
//   https://<relay>/board.svg
//
// It keeps the scores, the tags, the days and a hash of each device's id (one entry a device), nothing
// about who or where. A device's Games menu shows each game's best three on its leaderboard pages: it asks (a BM_BOARD,
// to the relay alone) and the relay answers each game in a BM_BOARD of its own, to it alone (board.js boardReply()).

import { MON, BM_SCORE, GAMES, SEASON, seasonOf, scoreReport, boardAdd, recordAdd, boardSvg, tagOf, idHash, tagShown, named, topReply, BM_BOARD, BOARD_ALL, BOARD_GAMES, boardAsk, boardReply, removeId, removeRecordsOf, BM_CLOUD, cloudNudge } from './board.js';

const MSG_SIZE = 65;
const MAX_PER_GROUP = 16;  // a home has a few devices: more is someone filling a group on purpose
const RATE_PER_S = 8;      // the game sends a few messages a second at most, during a battle
const BURST = 16;
const STATS_CACHE_S = 60;  // the count is kept a minute: looking often doesn't wake the lobby each time
const BOARD_CACHE_S = 300; // the board's picture: five minutes (GitHub keeps its own copy a while too)
const LIVE_MS = 120000;     // a connection counts as a player on now when heard from within this (pings: 45 s)
// Against misuse (a review, 2026-11-28). The relay can't tell the game from a script sending the same messages, so
// these keep any one address from doing much, keep a home's group its own, and keep the free plan's storage writes for
// everyone. The game never comes near them; what one turns away, a device sends again when it next connects
const MAX_CLAIMED = 4;          // devices in a home's IPv4 group on their word (over IPv6, it can't be checked)
const CLAIMS_PER_DAY = 4;       // different IPv4s one address may join on its word in a day: no going round homes
const ADDR_RATE_PER_S = 16;     // the messages of all one address's connections together (each its own 8 too)
const ADDR_BURST = 32;
const CHANGES_PER_DAY = 200;    // leaderboard changes one address may make in a day (a new gamer tag sends ~30 at once)
const WRITES_PER_DAY = 20000;   // storage writes in a day, all together (the free plan's are 100,000)
const LIMIT_ADDRS = 2000;       // addresses the day's limits keep: past that, a new one makes no changes until tomorrow
export const utcDay = (now) => new Date(now).toISOString().slice(0, 10);
// the address a connection's limits go by: its IPv4, or its IPv6 /48 (one customer's; an IPv6 home has many /64s)
export function addrKey(group) {
  if (!group || !group.startsWith('6:')) return group || '';
  return group.split(':').slice(0, 4).join(':');
}
// the admin's key, compared in constant time
export function sameKey(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string' || !b || a.length !== b.length) return false;
  let d = 0;
  for (let i = 0; i < a.length; i++) d |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return d === 0;
}
// heard from lately: its last ping answered (pong) or its last message (at), within LIVE_MS of now
export const liveSince = (pong, at, now) => Math.max(pong, at) > now - LIVE_MS;

// A device's own key (src/buddy.h BUDDY_KEY_LEN, 2.2.23): 8 random bytes at offset 46 of its BM_SCORE and BM_FISH,
// made once on the device and never shown to anyone (those two are never passed on). The first key an id comes with is
// kept, as a hash (storage 'key:<id>'), and from then on that id's scores and fish are taken only with it (keyOk()):
// knowing a device's id (its buddies see it) is no longer enough to change its entries or its tag. None (all zeros:
// the copies before 2.2.23) is taken only for an id with no key kept, until its device updates
export const KEY_AT = 46, KEY_LEN = 8;
export function keyOf(data) {
  const k = new Uint8Array(data, KEY_AT, KEY_LEN);
  return k.some((b) => b) ? k : null;
}
export async function keyHash(k) {
  const d = new Uint8Array(await crypto.subtle.digest('SHA-256', k));
  return [...d.slice(0, 16)].map((b) => b.toString(16).padStart(2, '0')).join('');
}

// Reel Fishing (src/fishing.h): the Beach's water Pokemon and their Pokedex weights in tenths of a kg. A fish
// weighs 0.8 to 1.2 times its kind's, so a report over 1.2 times can't be real and is ignored
const BM_FISH = 17;  // src/buddy.h
export const FISH = {
  90: ['Shellder', 40], 98: ['Krabby', 65], 116: ['Horsea', 80], 129: ['Magikarp', 100], 60: ['Poliwag', 124],
  54: ['Psyduck', 196], 79: ['Slowpoke', 360], 118: ['Goldeen', 150], 61: ['Poliwhirl', 200], 117: ['Seadra', 250],
  120: ['Staryu', 345], 119: ['Seaking', 390], 72: ['Tentacool', 455], 73: ['Tentacruel', 550], 99: ['Kingler', 600],
  55: ['Golduck', 766], 80: ['Slowbro', 785], 121: ['Starmie', 800], 86: ['Seel', 900], 87: ['Dewgong', 1200],
  91: ['Cloyster', 1325], 131: ['Lapras', 2200], 130: ['Gyarados', 2350],
};

// a BM_FISH message's fish ({ kg10, dex, shiny }), or null if it isn't one that can be caught
export function fishReport(data) {
  if (!(data instanceof ArrayBuffer) || data.byteLength !== MSG_SIZE) return null;
  const v = new DataView(data);
  if (v.getUint8(5) !== BM_FISH) return null;
  const dex = v.getInt16(22, true), shiny = v.getUint8(25) === 1, kg10 = v.getUint16(26, true);
  const kind = FISH[dex];
  if (!kind || kg10 < 1 || kg10 * 5 > kind[1] * 6) return null;
  return { kg10, dex, shiny };
}

// as the game shows it: tenths of a pound, rounded (fishLb10() in src/fishing.h)
const lb = (kg10) => Math.floor((kg10 * 22046 + 5000) / 10000) / 10;
export function fishText(f) {
  if (!f || !FISH[f.dex]) return 'none yet';
  const lb10 = Math.floor((f.kg10 * 22046 + 5000) / 10000);
  return `${Math.floor(lb10 / 10)}.${lb10 % 10} lb ${f.shiny ? 'shiny ' : ''}${FISH[f.dex][0]}`;
}

// the board as /stats shows it: each game's best ten and the fish's, the tags as they show (**** for a rude one), no
// ids, none without a tag (board.js named()); and each kind of fish's record, every kind in Pokedex order (lb null: none
// landed yet, or its record has no tag)
export function boardPublic(scores, fishTop, fishKinds = {}) {
  return {
    games: Object.keys(GAMES).map((g) => ({
      game: +g, name: GAMES[g].name,
      top: named(scores[g] || []).map((e) => ({ tag: tagShown(e.tag), score: e.score, shown: GAMES[g].show(e.score), day: e.day,
        ...(GAMES[g].with && e.dex ? { dex: e.dex, mon: MON[e.dex] } : {}),  // (Berry Defend: the Pokemon it was made with,
        ...(GAMES[g].with && e.wave ? { wave: e.wave } : {}) })),              //  and the wave it reached)
    })),
    fish: named(fishTop).map((e) => ({ tag: tagShown(e.tag), lb: lb(e.score), kind: FISH[e.dex][0], shiny: e.shiny, day: e.day })),
    kinds: Object.keys(FISH).map((d) => {
      const e = fishKinds[d];
      return e && e.tag ? { dex: +d, kind: FISH[d][0], lb: lb(e.score), shiny: e.shiny, tag: tagShown(e.tag), day: e.day } : { dex: +d, kind: FISH[d][0], lb: null };
    }),
  };
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === '/ws') {
      if (request.headers.get('Upgrade') !== 'websocket') return new Response('expected a websocket', { status: 426 });
      const keys = groupKeys(request.headers.get('CF-Connecting-IP') || '', url.searchParams.get('v4'));
      if (!keys.length) return new Response('no address', { status: 400 });
      const lobby = env.LOBBY.get(env.LOBBY.idFromName('lobby'));
      const fwd = new Request(request);
      fwd.headers.set('X-Groups', keys.join(','));
      // cloud save's push id (?p=, 16 hex: SAVES.md), so the saves Worker can ask this device for its latest save
      fwd.headers.delete('X-Push');
      const push = url.searchParams.get('p');
      if (push && /^[0-9a-f]{16}$/.test(push)) fwd.headers.set('X-Push', push);
      return lobby.fetch(fwd);
    }
    if (url.pathname.startsWith('/admin/')) {
      // the board's admin, to take a fake entry off by hand (README): only with the key set as this Worker's secret
      // (wrangler secret put ADMIN_KEY) and sent as "Authorization: Bearer <key>"; without the secret it isn't there
      const auth = (request.headers.get('Authorization') || '').replace(/^Bearer /, '');
      if (!sameKey(auth, env.ADMIN_KEY)) return new Response('not found', { status: 404 });
      const lobby = env.LOBBY.get(env.LOBBY.idFromName('lobby'));
      return lobby.fetch(new Request(url.origin + url.pathname, request));
    }
    if (url.pathname === '/stats' || url.pathname === '/board.svg') {
      const svg = url.pathname === '/board.svg';
      const cache = caches.default;
      const key = new Request(url.origin + url.pathname);
      let res = await cache.match(key);
      if (!res) {
        const lobby = env.LOBBY.get(env.LOBBY.idFromName('lobby'));
        // (board: none from a lobby still on the code from before the leaderboard, for a moment after a deploy)
        const { online, fish, board = { games: [], fish: [], kinds: [] } } = await (await lobby.fetch(new Request(url.origin + '/stats'))).json();
        const big = fish && FISH[fish.dex] ? { lb: lb(fish.kg10), kind: FISH[fish.dex][0], shiny: fish.shiny, day: fish.day } : null;
        res = new Response(svg ? boardSvg(board) : JSON.stringify({ online, fish: big, biggest: fishText(fish), board }), {
          headers: {
            'content-type': svg ? 'image/svg+xml' : 'application/json',
            'cache-control': `public, max-age=${svg ? BOARD_CACHE_S : STATS_CACHE_S}`,
            'access-control-allow-origin': '*',  // a dashboard on another site can read it (the scores page does)
          },
        });
        await cache.put(key, res.clone());
      }
      return res;
    }
    return new Response('Catch 151 buddy relay. See https://github.com/FedorSosnin/Catch151\n', {
      headers: { 'content-type': 'text/plain' },
    });
  },
};

const V4 = /^(25[0-5]|2[0-4]\d|1?\d?\d)(\.(25[0-5]|2[0-4]\d|1?\d?\d)){3}$/;

// the groups a device belongs to: its IPv4, or its IPv6 /64 (one home network) plus the IPv4 it
// reports. A reported IPv4 is only taken from IPv6 connections, which can't show it themselves.
export function groupKeys(ip, claimed) {
  if (V4.test(ip)) return ['4:' + ip];
  if (!ip.includes(':')) return [];
  const keys = ['6:' + expand6(ip).slice(0, 4).join(':')];
  if (claimed && V4.test(claimed)) keys.push('4:' + claimed);
  return keys;
}

function expand6(ip) {
  const [head, tail = ''] = ip.split('::');
  const a = head ? head.split(':') : [];
  const b = tail ? tail.split(':') : [];
  const fill = ip.includes('::') ? Array(8 - a.length - b.length).fill('0') : [];
  return [...a, ...fill, ...b].map((h) => h.toLowerCase().replace(/^0+(?=.)/, ''));
}

export function validMessage(data) {
  if (!(data instanceof ArrayBuffer) || data.byteLength !== MSG_SIZE) return false;
  const b = new Uint8Array(data);
  return b[0] === 0x50 && b[1] === 0x4b && b[2] === 0x47 && b[3] === 0x31;  // "PKG1"
}

// One object holds every connection (with WebSocket hibernation, idle ones cost nothing). Each
// socket is tagged with its groups, so finding who shares a group is a lookup, not a scan.
export class Lobby {
  constructor(ctx) {
    this.ctx = ctx;
    // devices keep their connection open with a "ping" now and then; answered here without waking
    // the object, so keeping a quiet connection open costs nothing
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair('ping', 'pong'));
  }

  // the leaderboard: each game's top ten ({ game: [entry] }), the fish's, and each kind of fish's record ({ dex:
  // entry }), from storage once. Kept under the season's keys (board.js SEASON): the board before it started over is
  // still in storage, as scores, fishTop and fish, and nothing reads it. The kinds' records came after the top ten
  // (2.2.11): they start from its fish
  async board() {
    if (this.scores === undefined) {
      this.scores = (await this.ctx.storage.get('scores' + SEASON)) || {};
      this.fishTop = (await this.ctx.storage.get('fishTop' + SEASON)) || [];
      this.fishKinds = await this.ctx.storage.get('fishKinds' + SEASON);
      if (!this.fishKinds) {
        this.fishKinds = {};
        for (const e of this.fishTop) recordAdd(this.fishKinds, e.dex, { ...e });
      }
      this.blocked = (await this.ctx.storage.get('blocked')) || [];  // ids taken off by hand (admin())
    }
    return { scores: this.scores, fishTop: this.fishTop, fishKinds: this.fishKinds, blocked: this.blocked };
  }

  async fetch(request) {
    const path = new URL(request.url).pathname;
    // cloud save's instant hand-over: only the saves Worker reaches this (through its LOBBY binding; this Worker's own
    // fetch passes on /ws, and /admin/ with the key, alone). Each connection with that push id is told to send its save now
    if (path === '/nudge') {
      const { p } = await request.json().catch(() => ({}));
      let sent = 0;
      if (typeof p === 'string' && /^[0-9a-f]{16}$/.test(p))
        for (const ws of this.ctx.getWebSockets('p:' + p)) {
          try {
            ws.send(cloudNudge());
            sent++;
          } catch (e) {}
        }
      return Response.json({ sent });
    }
    if (path === '/stats') {  // each socket once, whatever its groups
      const { scores, fishTop, fishKinds } = await this.board();
      const f = named(fishTop)[0];  // the biggest fish (the README's badge): the board's first with a tag
      const fish = f ? { kg10: f.score, dex: f.dex, shiny: f.shiny, day: f.day } : null;
      return Response.json({ online: this.liveCount(Date.now()), fish, board: boardPublic(scores, fishTop, fishKinds) });
    }
    if (path.startsWith('/admin/')) return this.admin(path, request);  // (only from the Worker, once the key was right)
    const ok = await this.admit((request.headers.get('X-Groups') || '').split(',').filter(Boolean), Date.now());
    if (!ok) return new Response('group full', { status: 429 });
    const pair = new WebSocketPair();
    const [client, server] = Object.values(pair);
    const push = request.headers.get('X-Push');  // (a tag of its own, apart from the groups the counts go by)
    this.ctx.acceptWebSocket(server, push ? [...ok.tags, 'p:' + push] : ok.tags);
    server.serializeAttachment({ groups: ok.groups, tokens: BURST, at: Date.now() });
    this.announce(ok.groups);
    return new Response(null, { status: 101, webSocket: client });
  }

  // A connection's groups, and its socket's tags: its own group (by its address), unless MAX_PER_GROUP of its own are
  // on already (null: 'group full'); and the IPv4 it says it shares too, only while that group has fewer than
  // MAX_CLAIMED there on their word and this address hasn't joined more than CLAIMS_PER_DAY on its word today.
  // Those on their word are tagged c:<group> and never fill a group: its own devices are counted apart. (Before, a
  // stranger could say any home's IPv4, see its devices' ids, and fill it so its Knomis got 'group full'.)
  async admit(groups, now) {
    const [own, claim] = groups;
    if (!own) return null;
    if (this.ctx.getWebSockets(own).length - this.ctx.getWebSockets('c:' + own).length >= MAX_PER_GROUP) return null;
    const ok = { groups: [own], tags: [own] };
    if (claim && claim !== own && this.ctx.getWebSockets('c:' + claim).length < MAX_CLAIMED && (await this.claimOk(own, claim, now))) {
      ok.groups.push(claim);
      ok.tags.push(claim, 'c:' + claim);
    }
    return ok;
  }
  async claimOk(own, claim, now) {
    const lim = await this.limits(now), addr = addrKey(own);
    const list = lim.claims[addr];
    if (list && list.includes(claim)) return true;
    if ((list && list.length >= CLAIMS_PER_DAY) || (!list && this.limitAddrs(lim) >= LIMIT_ADDRS) || !this.spend(now, 1)) return false;
    (lim.claims[addr] = list || []).push(claim);
    await this.ctx.storage.put('limits', lim);
    return true;
  }

  // The day's limits per address (kept in storage, so a quiet spell that empties the object's memory doesn't reset
  // them): the IPv4s each joined on its word, and its changes to the board
  async limits(now) {
    const day = utcDay(now);
    if (this.lim === undefined) this.lim = (await this.ctx.storage.get('limits')) || null;
    if (!this.lim || this.lim.day !== day) this.lim = { day, claims: {}, changes: {} };
    return this.lim;
  }
  limitAddrs(lim) { return Object.keys(lim.claims).length + Object.keys(lim.changes).length; }
  // a change to the board from this address, rows: its writes. Within the address's day (CHANGES_PER_DAY) and the
  // day's writes; counted if so
  async allow(addr, now, rows) {
    const lim = await this.limits(now);
    const n = lim.changes[addr];
    if (n >= CHANGES_PER_DAY || (n === undefined && this.limitAddrs(lim) >= LIMIT_ADDRS) || !this.spend(now, rows)) return false;
    lim.changes[addr] = (n || 0) + 1;
    return true;
  }
  // the day's storage writes, all together: false once they're used (the board then holds still until the next day;
  // buddies meet as before). Kept in memory: it only empties when nothing happens
  spend(now, rows) {
    const day = utcDay(now);
    if (!this.writes || this.writes.day !== day) this.writes = { day, n: 0 };
    if (this.writes.n + rows > WRITES_PER_DAY) return false;
    this.writes.n += rows;
    return true;
  }
  // the messages of all one address's connections together (a socket's own bucket is in its attachment): false if
  // there are too many. In memory (a quiet spell resets it, which is harmless)
  addrTokens(addr, now) {
    const m = this.buckets || (this.buckets = new Map());
    if (m.size > 4096) m.clear();
    let b = m.get(addr);
    if (!b) m.set(addr, (b = { tokens: ADDR_BURST, at: now }));
    b.tokens = Math.min(ADDR_BURST, b.tokens + ((now - b.at) / 1000) * ADDR_RATE_PER_S);
    b.at = now;
    return b;
  }

  // the key kept for an id (keyHash()), or null: none yet. From storage once, then in memory
  async keyFor(id) {
    if (!this.keys || this.keys.size > 20000) this.keys = new Map();
    if (!this.keys.has(id)) this.keys.set(id, (await this.ctx.storage.get('key:' + id)) || null);
    return this.keys.get(id);
  }
  // May this BM_SCORE or BM_FISH speak for its id? With the id's key; with none, only while the id has no key kept (a
  // copy from before 2.2.23). An id's first key is kept, a change to the board within the address's day (allow()). False:
  // dropped, as a lost message
  async keyOk(id, data, addr, now) {
    const k = keyOf(data), kept = await this.keyFor(id);
    if (!k) return !kept;
    const h = await keyHash(k);
    if (kept) return sameKey(h, kept);
    if (!(await this.allow(addr, now, 2))) return false;
    this.keys.set(id, h);
    await this.ctx.storage.put('key:' + id, h);
    await this.ctx.storage.put('limits', this.lim);
    return true;
  }

  // The board's admin (README "Taking an entry off"): reached only through the Worker with the key.
  //   GET  /admin/board    everything kept, with each entry's id (a hash of the device's), and the day's limits
  //   POST /admin/remove   {"id": "<id>"}: its entries off every board and its kinds' records, and its reports
  //                        not taken again (a kind's record taken off isn't replaced until one is landed again)
  //   POST /admin/unblock  {"id": "<id>"}: its reports taken again
  //   POST /admin/forget   {"id": "<id>"}: its key forgotten (keyOk()), so the next one it comes with is kept: for a
  //                        player whose board lost its key (its whole flash erased), whose scores aren't taken since
  async admin(path, request) {
    const { scores, fishTop, fishKinds, blocked } = await this.board();
    if (path === '/admin/board' && request.method === 'GET')
      return Response.json({ scores, fishTop, fishKinds, blocked, limits: this.lim || null, writes: this.writes || null });
    if (request.method !== 'POST' || !['/admin/remove', '/admin/unblock', '/admin/forget'].includes(path)) return new Response('not found', { status: 404 });
    let body = null;
    try { body = await request.json(); } catch (e) {}
    const id = body && typeof body.id === 'string' && /^[0-9a-f]{1,8}$/.test(body.id) ? body.id : null;
    if (!id) return new Response('{"id": "<an entry\'s id, as /admin/board shows it>"}', { status: 400 });
    if (path === '/admin/forget') {
      const had = !!(await this.keyFor(id));
      await this.ctx.storage.delete('key:' + id);
      this.keys.set(id, null);
      return Response.json({ id, forgotten: had });
    }
    if (path === '/admin/unblock') {
      const i = blocked.indexOf(id);
      if (i >= 0) blocked.splice(i, 1), await this.ctx.storage.put('blocked', blocked);
      return Response.json({ id, blocked: false });
    }
    let games = false;
    for (const g of Object.keys(scores)) games = removeId(scores[g], id) || games;
    const fish = removeId(fishTop, id), kinds = removeRecordsOf(fishKinds, id);
    if (games) await this.ctx.storage.put('scores' + SEASON, scores);
    if (fish) await this.ctx.storage.put('fishTop' + SEASON, fishTop);
    if (kinds) await this.ctx.storage.put('fishKinds' + SEASON, fishKinds);
    if (!blocked.includes(id)) blocked.push(id), await this.ctx.storage.put('blocked', blocked);
    return Response.json({ id, removed: games || fish || kinds, blocked: true });
  }

  // the players on now: connections heard from in the last LIVE_MS (a device pings every 45 s), so one whose
  // Wi-Fi dropped without saying goodbye, still open here for a while, isn't counted
  liveCount(now) {
    let n = 0;
    for (const ws of this.ctx.getWebSockets()) {
      const pong = this.ctx.getWebSocketAutoResponseTimestamp(ws);
      const a = ws.deserializeAttachment() || {};
      if (liveSince(pong ? pong.getTime() : 0, a.at || 0, now)) n++;
    }
    return n;
  }

  // everyone sharing a group with ws (itself and one that is leaving excluded), each once
  others(ws, groups, gone) {
    const seen = new Set();
    for (const g of groups) for (const o of this.ctx.getWebSockets(g)) if (o !== ws && o !== gone) seen.add(o);
    return seen;
  }

  // tells every socket in these groups how many others it can reach now
  announce(groups, gone) {
    const touched = new Set();
    for (const g of groups) for (const s of this.ctx.getWebSockets(g)) if (s !== gone) touched.add(s);
    for (const s of touched) {
      const a = s.deserializeAttachment();
      try { s.send(JSON.stringify({ n: this.others(s, a.groups, gone).size })); } catch (e) {}
    }
  }

  async webSocketMessage(ws, data) {
    if (!validMessage(data)) return;  // text and anything else: ignored
    const a = ws.deserializeAttachment();
    const now = Date.now();
    a.tokens = Math.min(BURST, a.tokens + ((now - a.at) / 1000) * RATE_PER_S);
    a.at = now;
    const addr = addrKey(a.groups[0]), b = this.addrTokens(addr, now);
    if (a.tokens < 1 || b.tokens < 1) return;  // too fast (this connection, or its address's together): dropped, like a lost Wi-Fi packet
    a.tokens -= 1;
    b.tokens -= 1;
    ws.serializeAttachment(a);
    const type = new Uint8Array(data)[5];
    if (type === BM_CLOUD) return;  // the relay's own, never a device's to pass on
    // The board's changes are worked out on a copy and kept only within the address's day and the day's writes
    // (allow()); one turned away comes again when the device next connects (it sends all its bests then)
    if (type === BM_FISH) {  // a device's heaviest fish since the board started over, or of a kind: the board's; never passed on
      const f = fishReport(data);
      if (!f || seasonOf(data) !== SEASON) return;  // (unmarked: an all-time one from 2.2.9 or before)
      const from = new DataView(data).getUint32(6, true), id = idHash(from), tag = tagOf(new Uint8Array(data, 34, 12));
      if (!tag) return;  // no tag, no place (board.js named())
      const { fishTop, fishKinds, blocked } = await this.board();
      if (blocked.includes(id)) return;  // taken off by hand (admin()): not taken again
      if (!(await this.keyOk(id, data, addr, now))) return;  // not with its device's key
      const e = { id, tag, score: f.kg10, dex: f.dex, shiny: f.shiny, day: utcDay(now) };
      const top = fishTop.map((o) => ({ ...o })), kinds = {};
      for (const [k, o] of Object.entries(fishKinds)) kinds[k] = o && { ...o };
      const t = boardAdd(top, { ...e }), k = recordAdd(kinds, f.dex, { ...e });  // (a device's heaviest; its kind's record)
      if ((t || k) && (await this.allow(addr, now, 1 + t + k))) {
        if (t) this.fishTop = top, await this.ctx.storage.put('fishTop' + SEASON, top);
        if (k) this.fishKinds = kinds, await this.ctx.storage.put('fishKinds' + SEASON, kinds);
        await this.ctx.storage.put('limits', this.lim);
      }
      const fishFirst = named(this.fishTop)[0];
      if (fishFirst && fishFirst.id === id) this.tellTop(ws, from, 5, fishFirst.score);  // the heaviest of all: Reel Fishing's first
      return;
    }
    if (type === BM_SCORE) {  // a game's best, with the gamer tag: the board's; never passed on
      const s = scoreReport(data, MSG_SIZE);
      if (!s || !s.tag) return;  // (no tag, no place: board.js named())
      const { scores, blocked } = await this.board();
      if (blocked.includes(s.id)) return;  // taken off by hand (admin()): not taken again
      if (!(await this.keyOk(s.id, data, addr, now))) return;  // not with its device's key
      const list = (scores[s.game] || []).map((o) => ({ ...o }));
      const made = { ...(s.dex ? { dex: s.dex } : {}), ...(s.wave ? { wave: s.wave } : {}) };  // (Berry Defend's Pokemon and wave)
      if (boardAdd(list, { id: s.id, tag: s.tag, score: s.score, day: utcDay(now), ...made }) && (await this.allow(addr, now, 2))) {
        scores[s.game] = list;
        await this.ctx.storage.put('scores' + SEASON, scores);
        await this.ctx.storage.put('limits', this.lim);
      }
      const first = named(scores[s.game] || [])[0];
      if (first && first.id === s.id) this.tellTop(ws, new DataView(data).getUint32(6, true), s.game, s.score);
      return;
    }
    if (type === BM_BOARD) {  // a device asking for the board: each game's best three, to it alone; never passed on
      const ask = boardAsk(data, MSG_SIZE);
      if (!ask) return;
      const { scores, fishTop } = await this.board();
      for (const g of BOARD_GAMES) {
        if (ask.kind !== BOARD_ALL && ask.kind !== g) continue;
        try { ws.send(boardReply(ask.from, g, g === 5 ? fishTop : scores[g] || [])); } catch (e) {}
      }
      return;
    }
    for (const o of this.others(ws, a.groups)) {
      try { o.send(data); } catch (e) {}
    }
  }

  // tells a device its best is the first of its game's ten (its high score medal: the game gives it once). A copy
  // older than the leaderboard drops it (BM_SCORE is past its BM_END)
  tellTop(ws, from, game, score) {
    if (from === 0) return;
    try { ws.send(topReply(from, game, score)); } catch (e) {}
  }

  async webSocketClose(ws) {
    const a = ws.deserializeAttachment();
    try { ws.close(); } catch (e) {}
    if (a) this.announce(a.groups, ws);
  }

  async webSocketError(ws) {
    await this.webSocketClose(ws);
  }
}
