// Cloud save's instant hand-over through the relay (src/index.js /nudge, src/board.js cloudNudge): run with
// node --test relay/test/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { Lobby } from '../src/index.js';
import relay from '../src/index.js';
import { BM_CLOUD, RELAY_ID, cloudNudge } from '../src/board.js';

function lobbyWith(sockets) {
  globalThis.WebSocketRequestResponsePair ??= class {};
  const ctx = {
    storage: { get: async () => undefined, put: async () => {} },
    setWebSocketAutoResponse() {},
    getWebSockets: (tag) => sockets.filter((s) => !tag || s.tags.includes(tag)),
  };
  return new Lobby(ctx);
}
function sock(tags) {
  return { tags, sent: [], a: { groups: tags.filter((t) => !t.startsWith('p:')), tokens: 16, at: Date.now() },
    deserializeAttachment() { return this.a; }, serializeAttachment(a) { this.a = a; }, send(d) { this.sent.push(d); } };
}
const nudge = (lobby, p) => lobby.fetch(new Request('https://lobby/nudge', { method: 'POST', body: JSON.stringify({ p }) })).then((r) => r.json());

test('a nudge reaches the connections with that push id, and only them', async () => {
  const mine = sock(['4:1.2.3.4', 'p:00112233aabbccdd']), other = sock(['4:1.2.3.4', 'p:ffffffffffffffff']), old = sock(['4:1.2.3.4']);
  const lobby = lobbyWith([mine, other, old]);
  assert.deepEqual(await nudge(lobby, '00112233aabbccdd'), { sent: 1 });
  assert.equal(mine.sent.length, 1);
  assert.equal(other.sent.length + old.sent.length, 0);
  const v = new DataView(mine.sent[0]);
  assert.equal(String.fromCharCode(v.getUint8(0), v.getUint8(1), v.getUint8(2), v.getUint8(3)), 'PKG1');
  assert.equal(v.getUint8(5), BM_CLOUD);
  assert.equal(v.getUint32(6, true), RELAY_ID);
  assert.equal(mine.sent[0].byteLength, 65);
  assert.deepEqual(await nudge(lobby, 'nothex'), { sent: 0 });
  assert.deepEqual(await nudge(lobby, '0011223344556677'), { sent: 0 });
});

test('a device can\'t pass a nudge on to the others', async () => {
  const a = sock(['4:1.2.3.4']), b = sock(['4:1.2.3.4']);
  const lobby = lobbyWith([a, b]);
  await lobby.webSocketMessage(a, cloudNudge());
  assert.equal(b.sent.length, 0);
});

test('the Worker passes a well-formed push id on, and nothing reaches /nudge from outside', async () => {
  let seen = null;
  const env = { LOBBY: { idFromName: () => 1, get: () => ({ fetch: async (r) => { seen = r; return new Response('ok'); } }) } };
  const ws = (q, h = {}) => new Request('https://relay/ws' + q, { headers: { Upgrade: 'websocket', 'CF-Connecting-IP': '1.2.3.4', ...h } });
  await relay.fetch(ws('?p=00112233aabbccdd'), env);
  assert.equal(seen.headers.get('X-Push'), '00112233aabbccdd');
  await relay.fetch(ws('?p=../../x', { 'X-Push': 'ffffffffffffffff' }), env);
  assert.equal(seen.headers.get('X-Push'), null);
  seen = null;
  const r = await relay.fetch(new Request('https://relay/nudge', { method: 'POST', body: '{"p":"00112233aabbccdd"}' }), env);
  assert.equal(seen, null);
  assert.ok(!(await r.text()).includes('sent'));  // the relay's own page, not the lobby's answer
});
