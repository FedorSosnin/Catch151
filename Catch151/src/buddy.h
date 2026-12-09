#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Buddy: another Catch 151 on the same wifi. UDP messages with a fixed format and rules without
// hardware (test/test_buddy.cpp); the radio lives in buddy_net.cpp. Nothing that arrives over the
// network is taken as good: everything is validated before use. Only the species, level,
// nickname and Pokedex of the pet travel.

#define BUDDY_PORT 47115
#define BUDDY_VER 1
#define BUDDY_HELLO_MS 4000UL
#define BUDDY_TIMEOUT_MS 15000UL  // no greetings for this long, it has gone
#define BUDDY_RESEND_MS 400UL     // UDP can lose packets: repeats until there is a reply
#define BUDDY_REPLY_MS 20000UL    // reply to an invitation or move, before giving up
#define BUDDY_MAX_STAT 1000
// Who's That? Showdown: the inviter (the host) runs the rounds and referees them
#define SD_ROUNDS 10
#define SD_NO_PICK 3        // ANSWER.move: answered nothing (yet)
#define SD_NOBODY 0         // RESULT.move: who took the round
#define SD_HOST 1
#define SD_GUEST 2
// The relay (relay/ on Cloudflare): lets browsers, which can't use these Wi-Fi messages, meet
// everyone else. The same messages travel over one WebSocket; see relay/src/index.js.
// Catch 151's relay (2.2.0 on): a second Worker sharing the old one's lobby (relay/wrangler-catch151.toml), so copies
// on either address meet
#define BUDDY_RELAY_HOST "catch151-relay.fedor-dd0.workers.dev"
#define BUDDY_RELAY_PATH "/ws"
#define BUDDY_RELAY_PING_MS 45000UL  // keeps a quiet connection open (the relay answers "pong")

enum BuddyType : uint8_t {
  BM_HELLO = 1, BM_INVITE, BM_ACCEPT, BM_DECLINE, BM_FIGHTER, BM_MOVE, BM_OFFER, BM_CONFIRM, BM_LEAVE,
  BM_ROUND, BM_ANSWER, BM_RESULT,  // Who's That? Showdown (older firmware drops these: it sees past BM_END)
  BM_VBALL, BM_VMISS,              // Volley Ball: the ball over the net; a point
  BM_SURF,                         // PikaSurf: where you are on the water, your time, and if you've crashed
  BM_READY,                        // any Play together game: pressed Ready, GO! on its card
  BM_FISH,                         // to the relay alone, never to a buddy: the heaviest fish this one has landed (dex,
                                   // shiny, hp = its weight in tenths of a kg, nick = the gamer tag), and since 2.2.11
                                   // the heaviest of each kind; the relay keeps the heaviest of all, and of each kind
  BM_SCORE,                        // to the relay alone, never to a buddy: a game's best (kind = the game as the Games
                                   // menu numbers them, session = the score, nick = the gamer tag; Berry Defend's: dex = the
                                   // Pokemon, level = the wave reached); the leaderboard.
                                   // From the relay (from = BUDDY_RELAY_ID), to the one that sent it: it's the first
                                   // of its game's ten (the high score's medal)
  BM_BOARD,                        // the leaderboard's best three of a game, for the Games menu's leaderboard pages
                                   // (2.2.15): asked of the relay alone, never of a buddy; answered by the relay alone
  BM_CLOUD,                        // cloud save (cloud.h): from the relay alone, to a device holding the Pokemon that
                                   // another device is waiting for: send it now (relay/src/board.js cloudNudge())
  BM_END
};
static_assert(BM_FISH == 17, "relay/src/index.js reads BM_FISH as 17");
static_assert(BM_SCORE == 18, "relay/src/index.js reads BM_SCORE as 18");
static_assert(BM_BOARD == 19, "relay/src/board.js reads BM_BOARD as 19");
static_assert(BM_CLOUD == 20, "relay/src/board.js sends BM_CLOUD as 20");
#define BUDDY_RELAY_ID 0xFFFFFFFFu  // the relay, when it answers a BM_SCORE (relay/src/board.js RELAY_ID)
// A device's own key for the leaderboard (2.2.23): 8 bytes, on a board from its chip's unique id (the same after any
// erase), on a computer random and kept with its id (buddy_net.cpp, host_buddy.cpp), sent in a BM_SCORE's and a
// BM_FISH's reg[0..7] (offset 46),
// which those two don't use otherwise. They go to the relay alone and it passes neither on, so a buddy never sees it.
// The relay keeps a hash of the first key a device's id comes with, and from then on takes that id's scores and fish
// only with it (relay/src/index.js keyOk()): nobody who only knows the id can change its entries or its tag
#define BUDDY_KEY_LEN 8
inline bool buddyKeyBlank(const uint8_t *k) {
  for (int i = 0; i < BUDDY_KEY_LEN; i++)
    if (k[i]) return false;
  return true;
}
// the leaderboard's mark on a BM_SCORE or BM_FISH (in turn): a best made since the board started over (2.2.10; Fedor:
// the first scores "were made during testing when the games were still evolving"). The relay takes only these
// (relay/src/board.js SEASON); 2.2.9 sent its all-time records without it
#define BOARD_SEASON 1
enum BuddyKind : uint8_t { BK_BATTLE = 1, BK_TRADE, BK_SHOWDOWN, BK_VOLLEY, BK_SURF };
// What a device can do, in its greetings' kind (older versions send 0 there and ignore it): BUDDY_FEAT_RAISED, it
// trades raised Pokemon with their level (2.3.3; Fedor: "If I trade a pokemon, does the level stay with it? If not, it
// should"). A raised one is only offered to a buddy that says so: an older one would take the form and drop the rest
#define BUDDY_FEAT_RAISED 1

struct __attribute__((packed)) BuddyMsg {
  char magic[4];
  uint8_t ver, type;
  uint32_t from, to, session;  // to = 0: for everyone
  uint8_t kind, ack;           // ack = 1: it is a reply, doesn't ask for another (avoids ping-pong)
  uint8_t turn, move;
  int16_t dex;
  uint8_t level, shiny;
  uint16_t hp, atk, def, spe;
  char nick[12];
  uint8_t reg[19];             // Pokedex, 1 bit per species
};

// The wire format: these bytes in this order, little-endian, on the ESP32 and on the Mac alike.
// Changing them breaks talking to boards on older firmware.
static_assert(sizeof(BuddyMsg) == 65, "BuddyMsg wire size");
static_assert(offsetof(BuddyMsg, from) == 6 && offsetof(BuddyMsg, kind) == 18 && offsetof(BuddyMsg, dex) == 22 &&
                  offsetof(BuddyMsg, hp) == 26 && offsetof(BuddyMsg, nick) == 34 && offsetof(BuddyMsg, reg) == 46,
              "BuddyMsg wire layout");

inline void buddyInit(BuddyMsg &m, BuddyType type, uint32_t from, uint32_t to, uint32_t session) {
  memset(&m, 0, sizeof(m));
  memcpy(m.magic, "PKG1", 4);
  m.ver = BUDDY_VER;
  m.type = type;
  m.from = from;
  m.to = to;
  m.session = session;
}

inline bool buddyDexOk(int16_t d) { return d >= 1 && d <= 151; }

// a network packet to BuddyMsg, only if it makes sense. Cleans the nickname: it is drawn on screen.
inline bool buddyParse(const uint8_t *buf, size_t len, BuddyMsg &m) {
  if (len != sizeof(BuddyMsg)) return false;
  memcpy(&m, buf, sizeof(BuddyMsg));
  if (memcmp(m.magic, "PKG1", 4) != 0 || m.ver != BUDDY_VER) return false;
  if (m.type < BM_HELLO || m.type >= BM_END || m.type == BM_FISH || ((m.type == BM_SCORE || m.type == BM_BOARD || m.type == BM_CLOUD) && m.from != BUDDY_RELAY_ID) || m.from == 0) return false;
  if (m.type == BM_HELLO || m.type == BM_FIGHTER || m.type == BM_OFFER || m.type == BM_CONFIRM) {
    if (!buddyDexOk(m.dex)) return false;
  }
  if ((m.type == BM_HELLO || m.type == BM_FIGHTER) && (m.level < 1 || m.level > 100)) return false;
  if (m.type == BM_FIGHTER) {
    if (m.hp < 1 || m.def < 1) return false;
    if (m.hp > BUDDY_MAX_STAT || m.atk > BUDDY_MAX_STAT || m.def > BUDDY_MAX_STAT || m.spe > BUDDY_MAX_STAT) return false;
  }
  if (m.type == BM_INVITE && (m.kind < BK_BATTLE || m.kind > BK_SURF)) return false;
  if (m.type == BM_VBALL && (m.hp > 466 || m.atk > 4000)) return false;  // its x at the net; curve + 2000
  if (m.type == BM_VMISS && (m.atk > 9 || m.def > 9)) return false;  // the score
  if (m.type == BM_SURF && (m.hp > 466 || m.move > 1)) return false;  // x on the water; crashed or not
  if (m.type == BM_MOVE && m.move > 1) return false;
  if ((m.type == BM_ROUND || m.type == BM_ANSWER || m.type == BM_RESULT) && m.turn >= SD_ROUNDS) return false;
  if (m.type == BM_ANSWER && m.move > SD_NO_PICK) return false;
  if (m.type == BM_RESULT && m.move > SD_GUEST) return false;
  m.nick[sizeof(m.nick) - 1] = 0;
  for (char *c = m.nick; *c; c++) {
    if (*c < 32 || *c > 126) {  // anything that isn't printable ASCII doesn't reach the screen
      m.nick[0] = 0;
      break;
    }
  }
  m.shiny = m.shiny ? 1 : 0;
  return true;
}

// ----- the leaderboard's best three (BM_BOARD, 2.2.15), for the Games menu's leaderboard pages -----
// Asked of the relay alone (buddyNetReport(): kind = one game, or BOARD_ALL for all), never of a buddy. The relay
// answers each game in a BM_BOARD of its own (from = BUDDY_RELAY_ID, to = the one that asked; relay/src/board.js
// boardReply()): kind = the game as the Games menu numbers them (Reel Fishing's, 5, its biggest fish), move = how many
// (0..3), session = the first's score, hp and atk = the second's (its low and high halves), def and spe = the third's,
// nick = the first two tags, reg = the third's tag then each one's month and day, dex and shiny = Reel Fishing's first
// fish; Berry Defend's (9): reg[10..12] each one's Pokemon, reg[13..15] the wave each reached. A tag as the board shows
// it, four characters (spaces after a shorter one): ---- for none, **** for a rude one
#define BOARD_ALL 0xFF
#define BOARD_TOP 3
#define BOARD_MAX_SCORE 9999999UL  // more than any game's best can be (Pinball's most)
struct BoardTop {
  uint8_t n;  // how many (0: nobody yet)
  uint32_t score[BOARD_TOP];
  char tag[BOARD_TOP][5];
  uint8_t mon[BOARD_TOP], day[BOARD_TOP];
  int16_t fishDex;  // Reel Fishing's first: its kind (0: none)
  bool fishShiny;
  uint8_t monDex[BOARD_TOP];  // Rush Defend's (game 9): the Pokemon each was made with (0: none), at reg[10..12]
  uint8_t wave[BOARD_TOP];    // ...and the wave each reached (0: not known), at reg[13..15]
};
inline void boardAskMsg(BuddyMsg &m, uint32_t from, uint8_t game = BOARD_ALL) {
  buddyInit(m, BM_BOARD, from, 0, 0);
  m.kind = game;
  m.turn = BOARD_SEASON;
}
// a BM_BOARD from the relay (buddyParse() lets only the relay's through) to its game's best three; false (b untouched)
// if it doesn't make sense. Every game has one, Who's That? (1) too since 2.3.2 (2.3.2 itself still refused its three
// here, so its page never showed them: Fedor, "devices arent showing the leaderboard for Whos that")
inline bool boardFrom(const BuddyMsg &m, BoardTop &b) {
  if (m.type != BM_BOARD || m.kind > 9 || m.move > BOARD_TOP) return false;  // (8: Pic Snap's; 9: Rush Defend's)
  BoardTop t;
  memset(&t, 0, sizeof(t));
  t.n = m.move;
  const uint32_t sc[BOARD_TOP] = { m.session, (uint32_t)m.hp | (uint32_t)m.atk << 16, (uint32_t)m.def | (uint32_t)m.spe << 16 };
  for (int i = 0; i < t.n; i++) {
    const char *s = i < 2 ? m.nick + 4 * i : (const char *)m.reg;
    for (int k = 0; k < 4 && s[k]; k++) {
      if (s[k] < 32 || s[k] > 126) return false;
      t.tag[i][k] = s[k];
    }
    for (int k = 3; k >= 0 && t.tag[i][k] == ' '; k--) t.tag[i][k] = 0;
    t.mon[i] = m.reg[4 + 2 * i];
    t.day[i] = m.reg[5 + 2 * i];
    if (t.mon[i] < 1 || t.mon[i] > 12 || t.day[i] < 1 || t.day[i] > 31 || sc[i] > BOARD_MAX_SCORE) return false;
    t.score[i] = sc[i];
  }
  if (m.kind == 5 && t.n) {
    if (!buddyDexOk(m.dex)) return false;
    t.fishDex = m.dex;
    t.fishShiny = m.shiny;
  }
  if (m.kind == 9)  // (a relay before Rush Defend's species sends none: 0, and the page shows the day; its waves the same)
    for (int i = 0; i < t.n; i++) {
      t.monDex[i] = buddyDexOk(m.reg[10 + i]) ? m.reg[10 + i] : 0;
      t.wave[i] = m.reg[13 + i];
    }
  b = t;
  return true;
}

inline bool buddyRegHas(const uint8_t *reg, int16_t dex) {
  return buddyDexOk(dex) && (reg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
}

#define BUDDY_MAX 4  // buddies at once: with your own Pokemon, a party of 5 on screen

// one buddy on the network, kept while its greetings keep coming
struct BuddyPeer {
  bool on = false;
  uint32_t id = 0, seen = 0;
  int16_t dex = 0;
  uint8_t level = 1, shiny = 0;
  char nick[12] = "";
  uint8_t reg[19] = {};
  uint16_t hp = 0, atk = 0, def = 0, spe = 0;  // its battle stats, from its greetings (0: an older version)
  uint8_t feat = 0;  // what it can do (BUDDY_FEAT_*), from its greetings (0: an older version)
};

// true if it has just arrived
inline bool buddyPeerHello(BuddyPeer &p, const BuddyMsg &m, uint32_t now) {
  if (p.on && p.id != m.from) return false;
  bool arrived = !p.on;
  p.on = true;
  p.id = m.from;
  p.seen = now;
  p.dex = m.dex;
  p.level = m.level;
  p.shiny = m.shiny;
  memcpy(p.nick, m.nick, sizeof(p.nick));
  memcpy(p.reg, m.reg, sizeof(p.reg));
  // older versions send zeros here; nonsense counts as unknown too
  bool ok = m.hp <= BUDDY_MAX_STAT && m.atk <= BUDDY_MAX_STAT && m.def <= BUDDY_MAX_STAT && m.spe <= BUDDY_MAX_STAT;
  p.hp = ok ? m.hp : 0;
  p.atk = ok ? m.atk : 0;
  p.def = ok ? m.def : 0;
  p.spe = ok ? m.spe : 0;
  p.feat = m.kind;
  return arrived;
}

// ----- a raised Pokemon in a trade (2.3.3) -----
// A BM_OFFER with turn = BUDDY_OFFER_RAISED carries the offered one's whole record, as the Lv 100 Club keeps it (pet.cpp
// keptPack(), its first 37 bytes: the form, its genes and training, its bond, weight, care, its battles, its age (the
// level), the day it was met, its nickname): bytes 0-18 in reg, 19-25 in hp..spe with a checksum of 0-25 after them,
// 26-36 (the nickname) in nick. Dex, shiny and level (its stars) as any offer's. Only to a buddy with BUDDY_FEAT_RAISED
#define BUDDY_OFFER_RAISED 1
#define BUDDY_TRADE_REC 37
inline uint8_t buddyRecSum(const uint8_t *rec) {
  uint8_t s = 0x5A;
  for (int i = 0; i < 26; i++) s = (uint8_t)(s * 31 + rec[i]);
  return s;
}
inline void buddyOfferPut(BuddyMsg &m, const uint8_t *rec) {
  memcpy(m.reg, rec, 19);
  uint8_t mid[8];
  memcpy(mid, rec + 19, 7);
  mid[7] = buddyRecSum(rec);
  memcpy(&m.hp, mid, 8);  // (hp, atk, def, spe: eight bytes in a row on the wire)
  memcpy(m.nick, rec + 26, 11);
  m.nick[11] = 0;
  m.turn = BUDDY_OFFER_RAISED;
}
// the record back out of an offer (rec: BUDDY_TRADE_REC bytes or more); false if it carries none, or it doesn't check
// out, or it isn't the form offered
inline bool buddyOfferGet(const BuddyMsg &m, uint8_t *rec) {
  if (m.type != BM_OFFER || m.turn != BUDDY_OFFER_RAISED) return false;
  memset(rec, 0, BUDDY_TRADE_REC);
  memcpy(rec, m.reg, 19);
  uint8_t mid[8];
  memcpy(mid, &m.hp, 8);
  memcpy(rec + 19, mid, 7);
  memcpy(rec + 26, m.nick, 11);  // (buddyParse() emptied a nickname that won't print: it comes without one)
  if (mid[7] != buddyRecSum(rec)) return false;
  int16_t dex = (int16_t)(rec[0] | rec[1] << 8);
  return dex == m.dex && (rec[2] & 1) == (m.shiny ? 1 : 0);
}

// what a buddy could trade: its pokedex minus the one it is raising (sent in its greetings)
inline int buddyTradeable(const BuddyPeer &p) {
  int n = 0;
  for (int d = 1; d <= 151; d++) n += buddyRegHas(p.reg, d);
  return n - (buddyRegHas(p.reg, p.dex) ? 1 : 0);
}

inline bool buddyPeerGone(const BuddyPeer &p, uint32_t now) { return p.on && now - p.seen > BUDDY_TIMEOUT_MS; }

// every buddy around: the slot of this id, -1 if it isn't one
inline int buddyFind(const BuddyPeer *ps, uint32_t id) {
  for (int i = 0; i < BUDDY_MAX; i++)
    if (ps[i].on && ps[i].id == id) return i;
  return -1;
}

inline int buddyCount(const BuddyPeer *ps) {
  int n = 0;
  for (int i = 0; i < BUDDY_MAX; i++) n += ps[i].on;
  return n;
}

// a greeting: updates its buddy, or gives it a free slot. The slot, or -1 when all are taken
// (the fifth buddy waits until one leaves). *arrived = it is new.
inline int buddyHello(BuddyPeer *ps, const BuddyMsg &m, uint32_t now, bool *arrived) {
  int i = buddyFind(ps, m.from);
  if (i < 0)
    for (int j = 0; j < BUDDY_MAX && i < 0; j++)
      if (!ps[j].on) i = j;
  if (i < 0) return -1;
  *arrived = buddyPeerHello(ps[i], m, now);
  return i;
}

// Where each Pokemon stands on the main screen when others are there (n = buddies on screen, or 1
// for the daily visitor). Yours always stands in the middle, a size bigger than the rest, so it is
// never mistaken for a buddy of the same species; the others stand at the sides, smaller the more
// there are. Alone, yours walks around as always.
#define PARTY_MINE_X 233
// round ten: the one other at home stands on yours' left at full size, the hearts between them (Catch151.ino
// partyAtHome()); the rest are in the yard behind the balloons. partyBuddyX() is where they stood before
#define PARTY_ONE_X 110
#define PARTY_HEART_X 152
inline int16_t partyBuddyX(int n, int k) {  // k = 1..n: the buddies in slot order
  static const int16_t ONE[] = { 368 }, TWO[] = { 98, 368 }, THREE[] = { 108, 332, 410 }, FOUR[] = { 56, 136, 330, 410 };
  const int16_t *xs = n <= 1 ? ONE : n == 2 ? TWO : n == 3 ? THREE : FOUR;
  int i = k - 1;
  if (i < 0) i = 0;
  if (i > (n < 1 ? 0 : n > 4 ? 3 : n - 1)) i = n < 1 ? 0 : (n > 4 ? 3 : n - 1);
  return xs[i];
}
inline uint8_t partyScale(int n, bool mine) {
  if (n <= 0) return 5;  // alone: as always
  if (mine) return n <= 2 ? 4 : 3;
  return n <= 2 ? 3 : 2;
}
inline int16_t partyHalf(int n) { return n <= 2 ? 56 : 38; }   // half the ground a buddy takes
inline int16_t partyTall(int n) { return n <= 2 ? 110 : 80; }  // how tall it stands, for touches

// battle between two: both boards draw the same numbers from the same seed (the session)
inline uint32_t pvpRand(uint32_t &r) {
  uint32_t x = r ? r : 1;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  r = x;
  return x;
}

inline uint8_t pvpRoll(uint32_t &r) { return 85 + pvpRand(r) % 16; }

// A Showdown round, the same on both boards: from the session (both know it) and the round number,
// the Pokemon to guess and its 3 options (answer at a random place, two other species).
inline void sdRoundOf(uint32_t session, uint8_t round, int16_t *answer, int16_t opts[3]) {
  uint32_t r = session ^ (0x9E3779B9u * (round + 1));
  int16_t a = 1 + pvpRand(r) % 151, x = 1 + pvpRand(r) % 151, y = 1 + pvpRand(r) % 151;
  uint8_t pos = pvpRand(r) % 3;
  while (x == a) x = x % 151 + 1;
  while (y == a || y == x) y = y % 151 + 1;
  opts[pos] = a;
  opts[(pos + 1) % 3] = x;
  opts[(pos + 2) % 3] = y;
  *answer = a;
}

// The referee: who takes the round from both answers. Each time counts from when that player's own
// screen showed the silhouette, so the network delay between boards doesn't decide it.
inline uint8_t sdWinner(bool hostRight, uint16_t hostMs, bool guestRight, uint16_t guestMs) {
  if (hostRight && guestRight) return hostMs <= guestMs ? SD_HOST : SD_GUEST;
  return hostRight ? SD_HOST : guestRight ? SD_GUEST : SD_NOBODY;
}

// who attacks first, seen from this board. Always consumes one roll, and on a speed tie
// the roll chooses by id, so both boards agree.
inline bool pvpMineFirst(uint16_t mySpe, uint16_t foeSpe, uint32_t myId, uint32_t foeId, uint32_t &r) {
  bool coin = pvpRand(r) & 1;
  if (mySpe != foeSpe) return mySpe > foeSpe;
  return (myId < foeId) == coin;
}
