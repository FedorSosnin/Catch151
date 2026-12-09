// The leaderboard's rules (src/board.js): run with  node --test relay/test/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { MON, STRONG, MILD, tagRude, tagShown, tagOf, scoreReport, boardAdd, recordAdd, boardSvg, idHash, named, BM_SCORE, TOP, topReply, RELAY_ID, SEASON, seasonOf, GAMES, BM_BOARD, BOARD_ALL, BOARD_GAMES, boardAsk, boardReply } from '../src/board.js';
import { CART } from '../src/board_art.js';
import { boardPublic, fishReport, FISH, liveSince, Lobby } from '../src/index.js';

const HERE = new URL('.', import.meta.url).pathname;

// a 65-byte buddy message as the game builds it (src/buddy.h)
function msg(type, { from = 1234, session = 0, kind = 0, dex = 0, level = 0, shiny = 0, hp = 0, nick = '', season = SEASON } = {}) {
  const b = new ArrayBuffer(65), v = new DataView(b);
  'PKG1'.split('').forEach((c, i) => v.setUint8(i, c.charCodeAt(0)));
  v.setUint8(5, type);
  v.setUint32(6, from, true);
  v.setUint32(14, session, true);
  v.setUint8(18, kind);
  v.setUint8(20, season);  // the board's mark (src/buddy.h BOARD_SEASON)
  v.setInt16(22, dex, true);
  v.setUint8(24, level);
  v.setUint8(25, shiny);
  v.setUint16(26, hp, true);
  [...nick].forEach((c, i) => v.setUint8(34 + i, c.charCodeAt(0)));
  return b;
}

test('the rude-word lists are the game\'s (src/gamertag.h)', () => {
  const h = readFileSync(HERE + '../../src/gamertag.h', 'utf8');
  const list = (name) => [...h.split(name)[1].split('};')[0].matchAll(/"([A-Z]+)"/g)].map((m) => m[1]);
  assert.deepEqual(STRONG, list('GAMER_TAG_STRONG[] = {'));
  assert.deepEqual(MILD, list('GAMER_TAG_MILD[] = {'));
});

test('rude tags are caught through their stand-ins, and show as ****', () => {
  for (const t of ['FUCK', 'fuck', 'F.CK', 'F*CK', 'SH1T', '5H1T', 'N4ZI', '$EX', 'XFUK', 'ASS', 'A55', 'a.s.s']) assert.ok(tagRude(t), t);
  for (const t of ['PIKA', 'FED', 'ASH', 'MO', 'BASS', 'PASS', 'KAI', 'ZOE', 'RED', 'GG', 'TITO', 'SAM', '1234', 'LOL', 'MEW!']) assert.ok(!tagRude(t), t);
  assert.equal(tagShown('SH1T'), '****');
  assert.equal(tagShown(''), '----');
  assert.equal(tagShown('PIKA'), 'PIKA');
});

test('a tag is read from the message: printable, four at most, trimmed', () => {
  assert.equal(tagOf(new Uint8Array([80, 73, 75, 65, 67, 72, 85, 0, 0, 0, 0, 0])), 'PIKA');
  assert.equal(tagOf(new Uint8Array([32, 65, 1, 66, 0])), 'AB');
  assert.equal(tagOf(new Uint8Array(12)), '');
});

test('a score message is read, and one past what a game can score is ignored', () => {
  assert.deepEqual(scoreReport(msg(BM_SCORE, { kind: 6, session: 48250, nick: 'FED' })), { game: 6, score: 48250, tag: 'FED', id: idHash(1234) });
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 0, session: 256 })), null);   // Berry Drop's score is a byte
  assert.deepEqual(scoreReport(msg(BM_SCORE, { kind: 1, session: 730, nick: 'AMY' })), { game: 1, score: 730, tag: 'AMY', id: idHash(1234) });  // Who's That?'s points (2.3.2)
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 1, session: 1001 })), null);  // ...1,000 at most
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 3, session: 0 })), null);
  assert.equal(scoreReport(msg(17, { kind: 6, session: 5 })), null);           // not a score
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 6, session: 5, season: 0 })), null);  // unmarked: 2.2.9's all-time records
  assert.equal(scoreReport(new ArrayBuffer(64)), null);
  assert.deepEqual(scoreReport(msg(BM_SCORE, { kind: 7, session: 4660, nick: 'ZOE' })), { game: 7, score: 4660, tag: 'ZOE', id: idHash(1234) });  // BerryMatch
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 7, session: 1000000 })), null);  // far past any game of 20 moves
  assert.deepEqual(scoreReport(msg(BM_SCORE, { kind: 8, session: 830, nick: 'ZOE' })), { game: 8, score: 830, tag: 'ZOE', id: idHash(1234) });  // Pic Snap
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 8, session: 1001 })), null);     // past a roll of ten perfect photos
  assert.deepEqual(scoreReport(msg(BM_SCORE, { kind: 9, session: 2905, nick: 'ZOE', dex: 4 })),  // Rush Defend, with its Pokemon
    { game: 9, score: 2905, tag: 'ZOE', id: idHash(1234), dex: 4, wave: 0 });
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 9, session: 2905, nick: 'ZOE', dex: 4, level: 17 })).wave, 17);  // and its wave
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 6, session: 2905, nick: 'ZOE', level: 17 })).wave, undefined);  // (only Berry Defend's)
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 9, session: 2905, nick: 'ZOE', dex: 200 })).dex, 0);  // one that can't be: none
  assert.equal(scoreReport(msg(BM_SCORE, { kind: 10, session: 50 })), null);      // no such game
});

test('the board\'s games are the ones the game sends (scoreReportAll() in Catch151.ino), each with its cartridge', () => {
  const ino = readFileSync(HERE + '../../Catch151.ino', 'utf8');
  const match = +ino.match(/#define GAME_MATCH (\d+)/)[1], snap = +ino.match(/#define GAME_SNAP (\d+)/)[1];
  const rush = +ino.match(/#define GAME_RUSH (\d+)/)[1];
  const named = { GAME_MATCH: match, GAME_SNAP: snap, GAME_RUSH: rush };
  const sent = ino.match(/static const uint8_t G\[\] = \{([^}]*)\}/)[1].split(',').map((s) => named[s.trim()] ?? +s);
  assert.deepEqual(Object.keys(GAMES).map(Number), sent);
  assert.equal(GAMES[match].name, 'BerryMatch');
  assert.equal(GAMES[snap].name, 'Pic Snap');
  assert.equal(GAMES[rush].name, 'Berry Defend');
  for (const g of [...sent, 5]) assert.ok(CART[g]?.startsWith('data:image/png;base64,'), `game ${g}'s cartridge`);
});

test('a fish message carries the tag; the fish itself is checked as before', () => {
  assert.deepEqual(fishReport(msg(17, { dex: 130, hp: 2500, nick: 'ZOE' })), { kg10: 2500, dex: 130, shiny: false });
  assert.equal(fishReport(msg(17, { dex: 130, hp: 2900 })), null);  // heavier than a Gyarados can be
});

test('a top ten: one entry a device, its new tag whatever the score, a higher score only, the first to a tie first', () => {
  const list = [];
  assert.ok(boardAdd(list, { id: 'a', tag: 'AAA', score: 50, day: '2026-11-15' }));
  assert.ok(boardAdd(list, { id: 'b', tag: 'BBB', score: 70, day: '2026-11-16' }));
  assert.deepEqual(list.map((e) => e.id), ['b', 'a']);
  assert.ok(!boardAdd(list, { id: 'a', tag: 'AAA', score: 40, day: '2026-11-16' }));  // lower, same tag: nothing
  assert.ok(boardAdd(list, { id: 'a', tag: 'NEW', score: 40, day: '2026-11-16' }));   // a new tag: taken
  assert.equal(list[1].tag, 'NEW');
  assert.equal(list[1].score, 50);
  assert.ok(boardAdd(list, { id: 'a', tag: 'NEW', score: 90, day: '2026-11-17' }));   // higher: first now
  assert.deepEqual(list.map((e) => [e.id, e.score, e.day]), [['a', 90, '2026-11-17'], ['b', 70, '2026-11-16']]);
  boardAdd(list, { id: 'c', tag: 'CCC', score: 70, day: '2026-11-17' });             // a tie: after the first to it
  assert.deepEqual(list.map((e) => e.id), ['a', 'b', 'c']);
  for (let i = 0; i < 20; i++) boardAdd(list, { id: 'x' + i, tag: 'X' + i, score: 100 + i, day: '2026-11-18' });
  assert.equal(list.length, TOP);
  assert.equal(list[0].score, 119);
  assert.ok(!boardAdd(list, { id: 'y', tag: 'Y', score: 1, day: '2026-11-18' }));     // too low for the ten
});

test('no tag, no place: one without a tag isn\'t taken, those from before are kept but not shown, and come back named', () => {
  assert.ok(!boardAdd([], { id: 'a', tag: '', score: 50, day: '2026-11-25' }));
  // a ten from before the rule: a tagless first and fifth among them
  const list = [];
  for (let i = 0; i < TOP; i++) list.push({ id: 'o' + i, tag: i === 0 || i === 4 ? '' : 'O' + i, score: 100 - i, day: '2026-11-20' });
  assert.deepEqual(named(list).map((e) => e.id), ['o1', 'o2', 'o3', 'o5', 'o6', 'o7', 'o8', 'o9']);
  const b = boardPublic({ 0: list }, []);
  assert.equal(b.games.find((g) => g.game === 0).top.length, 8);  // (no ----)
  assert.ok(!JSON.stringify(b).includes('----'));
  assert.equal(readBoard(boardReply(42, 0, list)).top[0].tag, 'O1  ');  // a device's page: the first with a tag first
  // the ten with tags counted: two more with tags get in under the eight, and the tagless kept above them stay
  assert.ok(boardAdd(list, { id: 'n1', tag: 'NEW1', score: 10, day: '2026-11-25' }));
  assert.ok(boardAdd(list, { id: 'n2', tag: 'NEW2', score: 9, day: '2026-11-25' }));
  assert.equal(named(list).length, TOP);
  assert.equal(list.length, TOP + 2);
  assert.ok(!boardAdd(list, { id: 'n3', tag: 'NEW3', score: 8, day: '2026-11-25' }));  // ten with tags over it
  // one with a tag over the fifth: the tenth with a tag goes, and the tagless under the new tenth with it
  assert.ok(boardAdd(list, { id: 'n4', tag: 'NEW4', score: 99, day: '2026-11-25' }));
  assert.equal(named(list).length, TOP);
  assert.ok(!list.some((e) => e.id === 'n2'));
  assert.ok(list.some((e) => e.id === 'o0') && list.some((e) => e.id === 'o4'));
  // a tagless one's device picks a tag: its entry shows, the first again
  assert.ok(boardAdd(list, { id: 'o0', tag: 'BACK', score: 100, day: '2026-11-25' }));
  assert.equal(named(list)[0].tag, 'BACK');
  assert.equal(named(list).length, TOP);
});

test('no tag, no fish record: one kept from before without a tag gives way to any with one, and doesn\'t show', () => {
  const r = { 129: { id: 'a', tag: '', score: 900, day: '2026-11-20' } };
  assert.equal(boardPublic({}, [], r).kinds.find((k) => k.dex === 129).lb, null);
  assert.ok(!recordAdd(r, 129, { id: 'b', tag: '', score: 950, day: '2026-11-25' }));  // no tag: not taken
  assert.ok(recordAdd(r, 129, { id: 'c', tag: 'KAI', score: 80, day: '2026-11-25' }));  // lighter, but with a tag
  assert.equal(r[129].tag, 'KAI');
  assert.ok(recordAdd(r, 129, { id: 'a', tag: 'ZOE', score: 900, day: '2026-11-25' }));  // the first, named now: back
  assert.equal(r[129].tag, 'ZOE');
});

test('the board as /stats shows it hides ids and rude tags, and the picture is drawn', () => {
  const scores = { 6: [{ id: 'a', tag: 'SH1T', score: 48250, day: '2026-11-16' }], 2: [{ id: 'b', tag: 'KAI', score: 222, day: '2026-11-15' }] };
  const fishTop = [{ id: 'c', tag: 'ZOE', score: 2500, dex: 130, shiny: false, day: '2026-11-16' }];
  const b = boardPublic(scores, fishTop);
  const pin = b.games.find((g) => g.game === 6);
  assert.deepEqual(pin.top, [{ tag: '****', score: 48250, shown: '48,250', day: '2026-11-16' }]);
  assert.equal(b.games.find((g) => g.game === 2).top[0].shown, '3:42');
  assert.deepEqual(b.fish, [{ tag: 'ZOE', lb: 551.2, kind: 'Gyarados', shiny: false, day: '2026-11-16' }]);
  assert.ok(!JSON.stringify(b).includes('"id"'));
  const svg = boardSvg(b);
  assert.ok(svg.startsWith('<svg') && svg.endsWith('</svg>'));
  assert.ok(svg.includes('<image') && svg.includes('id="c87"'));  // a W, drawn
  assert.ok(!/playing/i.test(svg) && !svg.includes('<circle'));  // no count of players: the page has the one
  assert.equal(svg.match(/<image /g).length, 10);  // ten games, each with its cartridge (Who's That? since 2.3.2)
  assert.ok(svg.includes(`href="${CART[1]}"`));   // ...Who's That?'s among them
  assert.ok(svg.includes(`href="${CART[7]}"`));   // BerryMatch's among them
  assert.ok(svg.includes(`href="${CART[8]}"`));   // ...Pic Snap's
  assert.ok(svg.includes(`href="${CART[9]}"`));   // ...and Rush Defend's
  assert.ok(svg.includes('height="1022"'));       // the page's <img> is sized so (web/leaderboard/index.html)
});

test('BerryMatch\'s row: none yet, then its best with thousands commas, as Pinball\'s', () => {
  const none = boardPublic({}, []);
  assert.deepEqual(none.games.find((g) => g.game === 7), { game: 7, name: 'BerryMatch', top: [] });
  const b = boardPublic({ 7: [{ id: 'a', tag: 'ZOE', score: 12480, day: '2026-11-19' }] }, []);
  assert.deepEqual(b.games.find((g) => g.game === 7).top, [{ tag: 'ZOE', score: 12480, shown: '12,480', day: '2026-11-19' }]);
  const gold = (svg) => svg.split('<g fill="#f0c04a"').length - 1;  // a best, drawn in gold
  assert.equal(gold(boardSvg(none)), 0);
  assert.equal(gold(boardSvg(b)), 1);
  const page = readFileSync(HERE + '../../web/leaderboard/index.html', 'utf8');
  assert.match(page, /width="760" height="1022"/);
});

test('the first of a game is told so: a BM_SCORE from the relay to it, as src/buddy.h reads one', () => {
  const v = new DataView(topReply(1234, 6, 48250));
  assert.equal(v.byteLength, 65);
  assert.equal(String.fromCharCode(v.getUint8(0), v.getUint8(1), v.getUint8(2), v.getUint8(3)), 'PKG1');
  assert.equal(v.getUint8(5), BM_SCORE);
  assert.equal(v.getUint32(6, true), RELAY_ID);
  assert.equal(v.getUint32(10, true), 1234);
  assert.equal(v.getUint32(14, true), 48250);
  assert.equal(v.getUint8(18), 6);
  const h = readFileSync(HERE + '../../src/buddy.h', 'utf8');
  assert.match(h, /#define BUDDY_RELAY_ID 0xFFFFFFFFu/);
});

test('the board started over: only a fish or score with the mark counts, and the mark is the game\'s', () => {
  assert.equal(seasonOf(msg(17, { dex: 130, hp: 2500 })), SEASON);
  assert.equal(seasonOf(msg(17, { dex: 130, hp: 2500, season: 0 })), 0);
  const h = readFileSync(HERE + '../../src/buddy.h', 'utf8');
  assert.match(h, new RegExp('#define BOARD_SEASON ' + SEASON + '\\b'));
});

test('the fish are the game\'s: each kind, its name and its weight (src/fishing.h FISH_KINDS)', () => {
  const h = readFileSync(HERE + '../../src/fishing.h', 'utf8');
  const kinds = [...h.matchAll(/\{ (\d+), (\d+), FC_\w+, \d+ \},\s*\/\/ (\w+)/g)].map(([, d, kg, name]) => [+d, name, +kg]);
  assert.equal(kinds.length, 23);
  assert.deepEqual(Object.fromEntries(kinds.map(([d, name, kg]) => [d, [name, kg]])), FISH);
});

test('each kind of fish\'s record: the heavier takes it, a tie stays with the first, its holder\'s new tag comes along', () => {
  const r = {};
  assert.ok(recordAdd(r, 129, { id: 'a', tag: 'ZOE', score: 90, day: '2026-11-17' }));
  assert.ok(!recordAdd(r, 129, { id: 'b', tag: 'KAI', score: 90, day: '2026-11-18' }));  // a tie
  assert.ok(!recordAdd(r, 129, { id: 'b', tag: 'KAI', score: 80, day: '2026-11-18' }));
  assert.ok(!recordAdd(r, 129, { id: 'a', tag: 'ZOE', score: 70, day: '2026-11-18' }));
  assert.ok(recordAdd(r, 129, { id: 'a', tag: 'ZO3', score: 70, day: '2026-11-18' }));  // a new tag, the record as it was
  assert.deepEqual(r[129], { id: 'a', tag: 'ZO3', score: 90, day: '2026-11-17' });
  assert.ok(recordAdd(r, 129, { id: 'b', tag: 'KAI', score: 110, day: '2026-11-18' }));
  assert.equal(r[129].tag, 'KAI');
  assert.ok(recordAdd(r, 130, { id: 'a', tag: 'ZOE', score: 2000, shiny: true, day: '2026-11-18' }));
  const b = boardPublic({}, [], r);
  assert.equal(b.kinds.length, 23);
  assert.deepEqual(b.kinds.map((k) => k.dex), Object.keys(FISH).map(Number));  // every kind, in Pokedex order
  assert.deepEqual(b.kinds.find((k) => k.dex === 129), { dex: 129, kind: 'Magikarp', lb: 24.3, shiny: undefined, tag: 'KAI', day: '2026-11-18' });
  assert.deepEqual(b.kinds.find((k) => k.dex === 90), { dex: 90, kind: 'Shellder', lb: null });  // none landed yet
  assert.equal(b.kinds.find((k) => k.dex === 130).shiny, true);
  assert.ok(!JSON.stringify(b).includes('"id"'));
});

test('the count of players: only connections heard from in the last two minutes (a ping is every 45 s)', () => {
  const now = 1_800_000_000_000;
  assert.ok(liveSince(now - 45_000, 0, now));            // pinged a moment ago
  assert.ok(liveSince(0, now - 5_000, now));             // just connected, or just sent something
  assert.ok(!liveSince(now - 180_000, now - 300_000, now));  // Wi-Fi gone, the connection not closed yet
  assert.ok(!liveSince(0, 0, now));
});

// a BM_BOARD as src/buddy.h boardFrom() reads it
function readBoard(b) {
  const v = new DataView(b), u = new Uint8Array(b);
  const n = v.getUint8(21), tagAt = [34, 38, 46], scoreAt = [14, 26, 30];
  const str = (o) => String.fromCharCode(...u.slice(o, o + 4));
  return {
    type: v.getUint8(5), from: v.getUint32(6, true), to: v.getUint32(10, true), game: v.getUint8(18), n,
    top: [...Array(n)].map((_, i) => ({ score: v.getUint32(scoreAt[i], true), tag: str(tagAt[i]), mon: u[50 + 2 * i], day: u[51 + 2 * i] })),
    dex: v.getInt16(22, true), shiny: u[25],
  };
}

test('the board on the devices: the games with a board are the ones the leaderboard shows', () => {
  assert.equal(BM_BOARD, 19);
  const h = readFileSync(HERE + '../../src/buddy.h', 'utf8');
  assert.ok(h.includes('static_assert(BM_BOARD == 19'));
  assert.deepEqual(BOARD_GAMES.filter((g) => g !== 5), Object.keys(GAMES).map(Number));
});

test('a device asking for the board: one game or all of them, never the relay itself', () => {
  assert.deepEqual(boardAsk(msg(BM_BOARD, { from: 77, kind: BOARD_ALL })), { from: 77, kind: BOARD_ALL });
  assert.deepEqual(boardAsk(msg(BM_BOARD, { from: 77, kind: 5 })), { from: 77, kind: 5 });
  assert.deepEqual(boardAsk(msg(BM_BOARD, { from: 77, kind: 1 })), { from: 77, kind: 1 });  // Who's That?'s board (2.3.2)
  assert.deepEqual(boardAsk(msg(BM_BOARD, { from: 77, kind: 9 })), { from: 77, kind: 9 });  // Rush Defend
  assert.equal(boardAsk(msg(BM_BOARD, { from: 77, kind: 10 })), null);  // no game 10
  assert.equal(boardAsk(msg(BM_BOARD, { from: 0 })), null);
  assert.equal(boardAsk(msg(BM_BOARD, { from: RELAY_ID })), null);
  assert.equal(boardAsk(msg(BM_SCORE, { from: 77 })), null);
});

test('a game\'s best three, as a device reads them: scores past 16 bits, short and rude tags, days, the fish', () => {
  const top = [
    { tag: 'PIKA', score: 1234567, day: '2026-11-17' },
    { tag: 'AB', score: 70000, day: '2026-01-02' },
    { tag: 'FUCK', score: 5, day: '2026-12-31' },
    { tag: 'XTRA', score: 1, day: '2026-12-31' },  // a fourth: not sent
  ];
  const r = readBoard(boardReply(42, 6, top));
  assert.equal(r.type, BM_BOARD);
  assert.equal(r.from, RELAY_ID);
  assert.equal(r.to, 42);
  assert.equal(r.game, 6);
  assert.deepEqual(r.top, [
    { score: 1234567, tag: 'PIKA', mon: 11, day: 17 },
    { score: 70000, tag: 'AB  ', mon: 1, day: 2 },
    { score: 5, tag: '****', mon: 12, day: 31 },
  ]);
  assert.equal(readBoard(boardReply(42, 3, [])).n, 0);  // nobody yet
  assert.equal(readBoard(boardReply(42, 0, [{ tag: '', score: 9, day: '2026-11-19' }])).n, 0);  // a tagless one: not shown
  const f = readBoard(boardReply(42, 5, [{ tag: '3DPS', score: 2486, dex: 131, shiny: true, day: '2026-11-17' }]));
  assert.deepEqual([f.dex, f.shiny, f.top[0].score], [131, 1, 2486]);
  // Rush Defend's: each of the three with the Pokemon it was made with, at 56, 57 and 58 (src/buddy.h boardFrom())
  const rd = new Uint8Array(boardReply(42, 9, [{ tag: 'ZOE', score: 2905, dex: 4, day: '2026-12-05' },
    { tag: 'KAI', score: 2100, dex: 25, day: '2026-12-05' }, { tag: 'TESS', score: 900, day: '2026-12-05' }]));
  assert.deepEqual([rd[56], rd[57], rd[58]], [4, 25, 0]);
  assert.equal(new Uint8Array(boardReply(42, 6, [{ tag: 'ZOE', score: 5, dex: 4, day: '2026-12-05' }]))[56], 0);  // (only its)
});

test('Rush Defend\'s Pokemon: the 151 named as the game names them, on /stats and in the picture', () => {
  const dex = readFileSync(HERE + '../../src/dex.h', 'utf8');
  const names = [...dex.matchAll(/^\s*\{ "([^"]+)", .*?\},\s*\/\/ (\d+)/gm)].filter((m) => +m[2] >= 1 && +m[2] <= 151);
  assert.equal(names.length, 151);
  for (const m of names) assert.equal(MON[+m[2]].toUpperCase().replace('NIDORAN F', 'NIDORAN H'), m[1], `#${m[2]}`);
  const b = boardPublic({ 9: [{ id: 'a', tag: 'ZOE', score: 2905, dex: 4, day: '2026-12-05' }] }, []);
  assert.deepEqual(b.games.find((g) => g.game === 9).top, [{ tag: 'ZOE', score: 2905, shown: '2,905', day: '2026-12-05', dex: 4, mon: 'Charmander' }]);
  const plain = boardPublic({ 9: [{ id: 'a', tag: 'ZOE', score: 2905, day: '2026-12-05' }] }, []);
  assert.ok(boardSvg(b).length > boardSvg(plain).length);  // WITH CHARMANDER under its score
});

test('the relay answers a device\'s ask with each game\'s best three, to it alone', async () => {
  globalThis.WebSocketRequestResponsePair ??= class {};
  const store = new Map();
  const ctx = {
    storage: { get: async (k) => store.get(k), put: async (k, v) => { store.set(k, v); } },
    setWebSocketAutoResponse() {},
    getWebSockets: () => [],
  };
  const lobby = new Lobby(ctx);
  const sent = [];
  const ws = {
    a: { groups: ['4:1.2.3.4'], tokens: 16, at: Date.now() },
    deserializeAttachment() { return this.a; },
    serializeAttachment(a) { this.a = a; },
    send(d) { sent.push(d); },
  };
  await lobby.webSocketMessage(ws, msg(BM_SCORE, { from: 1, session: 43825, kind: 6, nick: 'PIKA' }));
  await lobby.webSocketMessage(ws, msg(BM_SCORE, { from: 2, session: 8075, kind: 6, nick: 'TESS' }));
  await lobby.webSocketMessage(ws, msg(17, { from: 3, dex: 131, shiny: 1, hp: 2486, nick: '3DPS' }));
  sent.length = 0;
  await lobby.webSocketMessage(ws, msg(BM_BOARD, { from: 7, kind: BOARD_ALL }));
  const got = sent.map(readBoard);
  assert.deepEqual(got.map((r) => r.game), BOARD_GAMES);
  assert.ok(got.every((r) => r.to === 7 && r.from === RELAY_ID));
  const pin = got.find((r) => r.game === 6);
  assert.deepEqual(pin.top.map((e) => [e.tag, e.score]), [['PIKA', 43825], ['TESS', 8075]]);
  const fish = got.find((r) => r.game === 5);
  assert.deepEqual([fish.n, fish.dex, fish.shiny, fish.top[0].score, fish.top[0].tag], [1, 131, 1, 2486, '3DPS']);
  assert.equal(got.find((r) => r.game === 0).n, 0);
  sent.length = 0;
  await lobby.webSocketMessage(ws, msg(BM_BOARD, { from: 7, kind: 6 }));
  assert.deepEqual(sent.map(readBoard).map((r) => r.game), [6]);  // one game asked: that one
});

test('Berry Defend: each entry keeps its Pokemon and its wave, sends them to the devices and shows them', () => {
  const list = [{ id: 'a', tag: 'KLTZ', score: 55160, day: '2026-12-08' }];  // kept before the relay kept either
  assert.ok(boardAdd(list, { id: 'a', tag: 'KLTZ', score: 55160, day: '2026-12-09', dex: 25, wave: 31 }));  // the same best again: filled in
  assert.deepEqual([list[0].dex, list[0].wave, list[0].day], [25, 31, '2026-12-08']);
  assert.ok(!boardAdd(list, { id: 'a', tag: 'KLTZ', score: 55160, day: '2026-12-09', dex: 25, wave: 31 }));  // nothing new
  assert.ok(!boardAdd(list, { id: 'a', tag: 'KLTZ', score: 100, day: '2026-12-09', dex: 6, wave: 2 }));  // a lower one changes nothing
  assert.equal(list[0].dex, 25);
  assert.ok(boardAdd(list, { id: 'a', tag: 'KLTZ', score: 60000, day: '2026-12-09', dex: 6 }));  // a better one, from a copy without waves
  assert.deepEqual([list[0].score, list[0].dex, list[0].wave], [60000, 6, undefined]);
  assert.ok(boardAdd(list, { id: 'b', tag: 'TESS', score: 22575, day: '2026-12-07', dex: 133, wave: 18 }));
  const v = new DataView(boardReply(42, 9, list));
  assert.deepEqual([v.getUint8(56), v.getUint8(57), v.getUint8(59), v.getUint8(60)], [6, 133, 0, 18]);  // reg[10..11], reg[13..14]
  const top = boardPublic({ 9: list }, [], {}).games.find((o) => o.game === 9).top;
  assert.deepEqual([top[1].mon, top[1].wave, top[0].wave], ['Eevee', 18, undefined]);
  const svg = (e) => boardSvg(boardPublic({ 9: [{ id: 'b', tag: 'TESS', score: 22575, day: '2026-12-07', ...e }] }, [], {}));
  assert.notEqual(svg({ dex: 133, wave: 18 }), svg({ dex: 133 }));  // the picture's line under it: WITH EEVEE, WAVE 18
  assert.notEqual(svg({ wave: 18 }), svg({}));
});
