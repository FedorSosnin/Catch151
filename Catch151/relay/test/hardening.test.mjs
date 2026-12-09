// The relay against misuse (a review, 2026-11-28; src/index.js): a home's group stays its own, one address can't do
// much, the day's storage writes are kept for everyone, and the board's admin can take a fake entry off.
// Run with  node --test relay/test/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { BM_SCORE, BM_BOARD, BOARD_ALL, SEASON, idHash, named } from '../src/board.js';
import relay, { Lobby, addrKey, sameKey, utcDay, keyOf, keyHash } from '../src/index.js';

globalThis.WebSocketRequestResponsePair ??= class {};
const BM_FISH = 17, BM_HELLO = 1;

// a 65-byte buddy message as the game builds it (src/buddy.h)
function msg(type, { from = 1234, session = 0, kind = 0, dex = 0, level = 0, hp = 0, nick = '', key = null } = {}) {
  const b = new ArrayBuffer(65), v = new DataView(b);
  'PKG1'.split('').forEach((c, i) => v.setUint8(i, c.charCodeAt(0)));
  v.setUint8(5, type);
  v.setUint32(6, from, true);
  v.setUint32(14, session, true);
  v.setUint8(18, kind);
  v.setUint8(20, SEASON);
  v.setInt16(22, dex, true);
  v.setUint8(24, level);
  v.setUint16(26, hp, true);
  [...nick].forEach((c, i) => v.setUint8(34 + i, c.charCodeAt(0)));
  if (key) key.forEach((x, i) => v.setUint8(46 + i, x));  // (the device's key, 2.2.23: buddy.h BUDDY_KEY_LEN)
  return b;
}

// the Durable Object's state, as the tests need it: storage (copies, as the real one keeps), and sockets with tags
function newLobby(store = new Map()) {
  const socks = [];
  const ctx = {
    store, socks, puts: 0,
    storage: {
      get: async (k) => structuredClone(store.get(k)),
      put: async (k, v) => { store.set(k, structuredClone(v)); ctx.puts++; },
      delete: async (k) => store.delete(k),
    },
    setWebSocketAutoResponse() {},
    getWebSockets: (tag) => socks.filter((s) => !tag || s.tags.includes(tag)),
    acceptWebSocket(ws, tags) { ws.tags = tags; socks.push(ws); },
  };
  return { ctx, lobby: new Lobby(ctx) };
}
function sock(groups) {
  return {
    a: { groups, tokens: 16, at: Date.now() }, got: [],
    deserializeAttachment() { return this.a; },
    serializeAttachment(a) { this.a = a; },
    send(d) { this.got.push(d); },
  };
}
// a connection as the relay takes it (Lobby.fetch(): admit(), then the socket with its tags), or null: 'group full'
async function connect(lobby, ctx, groups) {
  const ok = await lobby.admit(groups, Date.now());
  if (!ok) return null;
  const ws = sock(ok.groups);
  ctx.acceptWebSocket(ws, ok.tags);
  return ws;
}

test('limits go by an IPv4, or an IPv6 /48 (a home has many /64s)', () => {
  assert.equal(addrKey('4:81.2.69.160'), '4:81.2.69.160');
  assert.equal(addrKey('6:2a02:c7c:5a3f:9f00'), '6:2a02:c7c:5a3f');
  assert.equal(addrKey('6:2a02:c7c:5a3f:1'), '6:2a02:c7c:5a3f');  // another /64 of the same home: the same
  assert.equal(addrKey(''), '');
});

test('a home\'s group stays its own: those on their word are four at most and never fill it', async () => {
  const { ctx, lobby } = newLobby();
  const home = '4:81.2.69.160';
  // strangers on IPv6, each saying they share the home's IPv4 (each from its own /48, so the day's claims don't stop them)
  const claimed = [];
  for (let i = 0; i < 8; i++) claimed.push(await connect(lobby, ctx, [`6:2001:db8:${i}:1`, home]));
  assert.ok(claimed.every(Boolean));  // each still connects, with its own group
  assert.equal(claimed.filter((w) => w.a.groups.includes(home)).length, 4);  // only four join the home on their word
  // the home's own devices: all sixteen still get on
  const own = [];
  for (let i = 0; i < 16; i++) own.push(await connect(lobby, ctx, [home]));
  assert.ok(own.every(Boolean));
  assert.equal(await connect(lobby, ctx, [home]), null);  // the seventeenth of its own: full
  // a home's device hears the four on their word, as before (a computer on IPv6 meets the Knomi on its Wi-Fi)
  await lobby.webSocketMessage(claimed[0], msg(BM_HELLO, { from: 9 }));
  assert.equal(own[0].got.length, 1);
});

test('one address joins at most four IPv4s on its word a day, kept through a quiet spell', async () => {
  const store = new Map();
  let { ctx, lobby } = newLobby(store);
  const me = '6:2a02:c7c:5a3f:9f00';
  for (let i = 1; i <= 4; i++) assert.ok((await connect(lobby, ctx, [me, `4:10.0.0.${i}`])).a.groups.length === 2);
  assert.equal((await connect(lobby, ctx, [me, '4:10.0.0.5'])).a.groups.length, 1);  // a fifth home: not joined
  assert.equal((await connect(lobby, ctx, [me, '4:10.0.0.2'])).a.groups.length, 2);  // one of its four again: fine
  assert.equal((await connect(lobby, ctx, ['6:2a02:c7c:5a3f:1', '4:10.0.0.6'])).a.groups.length, 1);  // another /64 of it: the same /48
  // the object emptied from memory (a quiet spell): the day's claims are still there
  ({ ctx, lobby } = newLobby(store));
  assert.equal((await connect(lobby, ctx, [me, '4:10.0.0.7'])).a.groups.length, 1);
  // the next day: four again
  lobby.lim.day = '2000-01-01';
  assert.equal((await connect(lobby, ctx, [me, '4:10.0.0.7'])).a.groups.length, 2);
});

test('an address\'s connections together send 16 a second at most (more connections don\'t give more)', async () => {
  const { ctx, lobby } = newLobby();
  const home = '4:81.2.69.160';
  const listener = await connect(lobby, ctx, ['4:9.9.9.9', home]);  // (another address, in the group on its word)
  const senders = [];
  for (let i = 0; i < 6; i++) senders.push(await connect(lobby, ctx, [home]));
  for (const s of senders) for (let i = 0; i < 16; i++) await lobby.webSocketMessage(s, msg(BM_HELLO, { from: 100 + i }));
  // each alone could pass its 16 (6 x 16 = 96); all of them together pass the address's 32
  assert.ok(listener.got.length <= 33 && listener.got.length >= 32, `${listener.got.length} passed`);
});

test('the board: an address makes 200 changes a day at most; another address isn\'t held up; turned-away ones come later', async () => {
  const store = new Map();
  let { ctx, lobby } = newLobby(store);
  const a = await connect(lobby, ctx, ['4:81.2.69.160']), b = await connect(lobby, ctx, ['4:9.9.9.9']);
  // a script flipping one entry's tag: each a change, each a write
  for (let i = 0; i < 260; i++) {
    a.a.tokens = 16, lobby.buckets?.clear();  // (past the message limits: the board's own is what's tried here)
    await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 6, session: 500, nick: i % 2 ? 'AAAA' : 'BBBB' }));
  }
  assert.equal(lobby.lim.changes['4:81.2.69.160'], 200);
  assert.equal(store.get('limits').changes['4:81.2.69.160'], 200);  // kept in storage
  const before = JSON.stringify(store.get('scores' + SEASON));
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 78, kind: 0, session: 99, nick: 'NEWB' }));
  assert.equal(JSON.stringify(store.get('scores' + SEASON)), before);  // turned away
  // another address: on as usual
  await lobby.webSocketMessage(b, msg(BM_SCORE, { from: 5, kind: 0, session: 42, nick: 'ZOE' }));
  assert.deepEqual(named(store.get('scores' + SEASON)[0]).map((e) => e.tag), ['ZOE']);
  // the next day the turned-away best comes again (a device sends its bests each time it connects)
  ({ ctx, lobby } = newLobby(store));
  lobby.lim = { day: '2000-01-01', claims: {}, changes: {} };
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 78, kind: 0, session: 99, nick: 'NEWB' }));
  assert.deepEqual(named(store.get('scores' + SEASON)[0]).map((e) => e.tag), ['NEWB', 'ZOE']);
});

test('Berry Defend: a score keeps the Pokemon it was made with and its wave (the relay dropped the Pokemon before)', async () => {
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.161']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 4, kind: 9, session: 55160, dex: 25, level: 31, nick: 'KLTZ' }));
  const e = named(ctx.store.get('scores' + SEASON)[9])[0];
  assert.deepEqual([e.tag, e.score, e.dex, e.wave], ['KLTZ', 55160, 25, 31]);
});

test('a device sending its bests again changes nothing and costs nothing', async () => {
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 3, kind: 6, session: 48250, nick: 'FED' }));
  await lobby.webSocketMessage(a, msg(BM_FISH, { from: 3, dex: 130, hp: 2400, nick: 'FED' }));
  const puts = ctx.puts, changes = lobby.lim.changes['4:81.2.69.160'];
  for (let i = 0; i < 5; i++) {
    a.a.tokens = 16, lobby.buckets?.clear();
    await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 3, kind: 6, session: 48250, nick: 'FED' }));
    await lobby.webSocketMessage(a, msg(BM_FISH, { from: 3, dex: 130, hp: 2400, nick: 'FED' }));
  }
  assert.equal(ctx.puts, puts);
  assert.equal(lobby.lim.changes['4:81.2.69.160'], changes);
});

test('the day\'s storage writes are kept: once used, the board holds still, and the next day it moves again', () => {
  const { lobby } = newLobby();
  const now = Date.parse('2026-11-28T12:00:00Z');
  let n = 0;
  while (lobby.spend(now, 2)) n++;
  assert.equal(n, 10000);  // 20,000 rows
  assert.ok(!lobby.spend(now, 1));
  assert.ok(lobby.spend(now + 86400000, 2));
  assert.equal(utcDay(now), '2026-11-28');
});

test('the board\'s admin: only with the right key; takes an id\'s entries off and doesn\'t take its reports again', async () => {
  assert.ok(sameKey('k3y', 'k3y') && !sameKey('k3x', 'k3y') && !sameKey('k3y', '') && !sameKey('', undefined));
  // the Worker: no secret set, or a wrong key: not there at all
  let reached = 0;
  const env = (key) => ({ ADMIN_KEY: key, LOBBY: { idFromName: () => 1, get: () => ({ fetch: async () => (reached++, new Response('ok')) }) } });
  const ask = (auth) => new Request('https://relay.example/admin/board', auth ? { headers: { Authorization: auth } } : {});
  assert.equal((await relay.fetch(ask('Bearer anything'), env(undefined))).status, 404);
  assert.equal((await relay.fetch(ask('Bearer wrong'), env('right'))).status, 404);
  assert.equal((await relay.fetch(ask(), env('right'))).status, 404);
  assert.equal(reached, 0);
  assert.equal((await relay.fetch(ask('Bearer right'), env('right'))).status, 200);
  assert.equal(reached, 1);
  // the lobby: a fake at the top of two games and the fish
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 5, kind: 6, session: 4000, nick: 'ZOE' }));
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 666, kind: 6, session: 9999999, nick: 'FAKE' }));
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 666, kind: 0, session: 255, nick: 'FAKE' }));
  await lobby.webSocketMessage(a, msg(BM_FISH, { from: 666, dex: 130, hp: 2800, nick: 'FAKE' }));
  const fake = idHash(666);
  const board = await (await lobby.fetch(new Request('https://lobby/admin/board'))).json();
  assert.equal(board.scores[6][0].id, fake);
  const post = (path, body) => lobby.fetch(new Request('https://lobby' + path, { method: 'POST', body: JSON.stringify(body) }));
  assert.equal((await post('/admin/remove', { id: 'not hex!' })).status, 400);
  assert.deepEqual(await (await post('/admin/remove', { id: fake })).json(), { id: fake, removed: true, blocked: true });
  assert.deepEqual(named(ctx.store.get('scores' + SEASON)[6]).map((e) => e.tag), ['ZOE']);
  assert.equal(ctx.store.get('scores' + SEASON)[0].length, 0);
  assert.equal(ctx.store.get('fishTop' + SEASON).length, 0);
  assert.equal(ctx.store.get('fishKinds' + SEASON)[130], undefined);
  assert.deepEqual(ctx.store.get('blocked'), [fake]);
  // its reports aren't taken again, through a quiet spell too
  const again = newLobby(ctx.store), b = await connect(again.lobby, again.ctx, ['4:9.9.9.9']);
  await again.lobby.webSocketMessage(b, msg(BM_SCORE, { from: 666, kind: 6, session: 9999999, nick: 'FAKE' }));
  assert.deepEqual(named(again.ctx.store.get('scores' + SEASON)[6]).map((e) => e.tag), ['ZOE']);
  // unblocked: taken again
  await again.lobby.fetch(new Request('https://lobby/admin/unblock', { method: 'POST', body: JSON.stringify({ id: fake }) }));
  b.a.tokens = 16;
  await again.lobby.webSocketMessage(b, msg(BM_SCORE, { from: 666, kind: 6, session: 50, nick: 'BACK' }));
  assert.deepEqual(named(again.ctx.store.get('scores' + SEASON)[6]).map((e) => e.tag), ['ZOE', 'BACK']);
  // and the devices' own pages, from the board as it is now
  b.got.length = 0;
  await again.lobby.webSocketMessage(b, msg(BM_BOARD, { from: 7, kind: BOARD_ALL }));
  assert.equal(b.got.length, 10);  // (one a game: Who's That? has one since 2.3.2, and Rush Defend)
});

test('/stats\'s biggest fish is the first with a tag (one kept from before without a tag isn\'t shown)', async () => {
  const { ctx, lobby } = newLobby();
  ctx.store.set('fishTop' + SEASON, [{ id: 'old', tag: '', score: 2300, dex: 130, shiny: false, day: '2026-11-17' },
    { id: 'new', tag: 'ZOE', score: 2000, dex: 130, shiny: true, day: '2026-11-20' }]);
  const s = await (await lobby.fetch(new Request('https://lobby/stats'))).json();
  assert.deepEqual(s.fish, { kg10: 2000, dex: 130, shiny: true, day: '2026-11-20' });
});

// ----- a device's own key (2.2.23, src/buddy.h BUDDY_KEY_LEN): its id's scores and fish only with it -----
const K1 = [1, 2, 3, 4, 5, 6, 7, 8], K2 = [9, 9, 9, 9, 9, 9, 9, 9];
const best = (lobby, game, from) => (lobby.scores[game] || []).find((e) => e.id === idHash(from));

test('a device\'s first key is kept, and then only it changes its entries or its tag', async () => {
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 40, nick: 'ANNA', key: K1 }));
  assert.equal(best(lobby, 0, 77).score, 40);
  assert.equal(ctx.store.get('key:' + idHash(77)), await keyHash(new Uint8Array(K1)));  // a hash, not the key
  // someone else who knows the id: another key, or none, changes nothing (a better score, a new tag)
  const b = await connect(lobby, ctx, ['4:5.6.7.8']);
  await lobby.webSocketMessage(b, msg(BM_SCORE, { from: 77, kind: 0, session: 250, nick: 'FAKE', key: K2 }));
  await lobby.webSocketMessage(b, msg(BM_SCORE, { from: 77, kind: 0, session: 251, nick: 'FAKE' }));
  assert.equal(best(lobby, 0, 77).score, 40);
  assert.equal(best(lobby, 0, 77).tag, 'ANNA');
  assert.equal(b.got.length, 0);  // nor told it's the first
  // its own device, with its key: as before
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 55, nick: 'ANN', key: K1 }));
  assert.equal(best(lobby, 0, 77).score, 55);
  assert.equal(best(lobby, 0, 77).tag, 'ANN');
});

test('a copy from before the keys is taken until its device comes with one', async () => {
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 80, kind: 6, session: 1000, nick: 'OLD' }));
  assert.equal(best(lobby, 6, 80).score, 1000);  // no key: taken, as before 2.2.23
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 80, kind: 6, session: 2000, nick: 'OLD', key: K1 }));  // updated
  assert.equal(best(lobby, 6, 80).score, 2000);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 80, kind: 6, session: 3000, nick: 'OLD' }));
  assert.equal(best(lobby, 6, 80).score, 2000);  // without it now: not taken
  assert.equal(keyOf(msg(BM_SCORE, { key: K1 })).length, 8);
  assert.equal(keyOf(msg(BM_SCORE)), null);
});

test('the fish need the device\'s key too', async () => {
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_FISH, { from: 90, dex: 129, hp: 110, nick: 'FISH', key: K1 }));
  assert.equal(lobby.fishTop[0].score, 110);
  await lobby.webSocketMessage(a, msg(BM_FISH, { from: 90, dex: 130, hp: 2800, nick: 'FAKE', key: K2 }));
  await lobby.webSocketMessage(a, msg(BM_FISH, { from: 90, dex: 130, hp: 2800, nick: 'FAKE' }));
  assert.equal(lobby.fishTop.length, 1);
  assert.equal(lobby.fishTop[0].tag, 'FISH');
  assert.equal(lobby.fishKinds[130], undefined);
});

test('a key is kept through a quiet spell, and its resends write nothing', async () => {
  const store = new Map();
  let { ctx, lobby } = newLobby(store);
  let a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 40, nick: 'ANNA', key: K1 }));
  ({ ctx, lobby } = newLobby(store));  // (emptied from memory)
  a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 99, nick: 'FAKE', key: K2 }));
  assert.equal(best(lobby, 0, 77).score, 40);
  const puts = ctx.puts;
  for (let i = 0; i < 5; i++) await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 40, nick: 'ANNA', key: K1 }));
  assert.equal(ctx.puts, puts);
});

test('the admin forgets a key, and the next one an id comes with is kept', async () => {
  const { ctx, lobby } = newLobby();
  const a = await connect(lobby, ctx, ['4:81.2.69.160']);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 40, nick: 'ANNA', key: K1 }));
  const forget = (id) => lobby.admin('/admin/forget', new Request('https://r/admin/forget', { method: 'POST', body: JSON.stringify({ id }) }));
  assert.deepEqual(await (await forget(idHash(77))).json(), { id: idHash(77), forgotten: true });
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 60, nick: 'ANNA', key: K2 }));  // its new one
  assert.equal(best(lobby, 0, 77).score, 60);
  await lobby.webSocketMessage(a, msg(BM_SCORE, { from: 77, kind: 0, session: 70, nick: 'ANNA', key: K1 }));  // the old one: no more
  assert.equal(best(lobby, 0, 77).score, 60);
  assert.deepEqual(await (await forget(idHash(5))).json(), { id: idHash(5), forgotten: false });
});
