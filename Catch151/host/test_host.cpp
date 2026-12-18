// Tests for the host layer, without a window. The first ones are individual pieces; the last one starts the whole
// game against the real sprites and a save in a temporary folder.
#include <arpa/inet.h>
#include <dirent.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctime>
#include <string>
#include <vector>
#include <algorithm>
#include <cstring>
#include "U8g2lib.h"
#include "buddy_net.h"
#include "audio.h"
#include "savename.h"
#include "sfx_notes.h"
#include <math.h>
#include "glcdfont.h"
#include "host.h"
#include "host_crt.h"
#include "host_hal.h"
#include "host_internal.h"
#include "rtcbat.h"
#include "pinball.h"  // Pinball's state, to check the game played (the sketch's pin)
#include "berrymatch.h"  // BerryMatch's, the same (the sketch's bm)
#include "picsnap.h"  // Pic Snap's, the same (the sketch's ps)
#include "rushdefend.h"  // Rush Defend's, the same (the sketch's rd)
#include "dungeon.h"  // Dungeon Crawler's, the same (the sketch's dn)
#include "i18n.h"
#include "pet.h"
#include "press.h"
#include "sdmon.h"
#include "power.h"
#include "music.h"
#include "cry.h"
#include "voice_json.h"
#include "dex_json.h"
#include <Preferences.h>

uint8_t hostMusicWanted();  // host_audio.cpp: the track the game wants now (V2's music; 0 with V1)

static int gFails = 0, gChecks = 0;
static void failState();  // once the game runs: what's open and the touch's state, under a failed check
#define CHECK(cond)                                                     \
  do {                                                                  \
    gChecks++;                                                          \
    if (!(cond)) {                                                      \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
      failState();                                                      \
      gFails++;                                                         \
    }                                                                   \
  } while (0)

static std::string tempDir() {
  char t[] = "/tmp/pokehost.XXXXXX";
  return std::string(mkdtemp(t));
}

static void removeDir(const std::string &dir) {
  if (DIR *d = opendir(dir.c_str())) {
    while (dirent *e = readdir(d))
      if (e->d_name[0] != '.' || strlen(e->d_name) > 2) unlink((dir + "/" + e->d_name).c_str());
    closedir(d);
  }
  rmdir(dir.c_str());
}

static std::vector<uint8_t> readFile(const std::string &path) {
  std::vector<uint8_t> v;
  if (FILE *f = fopen(path.c_str(), "rb")) {
    fseek(f, 0, SEEK_END);
    v.resize((size_t)ftell(f));
    rewind(f);
    if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear();
    fclose(f);
  }
  return v;
}

static int countColor(Arduino_Canvas &c, uint16_t color) {
  int n = 0;
  for (int i = 0; i < c.width() * c.height(); i++) n += c.framebuffer()[i] == color;
  return n;
}

static void testCanvas() {
  Arduino_Canvas c(466, 466);
  CHECK(c.begin());
  c.fillScreen(0);
  c.fillRect(-5, -5, 10, 10, 0xFFFF);  // clipped to 5x5
  CHECK(countColor(c, 0xFFFF) == 25);
  c.fillScreen(0);
  c.fillRect(460, 460, 100, 100, 0xFFFF);  // via the opposite corner
  CHECK(countColor(c, 0xFFFF) == 36);

  c.fillScreen(0);
  c.fillCircle(233, 233, 100, 0xF800);
  uint16_t *fb = c.framebuffer();
  CHECK(fb[233 * 466 + 233] == 0xF800);
  CHECK(fb[233 * 466 + 133] == 0xF800);  // left edge
  CHECK(fb[233 * 466 + 132] == 0);
  CHECK(fb[133 * 466 + 133] == 0);       // the square's corner falls outside
  int area = countColor(c, 0xF800);
  CHECK(area > 31000 && area < 31800);   // pi * r^2 = 31416

  c.fillScreen(0);
  c.fillRoundRect(10, 10, 100, 50, 12, 0x07E0);
  CHECK(fb[10 * 466 + 10] == 0);          // rounded corner
  CHECK(fb[35 * 466 + 10] == 0x07E0);     // left side
  CHECK(fb[35 * 466 + 109] == 0x07E0);    // right side, inclusive
  CHECK(fb[35 * 466 + 110] == 0);

  c.fillScreen(0);
  c.fillTriangle(100, 100, 200, 100, 150, 200, 0x001F);
  CHECK(fb[100 * 466 + 150] == 0x001F);
  CHECK(fb[200 * 466 + 150] == 0x001F);
  CHECK(fb[201 * 466 + 150] == 0);

  // classic text: pixel by pixel against the font table, and the same measurement textW() uses
  c.fillScreen(0);
  c.setTextColor(0xFFFF);
  c.setTextSize(2);
  c.setCursor(50, 60);
  c.print("A");
  for (int col = 0; col < 5; col++)
    for (int row = 0; row < 8; row++) {
      bool on = (GLCD_FONT['A' * 5 + col] >> row) & 1;
      CHECK((fb[(60 + row * 2) * 466 + 50 + col * 2] != 0) == on);
    }
  CHECK(c.getCursorX() == 62);
  int16_t x1, y1;
  uint16_t w, h;
  c.getTextBounds("ABC", 0, 0, &x1, &y1, &w, &h);
  CHECK(w == 36 && h == 16 && y1 == 0);
}

static void testU8g2() {
  std::vector<uint8_t> ja = readFile("fonts/unifont_t_japanese3.u8g2");
  std::vector<uint8_t> ko = readFile("fonts/unifont_t_korean2.u8g2");
  CHECK(!ja.empty() && !ko.empty());
  if (ja.empty() || ko.empty()) return;
  Arduino_Canvas c(466, 466);
  c.begin();
  c.setTextColor(0xFFFF);
  c.setFont(ja.data());
  c.setUTF8Print(true);
  int16_t x1, y1;
  uint16_t w, h;
  c.setTextSize(1);
  c.getTextBounds("A", 0, 0, &x1, &y1, &w, &h);
  CHECK(y1 < 0);  // anchored at the baseline: applyLangFont() measures the ascent this way
  CHECK(w > 0 && h > 0);
  c.setCursor(100, 100);
  c.print("\xE3\x81\x82");  // kana "a": full width in unifont
  CHECK(c.getCursorX() == 116);
  int ink = countColor(c, 0xFFFF);
  CHECK(ink > 20 && ink < 16 * 16);
  c.setFont(ko.data());
  c.fillScreen(0);
  c.setCursor(100, 100);
  c.print("\xEC\x8B\x9C");  // hangul "si"
  CHECK(countColor(c, 0xFFFF) > 10);

  // every Japanese and Korean text draws all its characters: both fonts are subsets of unifont
  // (korean2 most of all), and a missing one is skipped without a trace
  c.setCursor(100, 100);
  c.print("\xE0\xB8\x81");  // a Thai letter, in neither font: drawn as nothing
  CHECK(c.getCursorX() == 100);
  int missing = 0;
  for (Lang l : { LANG_JA, LANG_KO }) {
    c.setFont(l == LANG_JA ? ja.data() : ko.data());
    gLang = l;
    std::vector<const char *> texts;
    for (int id = 0; id < STR_COUNT; id++) texts.push_back(T((StrId)id));
    for (int m = 0; m < MED_COUNT; m++) {
      texts.push_back(medalName(m));
      texts.push_back(medalLabel(m));
      texts.push_back(medalDesc(m));
      texts.push_back(medalHow(m));
    }
    for (const char *t : texts) {
      for (const char *p = t; *p;) {
        int n = (*p & 0x80) == 0 ? 1 : (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : 4;
        std::string ch(p, n);
        p += n;
        if (ch == " " || ch == "\n") continue;
        if (n == 4) {  // beyond the fonts' reach (an emoji)
          missing++;
          continue;
        }
        c.setCursor(100, 100);
        c.print(ch.c_str());
        if (c.getCursorX() == 100) {
          if (missing++ < 10) printf("  no glyph for \"%s\" in: %s\n", ch.c_str(), t);
        }
      }
    }
  }
  gLang = LANG_DEFAULT;
  CHECK(missing == 0);

  c.setFont();
  c.setUTF8Print(false);
  c.setCursor(0, 0);
  c.print("A");
  CHECK(c.getCursorX() == 6);
}

// V2's save under a name of its own (savename.h): a save from before the rename is read as the new one's and
// written under the new name at the next flush, the old file as it was; a new file already there wins; starting
// over empties the old one too, so it can't come back
static void testSaveRename() {
  std::string d = tempDir(), oldF = d + "/" SAVE_NS_OLD ".prefs", newF = d + "/" SAVE_NS_NEW ".prefs";
  FILE *f = fopen(oldF.c_str(), "w");
  fputs("lvl 2a\nnm 41736800\n", f);
  fclose(f);
  std::vector<uint8_t> before = readFile(oldF);
  hostPrefsSetDir(d.c_str());
  saveMigrate();
  {
    Preferences p;
    p.begin(SAVE_NS, true);
    CHECK(p.getUChar("lvl") == 0x2a);
    p.end();
  }
  CHECK(readFile(newF).empty());  // (to disk at the flush)
  hostPrefsFlush();
  CHECK(readFile(newF) == before);
  CHECK(readFile(oldF) == before);
  {
    Preferences p;
    p.begin(SAVE_NS);
    p.putUChar("lvl", 7);
    p.end();
  }
  hostPrefsFlush();
  hostPrefsSetDir(d.c_str());  // the next start
  saveMigrate();
  {
    Preferences p;
    p.begin(SAVE_NS, true);
    CHECK(p.getUChar("lvl") == 7);
    p.end();
  }
  saveForgetOld();
  hostPrefsFlush();
  CHECK(readFile(oldF).empty());
  CHECK(!readFile(newF).empty());
  unlink(oldF.c_str());
  unlink(newF.c_str());
  rmdir(d.c_str());
  hostPrefsSetDir(nullptr);
}

static void testPrefs() {
  std::string dir = tempDir();
  hostPrefsSetDir(dir.c_str());
  {
    Preferences p;
    p.begin("ns");
    p.putUChar("uc", 200);
    p.putShort("s", -5);
    p.putUInt("ui", 4000000000u);
    p.putBool("b", true);
    p.putString("str", "hey!");
    const uint8_t raw[3] = {1, 0, 255};
    p.putBytes("raw", raw, 3);
    p.putBytes("nothing", raw, 0);
    p.end();
    Preferences ro;
    ro.begin("ns", true);
    CHECK(ro.putUChar("uc", 1) == 0);  // read-only
    CHECK(ro.getUChar("uc") == 200);
    ro.end();
  }
  CHECK(readFile(dir + "/ns.prefs").empty());  // to disk on flush, not on every put
  hostPrefsFlush();
  CHECK(!readFile(dir + "/ns.prefs").empty());
  CHECK(readFile(dir + "/ns.prefs.tmp").empty());

  hostPrefsSetDir(dir.c_str());  // like a fresh start
  {
    Preferences p;
    p.begin("ns");
    CHECK(p.getUChar("uc") == 200);
    CHECK(p.getShort("s") == -5);
    CHECK(p.getUInt("ui") == 4000000000u);
    CHECK(p.getBool("b"));
    char s[8];
    CHECK(p.getString("str", s, sizeof s) == 4 && strcmp(s, "hey!") == 0);
    uint8_t raw[4] = {9, 9, 9, 9};
    CHECK(p.getBytes("raw", raw, 4) == 3 && raw[0] == 1 && raw[1] == 0 && raw[2] == 255 && raw[3] == 9);
    CHECK(p.isKey("nothing"));
    CHECK(p.getUChar("no-such-key", 7) == 7);
    CHECK(p.getUShort("uc", 7) == 7);  // different size: the default value
    CHECK(p.remove("uc") && !p.isKey("uc"));
    p.clear();
    CHECK(!p.isKey("s"));
    p.end();
  }
  hostPrefsFlush();
  hostPrefsSetDir(dir.c_str());
  {
    Preferences p;
    p.begin("ns");
    CHECK(!p.isKey("s"));  // the removal reaches disk too
    p.end();
  }
  hostPrefsSetDir(nullptr);
  removeDir(dir);
}

// a UDP socket on loopback, port chosen by the system
static int loopSock(uint16_t &port) {
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t len = sizeof(a);
  if (s < 0 || bind(s, (sockaddr *)&a, sizeof(a)) != 0 || getsockname(s, (sockaddr *)&a, &len) != 0) return -1;
  timeval tv = {1, 0};  // a lost packet fails the test instead of hanging it
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  port = ntohs(a.sin_port);
  return s;
}

static void sendLoop(int s, uint16_t port, const void *data, size_t len) {
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  sendto(s, data, len, 0, (sockaddr *)&a, sizeof(a));
}

// what the host takes out of buddyNetPoll() within a second
static bool pollFor(BuddyMsg &m) {
  for (int i = 0; i < 100; i++) {
    if (buddyNetPoll(m)) return true;
    usleep(10000);
  }
  return false;
}

// the host's buddy radio against a socket playing a Knomi, on loopback so nothing leaves the machine
static void testBuddy() {
  std::string dir = tempDir();
  hostPrefsSetDir(dir.c_str());
  uint32_t me = buddyNetId();
  CHECK(me != 0);
  CHECK(buddyNetId() == me);  // stable
  {
    Preferences p;
    p.begin("buddy", true);
    CHECK(p.getUInt("id") == me);  // kept with the save
    p.end();
  }
  {  // the leaderboard key (buddy.h): made once, the same each time, kept with the id, apart from the pet's save
    uint8_t k1[BUDDY_KEY_LEN], k2[BUDDY_KEY_LEN], kept[BUDDY_KEY_LEN] = {};
    buddyNetKey(k1);
    buddyNetKey(k2);
    CHECK(!buddyKeyBlank(k1) && !memcmp(k1, k2, BUDDY_KEY_LEN));
    Preferences p;
    p.begin("buddy", true);
    CHECK(p.getBytes("key", kept, BUDDY_KEY_LEN) == BUDDY_KEY_LEN && !memcmp(kept, k1, BUDDY_KEY_LEN));
    p.end();
  }
  hostPrefsFlush();
  CHECK(!readFile(dir + "/buddy.prefs").empty());

  uint16_t knomiPort = 0, hostPort = 0;
  int knomi = loopSock(knomiPort);
  int spare = loopSock(hostPort);  // only to get a free port for the host
  CHECK(knomi >= 0 && spare >= 0);
  close(spare);
  hostBuddyNetConfig(true, hostPort, "127.0.0.1", knomiPort);
  CHECK(buddyNetUp());

  // the host greets: the Knomi gets the same 65 bytes and understands them
  BuddyMsg hello;
  buddyInit(hello, BM_HELLO, me, 0, 0);
  hello.dex = 25;
  hello.level = 12;
  strcpy(hello.nick, "Sparky");
  hello.reg[3] = 0x81;
  buddyNetSend(hello);
  uint8_t buf[128];
  ssize_t got = recv(knomi, buf, sizeof(buf), 0);
  CHECK(got == 65);
  CHECK(memcmp(buf, "PKG1", 4) == 0 && buf[4] == BUDDY_VER && buf[5] == BM_HELLO);
  CHECK(buf[6] == (me & 0xff) && buf[9] == (me >> 24));  // little-endian, as on the ESP32
  CHECK(buf[22] == 25 && buf[23] == 0 && buf[24] == 12);
  BuddyMsg back;
  CHECK(got > 0 && buddyParse(buf, (size_t)got, back));
  CHECK(back.from == me && back.dex == 25 && strcmp(back.nick, "Sparky") == 0 && back.reg[3] == 0x81);

  // the Knomi answers; garbage, echoes of our own and messages for others are dropped
  const uint32_t knomiId = 0x12345679;
  sendLoop(knomi, hostPort, "garbage", 7);
  BuddyMsg echo = hello;
  sendLoop(knomi, hostPort, &echo, sizeof(echo));
  BuddyMsg other;
  buddyInit(other, BM_INVITE, knomiId, me + 2, 7);
  other.kind = BK_BATTLE;
  sendLoop(knomi, hostPort, &other, sizeof(other));
  BuddyMsg invite = other;
  invite.to = me;
  sendLoop(knomi, hostPort, &invite, sizeof(invite));
  BuddyMsg in;
  CHECK(pollFor(in));
  CHECK(in.type == BM_INVITE && in.from == knomiId && in.to == me && in.session == 7 && in.kind == BK_BATTLE);
  CHECK(!buddyNetPoll(in));

  // with the buddy known, replies still reach it
  buddyNetSetPeer(knomiId);
  sendLoop(knomi, hostPort, &invite, sizeof(invite));
  CHECK(pollFor(in));
  BuddyMsg accept;
  buddyInit(accept, BM_ACCEPT, me, knomiId, 7);
  buddyNetSend(accept);
  got = recv(knomi, buf, sizeof(buf), 0);
  CHECK(got == 65 && buddyParse(buf, (size_t)got, back) && back.type == BM_ACCEPT && back.to == knomiId);
  buddyNetSetPeer(0);

  hostBuddyNetConfig(false, 0, nullptr, 0);  // the rest of the tests stay off the network
  CHECK(!buddyNetUp());
  close(knomi);
  hostPrefsSetDir(nullptr);
  removeDir(dir);
}

// the relay: what a front end hands over reaches the game, and nothing goes out while alone
static std::vector<std::vector<uint8_t> > gRelayOut;
static void relayOut(const uint8_t *d, int n) { gRelayOut.push_back(std::vector<uint8_t>(d, d + n)); }

static void testRelay() {
  hostBuddyNetConfig(false, 0, nullptr, 0);  // UDP off: only the relay
  CHECK(!buddyNetUp());
  hostRelayConnected(relayOut);
  CHECK(buddyNetUp());
  CHECK(buddyNetRelayFresh() && !buddyNetRelayFresh());  // newly connected: once
  uint32_t me = buddyNetId();
  BuddyMsg hello;
  buddyInit(hello, BM_HELLO, buddyNetId(), 0, 0);
  hello.dex = 25;
  hello.level = 5;
  buddyNetSend(hello);
  CHECK(gRelayOut.empty());  // alone: nothing sent
  BuddyMsg fishMsg;  // ...but a report goes even alone (the relay keeps the heaviest fish), and comes back to nobody
  buddyInit(fishMsg, BM_FISH, me, 0, 0);
  fishMsg.dex = 130;
  fishMsg.hp = 2418;
  buddyNetReport(fishMsg);
  CHECK(gRelayOut.size() == 1 && gRelayOut[0].size() == 65 && gRelayOut[0][5] == BM_FISH);
  gRelayOut.clear();
  BuddyMsg back;
  fishMsg.from = 0x4321;
  hostRelayReceived((const uint8_t *)&fishMsg, sizeof(fishMsg));
  CHECK(!buddyNetPoll(back));  // a BM_FISH is never taken from a buddy
  BuddyMsg top;  // a BM_SCORE: only the relay's answer to ours (you're the first of a game), never a buddy's
  buddyInit(top, BM_SCORE, 0x4321, me, 48250);
  top.kind = 6;
  hostRelayReceived((const uint8_t *)&top, sizeof(top));
  CHECK(!buddyNetPoll(back));
  top.from = BUDDY_RELAY_ID;
  hostRelayReceived((const uint8_t *)&top, sizeof(top));
  CHECK(buddyNetPoll(back) && back.type == BM_SCORE && back.kind == 6 && back.session == 48250);
  hostRelayPeers(1);
  buddyNetSend(hello);
  CHECK(gRelayOut.size() == 1 && gRelayOut[0].size() == 65);

  BuddyMsg in, got;
  buddyInit(in, BM_HELLO, 0x1234, 0, 0);
  in.dex = 7;
  in.level = 9;
  hostRelayReceived((const uint8_t *)&in, sizeof(in));
  CHECK(buddyNetPoll(got) && got.from == 0x1234 && got.dex == 7);
  buddyInit(in, BM_INVITE, 0x1234, me + 2, 3);  // for someone else: not ours
  in.kind = BK_BATTLE;
  hostRelayReceived((const uint8_t *)&in, sizeof(in));
  hostRelayReceived((const uint8_t *)"junk", 4);
  CHECK(!buddyNetPoll(got));
  buddyInit(in, BM_HELLO, me, 0, 0);  // our own echo
  in.dex = 1;
  in.level = 1;
  hostRelayReceived((const uint8_t *)&in, sizeof(in));
  CHECK(!buddyNetPoll(got));

  hostRelayConnected(nullptr);  // dropped: off again, and nothing more goes out
  CHECK(!buddyNetUp());
  CHECK(!buddyNetRelayFresh());
  buddyNetSend(hello);
  buddyNetReport(fishMsg);
  CHECK(gRelayOut.size() == 1);
}

static bool anySound(int frames) {
  std::vector<int16_t> pcm((size_t)frames);
  hostAudioRender(pcm.data(), frames);
  for (int16_t s : pcm)
    if (s != 0) return true;
  return false;
}

static void testAudio() {
  hostPrefsSetDir(nullptr);
  audioSetEnabled(true);
  audioSetSleeping(false);
  CHECK(!anySound(256));
  sfxPlay(SFX_TAP);          // V2: four notes (132 ms), each in tune: its pitch from its zero crossings
  {
    int ms = 0;
    for (int i = 0; i < SFX[SFX_TAP].len; i++) ms += SFX[SFX_TAP].n[i].ms;
    std::vector<int16_t> pcm((size_t)(HOST_AUDIO_RATE * ms / 1000));
    hostAudioRender(pcm.data(), (int)pcm.size());
    int at = 0;
    for (int i = 0; i < SFX[SFX_TAP].len; i++) {
      const Note &n = SFX[SFX_TAP].n[i];
      int len = HOST_AUDIO_RATE * n.ms / 1000, z = 0;
      for (int k = at + 1; k < at + len; k++) z += (pcm[k - 1] < 0) != (pcm[k] < 0);
      CHECK(fabsf(z * (float)HOST_AUDIO_RATE / (2.0f * len) - n.f) < n.f * 0.04f);
      at += len;
    }
  }
  CHECK(!anySound(256));     // and it ends
  sfxPlay(SFX_BOOT);         // V2: the start-up's ping: E6, then B6 ringing out to nothing (sfxRing())
  {
    const Note *n = SFX[SFX_BOOT].n;
    const int a = HOST_AUDIO_RATE * n[0].ms / 1000, b = HOST_AUDIO_RATE * n[1].ms / 1000;
    std::vector<int16_t> pcm((size_t)(a + b));
    hostAudioRender(pcm.data(), (int)pcm.size());
    int z = 0;
    for (int k = 1; k < a; k++) z += (pcm[k - 1] < 0) != (pcm[k] < 0);
    CHECK(fabsf(z * (float)HOST_AUDIO_RATE / (2.0f * a) - n[0].f) < n[0].f * 0.04f);
    const int c = HOST_AUDIO_RATE / 10;  // B6's first 100 ms: its pitch
    z = 0;
    for (int k = a + 1; k < a + c; k++) z += (pcm[k - 1] < 0) != (pcm[k] < 0);
    CHECK(fabsf(z * (float)HOST_AUDIO_RATE / (2.0f * c) - n[1].f) < n[1].f * 0.04f);
    auto peak = [&](int from, int len) {
      int m = 0;
      for (int k = from; k < from + len; k++) m = std::max(m, abs((int)pcm[k]));
      return m;
    };
    const int w = HOST_AUDIO_RATE / 50;  // 20 ms
    CHECK(peak(a, w) > 4000);               // struck loud
    CHECK(peak(a + b / 2, w) < peak(a, w) / 3);  // halfway, ringing down
    CHECK(peak(a + b - w, w) < 200);        // and all but gone at its end
  }
  CHECK(!anySound(256));
  sfxPlay(SFX_COUNT);        // out of range
  CHECK(!anySound(256));
  audioSetEnabled(false);
  CHECK(!hostSoundEnabled());  // the Mac's Mute Sound item reads the game's own setting
  sfxPlay(SFX_TAP);
  CHECK(!anySound(256));
  hostSetSoundEnabled(true);
  CHECK(audioEnabled());
  hostSetSoundEnabled(false);
  audioSetEnabled(true);
  audioSetSleeping(true);    // no sound while asleep, as on the board
  sfxPlay(SFX_TAP);
  CHECK(!anySound(256));
  audioSetSleeping(false);
}

// the clock: the computer's until a time server answers, then the server's (setting the computer's
// clock changes nothing after that)
static void testClock() {
  uint32_t os = (uint32_t)time(nullptr);
  CHECK(!clockFromNetwork() && clockUtc() == 0);
  int32_t off = (int32_t)(rtcEpoch() - os);  // the computer's time zone
  CHECK(off > -15 * 3600 && off < 15 * 3600);
  CHECK(hostNetTimeWanted());   // asked at start...
  CHECK(!hostNetTimeWanted());  // ...once
  hostNetTime(0);               // no answer
  CHECK(clockPoll() == CLOCK_NONE && !clockFromNetwork());
  hostNetTime(12345);           // nonsense: ignored
  CHECK(clockPoll() == CLOCK_NONE && !clockFromNetwork());
  uint32_t server = os + 3 * 3600;  // the server says three hours later: the computer's clock was set back
  hostNetTime(server);
  CHECK(clockPoll() == CLOCK_TRUSTED);
  CHECK(clockFromNetwork());
  CHECK(clockUtc() >= server && clockUtc() <= server + 2);
  int32_t local = (int32_t)(rtcEpoch() - clockUtc());
  CHECK(local > -15 * 3600 && local < 15 * 3600);  // shown in the computer's time zone
  CHECK(clockPoll() == CLOCK_NONE);
  CHECK(!hostNetTimeWanted());  // no need to ask again yet
}

static void runTicks(int ms) {
  for (int i = 0; i < ms / 5; i++) {
    hostTick();
    usleep(5000);
  }
}

// the real game, from start to finish
extern bool gamesMenuOpen, gameOpen, runOpen;
enum ZoneScreen : uint8_t { ZS_NONE, ZS_PICK, ZS_ZONE };  // (the sketch's)
extern uint32_t runOverT;
extern int8_t introCard;
extern uint32_t lastInteract;

// Under a failed check, once the game runs: what's open, what a touch would meet and the touch's own state, so a
// check that fails only elsewhere (CI's Linux, never this Mac: 2.2.15) says why from its log
static bool gGameOn = false;
static void failState() {
  if (!gGameOn) return;
  extern bool v2RadialOpen, galleryOpen, cardOpen, cardAch, clockOpen, soundOpen, kbOpen, battleOpen, screenOff,
      swallowGesture, holdFired, wasPressed, pressOn;
  extern int galleryPage;
  extern uint8_t cardPage, dimStage, choiceKind;
  extern uint32_t confirmUntil, feedMenuUntil, tStart;
  extern int16_t tX0, tY0, tXl, tYl;
  extern ZoneScreen zoneScreen;
  extern Pet pet;
  extern bool homeModal(), introUp();
  extern int partyOthers();
  printf("  | at %u ms: ring %d gallery %d/%d card %d/%d%s clock %d sound %d games %d kb %d battle %d zone %d intro %d\n",
         (unsigned)millis(), v2RadialOpen, galleryOpen, galleryPage, cardOpen, cardPage, cardAch ? " (medals)" : "",
         clockOpen, soundOpen, gamesMenuOpen, kbOpen, battleOpen, (int)zoneScreen, introUp());
  printf("  | dim %u off %d swallow %d held %d down %d press %d; touch (%d,%d) to (%d,%d) %u ms ago; interacted %u ms ago\n",
         dimStage, screenOff, swallowGesture, holdFired, wasPressed, pressOn, tX0, tY0, tXl, tYl,
         (unsigned)(millis() - tStart), (unsigned)(millis() - lastInteract));
  printf("  | confirm %d choice %u feed %d modal %d (medal %d milestone %d evolve %d) ceremony %d sleeping %d others %d\n",
         confirmUntil != 0, choiceKind, feedMenuUntil != 0, homeModal(), pet.showMedal(), pet.showMilestone(),
         pet.wantEvolveButton(), (int)pet.ceremony, pet.sleeping, partyOthers());
}

static void testGame() {
  std::string res = tempDir(), save = tempDir(), cwd = getcwd(nullptr, 0);
  CHECK(symlink((cwd + "/../tools/sdcard/mons").c_str(), (res + "/mons").c_str()) == 0);
  CHECK(symlink((cwd + "/fonts").c_str(), (res + "/fonts").c_str()) == 0);
  std::string saveSub = save + "/a/b";  // also creates the intermediate folders
  hostInit(res.c_str(), saveSub.c_str());
  gGameOn = true;
  hostSerialPush("HOLIDAY 0");  // the home without the holidays' hats and snow, whatever the date (they're checked below)
  CHECK(!readFile(saveSub + "/" SAVE_NS_NEW ".prefs").empty());
  // every game's how-to card, landed, drawn from what's kept as the boards do (not on a computer: its button lifts under
  // the mouse), and each such frame drawn the old way too: the same picture
  extern bool gCardStillOn, gCardStillCheck;
  extern uint32_t gCardStillChecked, gCardStillWrong;
  gCardStillOn = gCardStillCheck = true;

  runTicks(200);
  CHECK(hostFrameDirty());
  std::vector<uint8_t> rgba(HOST_CANVAS_SIZE * HOST_CANVAS_SIZE * 4);
  hostFrameRGBA(rgba.data());
  CHECK(!hostFrameDirty());
  CHECK(rgba[3] == 255);
  {  // V2: the four starters walk through the Field; a tap shorter than the game's polling interval is not lost:
     // Bulbasaur, then the question's YES, and it's yours at once
    extern Pet pet;
    CHECK(pet.awaitingStarter());
    hostPointer(100, 280, true);
    hostPointer(100, 280, false);
    int16_t x, y;
    CHECK(hostPointerRead(&x, &y) && x == 100 && y == 280);
    runTicks(150);
    CHECK(!hostPointerRead(&x, &y));
    runTicks(400);  // the question slides up
    hostPointer(169, 386, true);
    runTicks(100);
    hostPointer(169, 386, false);
    runTicks(300);
    CHECK(!pet.awaitingStarter() && !pet.isEgg() && pet.speciesId == 1);
    CHECK(hostFrameDirty());
    // the daily visitor comes by the real clock (from 9 to 18 a day): kept away, as the steps below have no one else
    // at home (since 2.4.0 it comes with four buddies here too, so a run after its hour failed in the Pokedex)
    pet.visitorDay = pet.dayNumber();
  }

  // the arrow keys are a ramp, with the sign playerTilt() expects
  hostTiltKeys(false, true);
  runTicks(250);
  CHECK(hostTiltValue() == 1.0f);
  KnomiAccel accel;
  float g[3];
  CHECK(accel.read(g) && g[KNOMI_TILT_AXIS] * KNOMI_TILT_SIGN == 0.5f);
  hostTiltKeys(true, false);
  runTicks(250);
  CHECK(hostTiltValue() == -1.0f);
  hostTiltKeys(false, false);
  runTicks(150);
  CHECK(hostTiltValue() == 0.0f);

  // all four arrows give a step's direction, the last one pressed winning (Dungeon Crawler)
  int8_t dx = 0, dy = 0;
  CHECK(!hostArrowDir(&dx, &dy));
  hostArrowKeys(true, false);
  CHECK(hostArrowDir(&dx, &dy) && dx == 0 && dy == -1);
  hostTiltKeys(true, false);  // left too, pressed later: left
  CHECK(hostArrowDir(&dx, &dy) && dx == -1 && dy == 0);
  hostTiltKeys(false, false);  // left let go: back to up, still held
  CHECK(hostArrowDir(&dx, &dy) && dx == 0 && dy == -1);
  hostArrowKeys(false, true);
  CHECK(hostArrowDir(&dx, &dy) && dx == 0 && dy == 1);
  hostArrowKeys(false, false);
  CHECK(!hostArrowDir(&dx, &dy));

  hostFlushSave();
  std::vector<uint8_t> saved = readFile(saveSub + "/" SAVE_NS_NEW ".prefs");
  std::string text(saved.begin(), saved.end());
  CHECK(text.find("spe ") != std::string::npos || text.find("sp ") != std::string::npos);
  CHECK(!hostRestartRequested());
  // a game opens under its how-to-play card: the text does nothing, Ready, GO! sends it off and the game
  // starts; a swipe sends it off too, and doesn't quit the game
  auto tapAt = [](int16_t x, int16_t y) {
    hostPointer(x, y, true);
    runTicks(150);
    hostPointer(x, y, false);
    runTicks(300);
  };
  hostSerialPush("NOSAVE");
  runTicks(100);
  {
    extern Pet pet;
    CHECK(strlen(pet.gamerTag) == 4 && pet.tagGiven);  // a new player: a tag made up for them (gamertag.h)
    strcpy(pet.gamerTag, "TEST");  // (the gamer tag's own checks are testKeyboard()'s: with one picked, the first game
    pet.tagGiven = false;          // chosen goes straight to its card; without one, its keyboard comes up over it)
  }
  hostSerialPush("SPEC 5");
  runTicks(100);
  hostSerialPush("AWAKE");
  runTicks(100);
  hostSerialPush("GAMES");
  runTicks(300);
  CHECK(gamesMenuOpen && introCard == -1);
  tapAt(150, 128);  // Berry Drop's tile (V2: its cartridge, which stops at 166): its own page, its leaderboard
  CHECK(gamesMenuOpen && !gameOpen);
  tapAt(233, 358);  // TAP TO PLAY
  CHECK(gameOpen && !gamesMenuOpen && introCard == 0);
  runTicks(500);    // landed
  tapAt(233, 240);  // the text
  CHECK(gameOpen && introCard == 0);
  tapAt(233, 335);  // Ready, GO!
  runTicks(400);    // off it goes
  CHECK(gameOpen && introCard == -1);
  hostSerialPush("GAMES");
  runTicks(300);
  gameOpen = false;  // (Berry Drop, left: the menu opens over it in this test)
  tapAt(150, 128);
  tapAt(233, 358);  // (its page's TAP TO PLAY)
  runTicks(500);
  CHECK(gameOpen && introCard == 0);
  hostPointer(233, 380, true);  // a swipe up from the bottom: it would quit a game, here it sends the card
  for (int yy = 380; yy >= 200; yy -= 30) {
    hostPointer(233, yy, true);
    runTicks(20);
  }
  hostPointer(233, 200, false);
  runTicks(500);
  CHECK(gameOpen && introCard == -1);

  // a game that ends goes back to the games menu, not home: Rock Hopper, with no jumps, ends on the first
  // obstacle; a tap on the result closes it (V2: its X; PLAY AGAIN! runs it again)
  gameOpen = false;
  hostSerialPush("GAMES");
  runTicks(300);
  tapAt(170, 300);  // Rock Hopper's tile (V2: its cartridge, the first page's third, from 118 x 238)
  tapAt(233, 358);  // (its page's TAP TO PLAY)
  runTicks(500);
  tapAt(233, 335);  // Ready, GO!
  for (int i = 0; i < 40 && !runOverT; i++) runTicks(200);  // until it has ended
  runTicks(1000);
  CHECK(runOpen && runOverT);  // the result, waiting for a tap
  tapAt(233, 200);  // V2: a tap on its panel does nothing
  CHECK(runOpen && runOverT);
  tapAt(233, 287);  // PLAY AGAIN!: a new run at once
  CHECK(runOpen && !runOverT && introCard == -1);
  for (int i = 0; i < 40 && !runOverT; i++) runTicks(200);
  runTicks(1000);
  CHECK(runOpen && runOverT);
  {  // the Repel row under it: the game closed, the card on the Repel's page (Fedor: "Clicking on repel progress
     // after a mini game should take you to the repel screen")
    extern bool cardOpen, cardAch;
    extern uint8_t cardPage;
    tapAt(233, 354);
    CHECK(!runOpen && !gamesMenuOpen && cardOpen && !cardAch && cardPage == 6);
    cardOpen = false;
    cardPage = 0;
    hostSerialPush("GAMES");
    runTicks(300);
    tapAt(170, 300);  // Rock Hopper again
    tapAt(233, 358);  // (its page's TAP TO PLAY)
    runTicks(500);
    tapAt(233, 335);
    for (int i = 0; i < 40 && !runOverT; i++) runTicks(200);
    runTicks(1000);
    CHECK(runOpen && runOverT);
  }
  tapAt(233, 422);  // the X
  extern int gameAt(int16_t x, int16_t y);
  CHECK(!runOpen && gamesMenuOpen && gameAt(150, 128) < 0);  // back on its own page, to see where it stands
  tapAt(233, 422);  // that page's X: the cartridges
  CHECK(gamesMenuOpen);
  {  // the Games menu's two pages, four cartridges a page (Fedor): the right arrow turns to the second, where
     // Dungeon Crawler, Reel Fishing and Pinball are; Pinball opens under its card, plays (a finger held on the left
     // half raises the left flipper; the button both), and a swipe up quits it (home, as every game's does); the menu
     // opened again is still on its second page; a swipe right goes back to the first
    extern int gameAt(int16_t x, int16_t y);
    extern bool fishOpen, pinOpen;
    extern PinState pin;
    CHECK(gameAt(150, 128) == 0 && gameAt(300, 300) == 4);  // Berry Drop; PikaSurf
    tapAt(432, 228);  // the right arrow, where every paged screen has it
    CHECK(gamesMenuOpen && gameAt(150, 128) == 3 && gameAt(300, 128) == 5 && gameAt(150, 300) == 6 && gameAt(300, 300) == 7);
    tapAt(170, 300);  // Pinball: its page
    // a swipe across its screen turns the page and plays nothing; back on Pinball's, a tap anywhere on the screen
    // plays it (Fedor: "you should be able to click anywhere on that screen to launch the game. Not just the tiny
    // button at the bottom")
    extern bool bmOpen;
    for (int dir = -1; dir <= 1; dir += 2) {  // right to left: on to BerryMatch's; left to right: back
      for (int i = 0; i <= 6; i++) {
        hostPointer(233 - dir * (125 - 250 * i / 6), 200, true);
        runTicks(30);
      }
      hostPointer(233 + dir * 125, 200, false);
      runTicks(400);
      CHECK(gamesMenuOpen && !pinOpen && !bmOpen && gameAt(150, 128) < 0);
    }
    tapAt(233, 200);  // the middle of its screen, its cartridge's picture
    CHECK(pinOpen && !gamesMenuOpen && introCard == 6);
    runTicks(500);
    tapAt(233, 335);  // Ready, GO!
    runTicks(400);
    CHECK(pinOpen && introCard == -1 && pin.phase == PIN_PLAY);
    hostPointer(120, 300, true);  // a finger held on the left half
    runTicks(200);
    CHECK(pin.hold[0] && !pin.hold[1] && pin.flipA[0] == PB_FLIP_UP);
    hostPointer(120, 300, false);
    runTicks(300);
    CHECK(!pin.hold[0] && pin.flipA[0] == PB_FLIP_REST);
    hostButton(true);  // the button (Space): both
    runTicks(200);
    CHECK(pin.hold[0] && pin.hold[1]);
    hostButton(false);
    runTicks(100);
    {  // the ball round the orbit plays on; the last ball down the drain ends the game, its score on show (2.2.15..17:
       // Pic Snap's #define PE_END was Pinball's orbit in the sketch, so an orbit ended the game and the real end was
       // never seen: no balls left and nothing happening)
      extern void pinEvents(uint32_t ev);
      extern uint32_t pinOverT;
      pinEvents(PE_ORBIT);
      CHECK(pinOverT == 0);
      pin.ballsLeft = 0;
      // (the ball in play: the second of play above could take it into the grass, PIN_CATCH, and out of the gap after,
      // so it didn't drain in time: this check failed now and then, 2026-11-28. And on the table, off the ramp and the
      // wire rail: one up the ramp rode on along it wherever it was put, back into play, and failed this check in the
      // 2.4.7 release build, 2026-12-14)
      pin.phase = PIN_PLAY;
      pin.onTrack = false;
      pin.x = 233, pin.y = PB_FLIP_Y + 60, pin.vx = pin.vy = 0;
      for (int i = 0; i < 40 && !pinOverT; i++) runTicks(100);
      CHECK(pin.phase == PIN_END && pinOverT != 0);
    }
    hostPointer(233, 400, true);  // a swipe up quits
    for (int k = 1; k <= 8; k++) {
      hostPointer(233, 400 - k * 30, true);
      runTicks(16);
    }
    hostPointer(233, 160, false);
    runTicks(400);
    CHECK(!pinOpen && !gamesMenuOpen);  // home, as every game's swipe goes
    hostSerialPush("GAMES");  // the menu again, still on its second page
    runTicks(300);
    CHECK(gamesMenuOpen && gameAt(150, 128) == 3);
    {  // BerryMatch, the second page's fourth: under its card (the button, Space, sends it off); a piece touched is
       // picked and one beside it swaps; the arrows move its cursor and Space picks; a swipe up quits
      extern bool bmOpen;
      extern BmState bm;
      tapAt(300, 300);
      tapAt(233, 358);  // (its page's TAP TO PLAY)
      CHECK(bmOpen && !gamesMenuOpen && introCard == 7);
      runTicks(500);
      hostButton(true);
      runTicks(60);
      hostButton(false);
      runTicks(400);
      CHECK(bmOpen && introCard == -1 && bm.phase == BMP_PLAY && bm.moves == BM_MOVES);
      {  // the pieces lie whole on the Knomi's pixels (each of its panel's pixels is a 2x2 block from an even pixel):
         // a Razz Berry's white in whole blocks, never half of one (one pixel off, every piece blurred on the Knomi)
        uint8_t was = bm.b[2][2];
        bm.b[2][2] = BM_RAZZ;
        runTicks(100);
        std::vector<uint8_t> f(HOST_CANVAS_SIZE * HOST_CANVAS_SIZE * 4);
        hostFrameRGBA(f.data());
        auto white = [&](int x, int y) {
          const uint8_t *p = &f[(y * HOST_CANVAS_SIZE + x) * 4];
          return p[0] >= 240 && p[1] >= 240 && p[2] >= 240;
        };
        int x0 = BM_X0 + 2 * BM_CELL, y0 = BM_Y0 + 2 * BM_CELL, whole = 0, split = 0;
        for (int y = y0 & ~1; y < y0 + BM_CELL; y += 2)
          for (int x = x0 & ~1; x < x0 + BM_CELL; x += 2) {
            int w = white(x, y) + white(x + 1, y) + white(x, y + 1) + white(x + 1, y + 1);
            whole += w == 4;
            split += w > 0 && w < 4;
          }
        CHECK(whole > 20);
        CHECK(split == 0);
        bm.b[2][2] = was;
        runTicks(100);
      }
      bmFindHint(bm);
      int8_t h[4];
      memcpy(h, bm.hint, sizeof(h));
      tapAt(BM_X0 + h[0] * BM_CELL + BM_CELL / 2, BM_Y0 + h[1] * BM_CELL + BM_CELL / 2);
      CHECK(bm.selX == h[0] && bm.selY == h[1]);
      tapAt(BM_X0 + h[2] * BM_CELL + BM_CELL / 2, BM_Y0 + h[3] * BM_CELL + BM_CELL / 2);
      for (int i = 0; i < 60 && bm.phase != BMP_PLAY; i++) runTicks(100);
      CHECK(bm.phase == BMP_PLAY && bm.moves == BM_MOVES - 1 + bm.earned && bm.score > 0);
      CHECK(!bm.keys);
      bm.curX = 2, bm.curY = 2;
      hostTiltKeys(false, true);  // Right: the cursor one along
      runTicks(60);
      hostTiltKeys(false, false);
      runTicks(100);
      CHECK(bm.keys && bm.curX == 3 && bm.curY == 2);
      hostButton(true);  // Space: picked
      runTicks(60);
      hostButton(false);
      runTicks(100);
      CHECK(bm.selX == 3 && bm.selY == 2);
      tapAt(30, 233);  // off the board: put down
      CHECK(bm.selX < 0 && bmOpen);
      {  // a piece swiped up from the bottom row, as people swipe in match-3 games: it swaps up and the game stays
         // (2.2.14..17: the swipe out of the game, "berry match crash and close")
        for (int i = 0; i < 60 && bm.phase != BMP_PLAY; i++) runTicks(100);
        int x = BM_X0 + 2 * BM_CELL + BM_CELL / 2, y = BM_Y0 + 4 * BM_CELL + BM_CELL / 2;
        for (int k = 0; k <= 5; k++) {
          hostPointer(x, y - k * 25, true);
          runTicks(16);
        }
        hostPointer(x, y - 125, false);
        runTicks(100);
        CHECK(bmOpen && !gamesMenuOpen && bm.ax == 2 && bm.ay == 4 && bm.bx == 2 && bm.by == 3);
        for (int i = 0; i < 60 && bm.phase != BMP_PLAY; i++) runTicks(100);
      }
      hostPointer(233, 440, true);  // a swipe up from under the board quits
      runTicks(40);  // (the game reads the finger every 20 ms: let it see the press under the board, or it starts the
                     // swipe on the bottom row, a piece swiped ~180..210 px, either side of BM_DRAG_QUIT by timing)
      for (int k = 1; k <= 8; k++) {
        hostPointer(233, 440 - k * 30, true);
        runTicks(16);
      }
      hostPointer(233, 200, false);
      runTicks(400);
      CHECK(!bmOpen && !gamesMenuOpen);
      hostSerialPush("GAMES");  // the menu again, on its second page
      runTicks(300);
      CHECK(gamesMenuOpen && gameAt(150, 128) == 3);
    }
    {  // Pic Snap, alone on the third page: under its card, the first place ready behind it and nobody there yet; the
       // card sent off, a wild one shows up; a tap anywhere takes the photo (the print up), a tap on the print goes on
       // to the next place; the last photo's print ends the roll: the roll, then the score, the record kept; PLAY
       // AGAIN! a new roll; a swipe up quits, its pictures freed
      extern bool psOpen;
      extern PsState ps;
      extern uint32_t psOverT;
      extern Pet pet;
      tapAt(432, 228);  // the right arrow: the third page
      CHECK(gamesMenuOpen && gameAt(150, 128) == 8 && gameAt(300, 128) == 9);  // (Rush Defend beside it)
      tapAt(150, 128);
      extern uint32_t gCardStillMade;
      const uint32_t made0 = gCardStillMade;
      tapAt(233, 358);  // (its page's TAP TO PLAY)
      CHECK(psOpen && !gamesMenuOpen && introCard == 8);
      CHECK(gCardStillMade == made0 + 1);  // its card kept at PLAY, before Pic Snap set its room aside (cardStillEarly())
      runTicks(500);
      CHECK(ps.phase == PSP_LOAD && ps.shot == 0);  // it waits under the card
      CHECK(gCardStillMade == made0 + 1);  // landed as kept: not made again
      {  // its card shows who's playing (Fedor, 2026-11-25: "I like 3 and 4"): a tap there opens the gamer tag's keyboard
         // over the game, which waits under it; its X goes back to the card, still up; a new tag is on the card at once
        extern bool kbOpen, gTagKbOverGame;
        extern Pet pet;
        char was[GAMER_TAG_LEN + 1];
        strcpy(was, pet.gamerTag);
        tapAt(233, 123);  // (its PLAYING AS line, at the card's top)
        CHECK(kbOpen && gTagKbOverGame && psOpen && introCard == 8);
        runTicks(200);
        tapAt(233, 422);  // its X
        CHECK(!kbOpen && !gTagKbOverGame && psOpen && introCard == 8 && ps.phase == PSP_LOAD && !strcmp(pet.gamerTag, was));
        tapAt(233, 123);  // (its PLAYING AS line, at the card's top)
        for (int i = 0; i < 4; i++) hostTypeKey(HOST_KEY_BACKSPACE);
        for (const char *p = "zoe"; *p; p++) hostTypeKey(*p);
        hostTypeKey(HOST_KEY_ENTER);
        runTicks(300);
        CHECK(!kbOpen && psOpen && introCard == 8 && !strcmp(pet.gamerTag, "ZOE"));
        strcpy(pet.gamerTag, was);
        runTicks(200);
      }
      hostButton(true);  // the button (Space): Ready, GO!
      runTicks(60);
      hostButton(false);
      runTicks(300);
      CHECK(introCard == -1 && (ps.phase == PSP_IN || ps.phase == PSP_AIM) && ps.dex > 0);
      extern int16_t snapMonLoaded();
      CHECK(snapMonLoaded() == ps.dex);  // the place's own Pokemon on show
      for (int i = 0; i < 40 && ps.phase != PSP_AIM; i++) runTicks(50);
      CHECK(ps.phase == PSP_AIM);
      tapAt(90, 330);  // anywhere: the photo
      CHECK((ps.phase == PSP_SNAP || ps.phase == PSP_PRINT) && ps.got[0] && ps.score == ps.pts[0]);
      for (int i = 0; i < 40 && ps.phase != PSP_PRINT; i++) runTicks(50);
      CHECK(ps.phase == PSP_PRINT);
      runTicks(PS_PRINT_MIN_S * 1000 + 100);
      // at its foot, in gold, the seconds to the next photo (Fedor: "I just want people to be ready for the next one")
      extern ScaledCanvas *gfx;
      auto goldFoot = [&]() {
        const uint16_t *fb = gfx->getFramebuffer();
        int n = 0;
        for (int y = 410; y < 434; y++)
          for (int x = 100; x < 366; x++) n += fb[y * 466 + x] == 0xF606;  // (0xF2C230)
        return n;
      };
      CHECK(goldFoot() > 20);
      // a tap on the print: on to the next place, made ready while the print was up. Its own Pokemon shows there, not
      // the last place's: the finger down as the print went kept it from loading, and the place showed anyway (Fedor,
      // 2026-11-27: "Seeing the wrong pokemon in Pic Snap. Pikachu flying, gastly at the beach and in the water")
      const int16_t dex0 = ps.dex;
      tapAt(233, 233);
      for (int i = 0; i < 60 && ps.phase != PSP_AIM; i++) runTicks(50);
      CHECK(ps.shot == 1 && ps.phase == PSP_AIM);
      CHECK(snapMonLoaded() == ps.dex);
      if (snapMonLoaded() != ps.dex) printf("  | picsnap: place %d wants #%d, #%d on show (the last place's #%d)\n", psPlace(ps), ps.dex, snapMonLoaded(), dex0);
      tapAt(380, 233);
      CHECK((ps.phase == PSP_SNAP || ps.phase == PSP_PRINT) && ps.got[1]);  // (the tap takes a while here)
      ps.shot = PS_SHOTS - 1;  // (the rest of the roll skipped: this was its last photo)
      for (int i = 0; i < 40 && ps.phase != PSP_PRINT; i++) runTicks(50);
      runTicks(PS_PRINT_MIN_S * 1000 + 100);
      CHECK(ps.phase == PSP_PRINT && goldFoot() == 0);  // the last photo's: no next one, the roll comes
      tapAt(233, 233);
      runTicks(200);
      CHECK(ps.phase == PSP_END && !psOverT);  // the roll
      runTicks(700);
      tapAt(233, 233);  // its score, over it
      runTicks(200);
      CHECK(psOverT && pet.snapHi == ps.score && ps.score == ps.pts[0] + ps.pts[1]);  // (the two photos taken)
      tapAt(233, 287);  // PLAY AGAIN!
      runTicks(300);
      CHECK(psOpen && !psOverT && ps.shot == 0 && ps.score == 0);
      hostPointer(233, 400, true);  // a swipe up quits
      for (int k = 1; k <= 8; k++) {
        hostPointer(233, 400 - k * 30, true);
        runTicks(16);
      }
      hostPointer(233, 160, false);
      runTicks(400);
      extern bool snapPicturesHeld();
      CHECK(!psOpen && !gamesMenuOpen && !snapPicturesHeld());
      hostSerialPush("GAMES");  // the menu again, on its third page; back to the second
      runTicks(300);
      CHECK(gamesMenuOpen && gameAt(150, 128) == 8);
      tapAt(34, 228);
      CHECK(gamesMenuOpen && gameAt(150, 128) == 3);
    }
    {  // Rush Defend, beside Pic Snap on the third page: its page, TAP TO PLAY, its card; READY, GO! by the button; a
       // wave comes out of the grass; the bar full, the special by its button under yours; one over the ridge with the last heart
       // ends it: the score, the record and the board's best kept with yours; PLAY AGAIN! a new game; a swipe up quits,
       // its sprites freed
      extern bool rdOpen;
      extern RdState rd;
      extern uint32_t rdOverT;
      extern Pet pet;
      extern void rdEvents(uint32_t ev);
      tapAt(432, 228);  // the right arrow: the third page
      CHECK(gamesMenuOpen && gameAt(300, 128) == 9);
      tapAt(300, 128);  // its cartridge: its page
      tapAt(233, 358);  // TAP TO PLAY
      CHECK(rdOpen && !gamesMenuOpen && introCard == 9);
      runTicks(1500);
      hostButton(true);  // READY, GO!
      runTicks(80);
      hostButton(false);
      runTicks(2500);
      CHECK(rdOpen && introCard < 0 && rd.phase == RDP_PLAY && rd.wave == 1 && rd.waveSpawned > 0);
      int out = 0;
      for (const RdFoe &e : rd.f) out += e.on;
      CHECK(out == rd.waveSpawned);
      tapAt(410, 232);  // the special's bar over the lake, still filling: nothing
      CHECK(rd.specials == 0);
      hostSerialPush("RDFULL");
      runTicks(200);
      CHECK(rd.charges == 1);  // one special kept
      tapAt(410, 232);  // full, it's the move's button: the special
      CHECK(rd.charges == 0 && rd.specials == 1);
      runTicks(1200);
      {  // one whose sprite won't load (no room for it: RDNOSPRITES) is still drawn, from its thumbnail: never unseen
         // (Fedor's XL: "a bunch of invisible pokemon I couldn't see. They got past in the end")
        hostSerialPush("RDNOSPRITES");
        rd.nextWaveT = 1e9f;
        rd.waveSpawned = rd.waveTotal;
        for (RdFoe &e : rd.f) e.on = false;
        rd.f[0] = RdFoe{};
        rd.f[0].on = true, rd.f[0].x = 160, rd.f[0].y = 250, rd.f[0].hp = 2, rd.f[0].dex = 19, rd.f[0].wave = rd.wave;
        rd.meX = 320;
        std::vector<uint8_t> with(HOST_CANVAS_SIZE * HOST_CANVAS_SIZE * 4), without(with.size());
        runTicks(100);
        hostFrameRGBA(with.data());
        rd.f[0].on = false;
        runTicks(100);
        hostFrameRGBA(without.data());
        int differ = 0;
        for (int y = 200; y < 254; y++)
          for (int x = 130; x < 190; x++) differ += memcmp(&with[(y * HOST_CANVAS_SIZE + x) * 4], &without[(y * HOST_CANVAS_SIZE + x) * 4], 3) != 0;
        CHECK(differ > 200);
        hostSerialPush("RDNOSPRITES");  // (loading again)
        runTicks(50);
        extern uint8_t rdLoadsMost;  // one sprite unpacked a frame at most: a wave's start was a stutter of three
        CHECK(rdLoadsMost == 1);
      }
      rd.hearts = 1;  // the last heart, and one at the ridge
      for (RdFoe &e : rd.f)
        if (e.on && e.koT <= 0) {
          e.y = RD_LINE_Y - 1;
          break;
        }
      if (!rdFoesOn(rd)) rdEvents(rdStep(rd, 0, 0));  // (all knocked out by the special: the end by hand)
      for (int i = 0; i < 40 && !rdOverT; i++) runTicks(100);
      if (!rdOverT) {
        rd.f[0] = RdFoe{};
        rd.f[0].on = true, rd.f[0].y = RD_LINE_Y - 1, rd.f[0].v = 30, rd.f[0].hp = 2, rd.f[0].dex = 19, rd.f[0].wave = rd.wave;
        for (int i = 0; i < 20 && !rdOverT; i++) runTicks(100);
      }
      CHECK(rdOverT && rd.phase == RDP_END && pet.rushHi >= rd.score && pet.boardRush >= rd.score);
      CHECK(pet.boardRushDex == pet.speciesId);
      runTicks(900);  // (the end takes no tap in its first 800 ms)
      tapAt(233, 287);  // PLAY AGAIN!
      runTicks(300);
      CHECK(rdOpen && !rdOverT && rd.score == 0 && rd.hearts == RD_HEARTS);
      hostPointer(233, 400, true);  // a swipe up quits
      for (int k = 1; k <= 8; k++) {
        hostPointer(233, 400 - k * 30, true);
        runTicks(16);
      }
      hostPointer(233, 160, false);
      runTicks(400);
      CHECK(!rdOpen && !gamesMenuOpen);
      hostSerialPush("GAMES");  // the menu again, on the third page; back to the second
      runTicks(300);
      CHECK(gamesMenuOpen && gameAt(300, 128) == 9);
      tapAt(34, 228);
      CHECK(gamesMenuOpen && gameAt(150, 128) == 3);
    }
    // a swipe turns the page when it starts off the cartridges (one that starts on one presses it, as every control
    // acts on the touch: Fedor's choice, 2026-11-18)
    int sy = 0;
    for (int yy = 150; yy < 300 && !sy; yy++)
      if (gameAt(130, yy) < 0 && gameAt(230, yy) < 0 && gameAt(330, yy) < 0) sy = yy;
    CHECK(sy > 0);
    hostPointer(130, sy, true);
    runTicks(50);
    hostPointer(230, sy, true);
    runTicks(50);
    hostPointer(330, sy, true);
    runTicks(50);
    hostPointer(330, sy, false);
    runTicks(300);
    CHECK(gamesMenuOpen && gameAt(150, 128) == 0);
    // each game's own page (Fedor: "When you click on a game cartridge, it will take you to its leaderboard page ...
    // When you are in the leaderboard view, you can go left and right to cycle through each game"): from Berry Drop's,
    // back is the last game's, Pic Snap's; its X goes back to the cartridges, on Pic Snap's page (the third); on from
    // Pic Snap's is Berry Drop's again
    tapAt(150, 128);  // Berry Drop's cartridge: its page
    CHECK(gamesMenuOpen && gameAt(150, 128) < 0);
    tapAt(34, 228);  // the left arrow: round to the last game's, Rush Defend's
    tapAt(233, 422);  // its X
    CHECK(gamesMenuOpen && gameAt(150, 128) == 8 && gameAt(300, 128) == 9 && gameAt(300, 300) < 0);
    tapAt(300, 128);  // Rush Defend's cartridge: its page
    tapAt(432, 228);  // the right arrow: round to Berry Drop's
    tapAt(233, 422);
    CHECK(gamesMenuOpen && gameAt(150, 128) == 0);
    // the press preview only on a hold (Fedor: "on HOLD. But not right away on touch"): a finger that slides onto a
    // cartridge shows nothing and, lifted at once, starts nothing; held still there, it shows; slid off, it goes
    extern bool pressOn;
    hostPointer(230, sy, true);
    runTicks(50);
    hostPointer(150, 128, true);
    runTicks(100);
    CHECK(!pressOn);
    hostPointer(150, 128, false);
    runTicks(300);
    CHECK(gamesMenuOpen && !pressOn);  // no game started
    hostPointer(230, sy, true);
    runTicks(50);
    hostPointer(150, 128, true);
    runTicks(700);
    CHECK(pressOn);
    hostPointer(230, sy, true);
    runTicks(100);
    CHECK(!pressOn);
    hostPointer(230, sy, false);
    runTicks(300);
    CHECK(gamesMenuOpen);
  }

  // auto-update: on unless turned off, and kept apart from the pet's save; an update found waits for the
  // home screen and a minute with nobody touching it
  CHECK(hostAutoUpdate());
  CHECK(!hostQuietForUpdate());  // the games menu is open
  gamesMenuOpen = false;
  tapAt(60, 233);                // a tap at the side of home
  CHECK(!hostQuietForUpdate());  // just touched
  lastInteract = millis() - 61000;
  CHECK(hostQuietForUpdate());
  hostSetAutoUpdate(false);
  CHECK(!hostAutoUpdate());
  hostFlushSave();
  std::vector<uint8_t> opts = readFile(saveSub + "/opts.prefs");
  CHECK(std::string(opts.begin(), opts.end()).find("aupd 00") != std::string::npos);
  hostSetAutoUpdate(true);

  // V2's home: each icon answers at its new centre on the circle round the screen's middle, and the
  // hygiene bar on the rim is painted in its status colour from its lower end (layout_v2.h)
  {
    extern int buttonAt(int16_t x, int16_t y);
    extern Pet pet;
    extern ScaledCanvas *gfx;
    // bag, games, map, moon, drop (the numbers their taps go by), where they are now: the bag in the middle at the
    // bottom (Fedor: "Gameboy > Map > Backpack > Sleep > Bath"), so the left end is the Game Boy (V2_BTN)
    static const int16_t icon[5][2] = { {232, 408}, {90, 336}, {158, 392}, {306, 392}, {374, 338} };
    for (int i = 0; i < 5; i++) CHECK(buttonAt(icon[i][0], icon[i][1]) == i);
    CHECK(buttonAt(233, 412) == 0);  // straight down from the middle: the backpack
    CHECK(buttonAt(233, 300) == -1);  // between the pet and the band: no icon
    pet.hygiene = 100;
    runTicks(300);
    const uint16_t *fb = gfx->getFramebuffer();
    CHECK(fb[329 * 466 + 429] == 0x5DCD);  // r 218 at 26 degrees: near the bar's lower end, clear of its label
    // the scene follows the Pokemon's Travel zone, and is drawn again when that changes
    pet.speciesId = 74;  // Geodude: the Cave, the same at every hour
    runTicks(300);
    CHECK(fb[4 * 466 + 233] == 0x20E5);  // the cave's top, #201c2c
    pet.speciesId = 94;  // Gengar: the Mansion
    runTicks(300);
    CHECK(fb[4 * 466 + 233] == 0x1065);  // its night sky, #140f2c
    // any medal the Pokemon is due (Final Form: Gengar is fully evolved), earned and seen now: otherwise the minute's
    // tick earns it wherever that falls, and its banner stops the walk below or takes the home's next tap. On CI's
    // Linux, whose 5 ms sleeps are exact, it fell on the ring's second hold (no ring, the tap opened the medal's page)
    // and, from 2.2.19, on the walk's last check (the medal's modal holds the world still). The Mac oversleeps
    pet.checkMedals();
    pet.endCelebration();
    // the walk (walk_v2.h): once a walk starts the world's clock runs; the food picker stops it, and the
    // world holds still until it closes
    extern void v2HostStartWalk();
    extern uint32_t v2HostWalkMs();
    extern bool v2HostWalking();
    extern uint32_t feedMenuUntil;
    pet.fullness = pet.joy = pet.energy = pet.hygiene = 100;
    pet.sleeping = false;
    v2HostStartWalk();
    runTicks(300);
    CHECK(v2HostWalking());
    uint32_t walked = v2HostWalkMs();
    runTicks(300);
    CHECK(v2HostWalkMs() > walked);
    feedMenuUntil = millis() + 5000;
    runTicks(100);
    CHECK(!v2HostWalking());
    walked = v2HostWalkMs();
    runTicks(300);
    CHECK(v2HostWalkMs() == walked);
    feedMenuUntil = 0;
    runTicks(200);
    CHECK(v2HostWalking());
    // asleep, only the home is dim (Fedor): the sleep turns the brightness down at home, not over a menu
    extern PowerCtx powerCtx(uint32_t now);
    extern bool cardOpen;
    uint8_t awake = brightnessFor(powerCtx(millis()));
    pet.sleeping = true;
    runTicks(100);
    CHECK(brightnessFor(powerCtx(millis())) < awake);
    cardOpen = true;
    runTicks(100);
    CHECK(brightnessFor(powerCtx(millis())) == awake);
    cardOpen = false;
    runTicks(100);
    CHECK(brightnessFor(powerCtx(millis())) < awake);
    pet.sleeping = false;
    runTicks(100);
    // the games' X clicks, as every X does (Fedor)
    audioSetEnabled(true);
    musicSetEnabled(false);  // (V2: the menu's music would sound too)
    std::vector<int16_t> drain(HOST_AUDIO_RATE * 10);
    hostAudioRender(drain.data(), (int)drain.size());  // what's queued so far, out of the way
    gamesMenuOpen = true;
    runTicks(200);
    hostAudioRender(drain.data(), (int)drain.size());
    hostPointer(233, 422, true);
    runTicks(100);
    hostPointer(233, 422, false);
    runTicks(200);
    CHECK(!gamesMenuOpen);
    CHECK(anySound(HOST_AUDIO_RATE / 10));
    musicSetEnabled(true);
    // no swipes on home (Fedor: "Making the hold menu the main navigation there"): a quick swipe each way
    // opens nothing; the ring opens the pages, where a swipe still turns them
    extern bool galleryOpen, clockOpen, v2RadialOpen;
    extern int galleryPage;
    auto swipe = [](int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
      for (int i = 0; i <= 6; i++) {
        hostPointer(x0 + (x1 - x0) * i / 6, y0 + (y1 - y0) * i / 6, true);
        runTicks(30);
      }
      hostPointer(x1, y1, false);
      runTicks(300);
    };
    static const int16_t sw[4][4] = { {110, 230, 360, 230}, {360, 230, 110, 230}, {233, 150, 233, 290}, {233, 290, 233, 150} };
    for (auto &s : sw) {
      swipe(s[0], s[1], s[2], s[3]);
      CHECK(!galleryOpen && !cardOpen && !clockOpen && !v2RadialOpen);
    }
    hostPointer(233, 240, true);  // a hold on the Pokemon, let go in the ring's middle: it stays for a tap
    runTicks(700);
    hostPointer(233, 240, false);
    runTicks(200);
    CHECK(v2RadialOpen);
    tapAt(88, 206);  // the Pokedex, on the left (up left, where the ring is in five)
    CHECK(galleryOpen && !v2RadialOpen && galleryPage == 0);
    {  // the ring in five (not the Knomi): its speaker, down left, opens the Sound page (sound_v2.h); its X closes it
      extern bool soundOpen;
      galleryOpen = false;
      runTicks(300);
      hostPointer(233, 240, true);
      runTicks(700);
      hostPointer(233, 240, false);
      runTicks(200);
      CHECK(v2RadialOpen);
      extern ZoneScreen zoneScreen;
      tapAt(100, 335);  // the speaker's section, over the home's first icon (the map): only the ring takes it (Fedor:
                        // "clicking sound clicks on the map icon behind it")
      CHECK(clockOpen && soundOpen && !v2RadialOpen && zoneScreen == ZS_NONE);
      tapAt(233, 422);
      CHECK(!clockOpen);
      runTicks(300);
      hostPointer(233, 240, true);  // ...and the Pokedex again, for what follows
      runTicks(700);
      hostPointer(233, 240, false);
      runTicks(200);
      tapAt(88, 206);
      CHECK(galleryOpen && galleryPage == 0);
    }
    swipe(360, 230, 110, 230);  // right to left: the next page
    CHECK(galleryOpen && galleryPage == 1);
    galleryOpen = false;
    runTicks(200);
    // a Wild Encounter from Knomi Island goes back to the island, as a zone's Search goes back to the zone
    // (Fedor: "When hitting run, you should go back to the zone you were in right before you battled. Not back
    // to home screen"); the button's battle still ends at home
    {
      extern bool battleOpen, bRunFailed;
      extern ZoneScreen zoneScreen;
      extern uint8_t zoneCur;
      extern void closeBattle(), zoneSearch();
      hostSerialPush("ZONES");
      runTicks(300);
      CHECK(zoneScreen == ZS_PICK);
      tapAt(233, 230);  // the tall grass in the middle: Wild Encounter
      CHECK(battleOpen && zoneScreen == ZS_NONE);
      runTicks(4500);   // its intro, and a new move's if there is one
      tapAt(233, 412);  // RUN
      if (battleOpen && bRunFailed) closeBattle();  // (one run in 20 fails: closed as it would have)
      runTicks(1500);
      CHECK(!battleOpen && zoneScreen == ZS_PICK);
      zoneCur = 1;  // a zone's Search: back to the zone
      zoneScreen = ZS_ZONE;
      zoneSearch();
      CHECK(battleOpen && zoneScreen == ZS_NONE);
      closeBattle();
      CHECK(zoneScreen == ZS_ZONE);
      // ...but one yours faints in ends at home, where it can sleep or eat a candy (Fedor: "When a charecter faints in
      // a battle, instead of going to a areas pokedex it should take you all the way back home"), from a zone or the
      // island alike
      for (int from = 0; from < 2; from++) {
        pet.energy = 100;  // (a faint tires it: rested, so the next one isn't "too tired")
        if (from == 0) {
          zoneScreen = ZS_ZONE;
          zoneSearch();
        } else {
          zoneScreen = ZS_NONE;
          hostSerialPush("ZONES");
          runTicks(300);
          tapAt(233, 230);  // Wild Encounter
        }
        CHECK(battleOpen);
        runTicks(4500);
        hostSerialPush("BTLLOSE");
        runTicks(5000);  // its fainted line, then the battle closes by itself
        CHECK(!battleOpen && zoneScreen == ZS_NONE);
      }
      zoneScreen = ZS_NONE;
      hostSerialPush("BATTLE");  // the button's (Space on a keyboard): home
      runTicks(300);
      CHECK(battleOpen);
      closeBattle();
      CHECK(zoneScreen == ZS_NONE);
      runTicks(200);
      // the catch on a computer (Fedor: "you should be able to use space, or up arrow to throw the ball"): the up
      // arrow throws a Poke Ball; one held from before the catch doesn't; Space (the Knomi's button) does
      extern uint32_t bBallT;
      hostSerialPush("WILD 129");
      runTicks(300);
      CHECK(battleOpen);
      hostSerialPush("BTLWIN");
      runTicks(4300);  // its end, then the catch, waiting for a throw
      uint32_t t0 = bBallT;
      hostArrowKeys(true, false);
      runTicks(100);
      hostArrowKeys(false, false);
      runTicks(100);
      CHECK(bBallT != t0);
      closeBattle();
      runTicks(200);
      hostSerialPush("WILD 129");
      runTicks(300);
      hostSerialPush("BTLWIN");
      hostArrowKeys(true, false);  // held all through its end
      runTicks(4300);
      t0 = bBallT;
      runTicks(300);
      CHECK(bBallT == t0);
      hostArrowKeys(false, false);
      hostButton(true);  // Space
      runTicks(100);
      hostButton(false);
      runTicks(200);
      CHECK(battleOpen && bBallT != t0);
      closeBattle();
      runTicks(200);
      // a ball is chosen, then THROW throws it (Fedor: "clicking one selects it and there is a throw button to throw
      // it"): with an Ultra Ball held, a tap on it chooses it and throws nothing; THROW names it; the right arrow
      // chooses too; with the Poke Ball alone, a tap on it throws
      extern bool pressTargetAt(int16_t x, int16_t y, PressTarget &t);
      PressTarget pt;
      pet.ultraBalls = 1;
      hostSerialPush("WILD 129");
      runTicks(300);
      hostSerialPush("BTLWIN");
      runTicks(4300);
      t0 = bBallT;
      CHECK(pressTargetAt(233, 319, pt) && !strcmp(pt.label, "THROW POKE BALL"));
      tapAt(130, 405);  // the Ultra Ball, left of the Poke Ball
      CHECK(bBallT == t0 && pressTargetAt(233, 319, pt) && !strcmp(pt.label, "THROW ULTRA BALL"));
      hostTiltKeys(false, true);  // the right arrow: the Poke Ball again
      runTicks(100);
      hostTiltKeys(false, false);
      runTicks(100);
      CHECK(bBallT == t0 && pressTargetAt(233, 319, pt) && !strcmp(pt.label, "THROW POKE BALL"));
      tapAt(233, 319);  // THROW
      CHECK(bBallT != t0);
      closeBattle();
      pet.ultraBalls = 0;
      runTicks(200);
      hostSerialPush("WILD 129");
      runTicks(300);
      hostSerialPush("BTLWIN");
      runTicks(4300);
      t0 = bBallT;
      tapAt(233, 405);  // the Poke Ball alone: thrown
      CHECK(bBallT != t0);
      closeBattle();
      runTicks(200);
      {  // a fight neither can win (Fedor 2026-12-15, his Gastly against a wild Kangaskhan: "This battle can never be won
         // or lost"): a round of "No effect!" both ways, then the wild one runs off and the battle closes by itself
        extern BtlFighter bMe, bFoe;
        extern BtlMoves bMeMoves, bFoeMoves;
        extern void battleMoveRect(uint8_t i, int &x0, int &x1);
        uint8_t energy = pet.energy;
        pet.energy = 100;  // (not too tired, after the fights above)
        hostSerialPush("WILD 129");  // (a sprite the tests have; the two made Gastly and Kangaskhan below)
        runTicks(300);
        CHECK(battleOpen);
        runTicks(4200);  // its intro (and a move learned, said)
        if (!battleOpen) printf("  (the stalemate fight: closed before a move, energy %u)\n", (unsigned)pet.energy);
        if (battleOpen) {
          int16_t was = bMe.dex;
          bMe.dex = 92, bFoe.dex = 115;
          bMeMoves = btlMovesFor(92, 32, 115), bFoeMoves = btlMovesFor(115, 32, 92);
          int x0, x1;
          battleMoveRect(0, x0, x1);
          tapAt((x0 + x1) / 2, 365);
          runTicks(3000);
          CHECK(battleOpen);  // (the round: both moves and their "No effect!")
          runTicks(6000);
          CHECK(!battleOpen);
          bMe.dex = was;
          if (battleOpen) closeBattle();
        }
        pet.energy = energy;
        runTicks(200);
      }
      // the Sound page (Fedor: "One slider for music, and one for other sounds. Along with a mute button that turns both
      // off quickly"): its sliders and Mute (the ring's speaker opens it: tested with the ring, above)
      {
        extern bool clockOpen, soundOpen;
        bool snd = audioEnabled(), mus = musicEnabled();
        clockOpen = soundOpen = true;
        runTicks(300);
        tapAt(212, 202);  // the Effects slider's 0: off
        CHECK(!audioEnabled());
        tapAt(308, 202);  // ...its 2: on, at 2
        CHECK(audioEnabled() && soundVolume() == 2);
        tapAt(260, 142);  // the Music slider's 1
        CHECK(musicEnabled() && musicVolume() == 1);
        tapAt(233, 289);  // Mute: both off
        CHECK(!audioEnabled() && !musicEnabled());
        tapAt(233, 289);  // Unmute: both back, each at its level
        CHECK(audioEnabled() && musicEnabled() && soundVolume() == 2 && musicVolume() == 1);
        tapAt(233, 422);  // its X
        CHECK(!clockOpen);
        soundSetVolume(3);
        musicSetVolume(3);
        audioSetEnabled(snd);
        musicSetEnabled(mus);
        runTicks(200);
      }
      // Settings, tidied, and About (Fedor: "an about page with my logo on it ... a way to get to the repo but also my
      // youtube channel"): the Sound and Language rows; the next page is About; its links open in the browser, and
      // with nothing to open them the link's QR code shows (as on the Knomi), a tap puts it away; the X closes
      {
        extern bool clockOpen;
        extern uint8_t clockPage;
        extern void applyLangFont();
        static std::string opened;
        clockOpen = true;
        clockPage = 0;
        runTicks(300);
        Lang was = gLang;
        tapAt(290, 238);  // the Language row's button, the only row (the sound has its own page): the next language
        CHECK(gLang == (Lang)((was + 1) % LANG_COUNT));
        setLang(was);
        applyLangFont();
        tapAt(436, 228);  // the side button: Save Code (no server in a test: "Not in this copy", no buttons)
        CHECK(clockOpen && clockPage == 1);  // (V2_CLOUD_PAGE on a computer)
        CHECK(!pressTargetAt(233, 254, pt));
        tapAt(436, 228);  // ...and About
        CHECK(clockOpen && clockPage == 2);  // (V2_ABOUT_PAGE)
        hostSetOpenUrl([](const char *u) { opened = u; });
        tapAt(164, 340);  // GITHUB
        CHECK(opened == "https://github.com/FedorSosnin/Catch151");
        tapAt(302, 340);  // YOUTUBE
        CHECK(opened == "https://youtube.com/3dprintsos");
        hostSetOpenUrl(nullptr);
        CHECK(pressTargetAt(164, 340, pt) && !strcmp(pt.label, "GITHUB"));
        tapAt(164, 340);  // nothing to open it with: its code, and the page under it takes no presses
        CHECK(!pressTargetAt(164, 340, pt));
        tapAt(233, 200);  // put away
        CHECK(pressTargetAt(164, 340, pt));
        tapAt(233, 422);  // the X
        CHECK(!clockOpen);
        runTicks(200);
      }
      {  // a menu's page turning slides (Fedor: "make the left and right arrows through the menus 'slide' the menu
         // screens over"): the card's Training page, the side button: for a moment neither page, the page line already
         // the new one's; then the Progress page, still; a swipe back slides too (slide_v2.h)
        extern bool cardOpen, cardAch;
        extern uint8_t cardPage;
        extern ScaledCanvas *gfx;
        const uint16_t *fb = gfx->getFramebuffer();
        auto grab = [&]() { return std::vector<uint16_t>(fb, fb + 466 * 466); };
        auto rows = [](const std::vector<uint16_t> &a, const std::vector<uint16_t> &b, int y0, int y1) {
          return std::equal(a.begin() + y0 * 466, a.begin() + y1 * 466, b.begin() + y0 * 466);
        };
        // every frame for ms after a turn, so the slide shows in one of them however slow the machine (on Linux CI a
        // frame taken at a fixed 120 ms had already landed)
        auto watch = [&](int ms) {
          std::vector<std::vector<uint16_t>> seen;
          for (int i = 0; i < ms / 5; i++) {
            hostTick();
            usleep(5000);
            seen.push_back(grab());
          }
          return seen;
        };
        auto between = [&](const std::vector<std::vector<uint16_t>> &seen, const std::vector<uint16_t> &a,
                           const std::vector<uint16_t> &b) {
          for (auto &f : seen)
            if (!rows(f, a, 0, 377) && !rows(f, b, 0, 377)) return true;
          return false;
        };
        extern int8_t achDetail, achGroup;
        cardOpen = true;
        cardAch = false;
        cardPage = 2;
        achDetail = achGroup = -1;  // (no medal's card left from before: its swipes would step through its group)
        runTicks(400);
        std::vector<uint16_t> from = grab();
        hostPointer(436, 228, true);  // the side button (tapAt() would wait past the slide)
        runTicks(150);
        hostPointer(436, 228, false);
        auto seen = watch(800);
        std::vector<uint16_t> to = seen.back();
        CHECK(cardPage == 3);
        CHECK(between(seen, from, to));  // on the way: neither page
        bool lineFirst = false;  // "Page 4 of 7" while the page is still on its way
        for (auto &f : seen) lineFirst |= rows(f, to, 377, 466) && !rows(f, to, 0, 377);
        CHECK(lineFirst && !rows(from, to, 377, 466));
        runTicks(300);
        CHECK(grab() == to);  // landed, and still
        for (int i = 0; i <= 6; i++) {  // a swipe right: back
          hostPointer(100 + 280 * i / 6, 300, true);
          runTicks(30);
        }
        hostPointer(380, 300, false);
        seen = watch(800);
        CHECK(cardPage == 2);
        CHECK(between(seen, to, from));
        CHECK(rows(seen.back(), from, 0, 466));  // the Training page again, as it was
        cardOpen = false;
        cardPage = 0;
        runTicks(200);
      }
      {  // yours from behind in a battle, facing the foe (Fedor: "like in pokemon blue"): Charizard's pack has its
         // back views, standing, attacking and hurt (sdmon.h; tools/pack_pmd.py)
        PmdMon m;
        CHECK(m.load(6) && m.has(PMD_IDLEUR) && m.has(PMD_ATTACKUR) && m.has(PMD_HURTUR) && m.has(PMD_WALKDL));
      }
      // no swipe out of a battle (Fedor: "you can swipe out of a battle. Which means you can cancel out a run")
      hostSerialPush("WILD 129");
      runTicks(300);
      CHECK(battleOpen);
      swipe(233, 400, 233, 200);  // up from the lower half: it quits a game, and it did a battle
      CHECK(battleOpen);
      closeBattle();
      runTicks(200);
    }
  }
  // V2's game backgrounds, by day, as their mockups have them (games_px.py) where the game stands things
  {
    extern void v2HostBackdrop(int which, int tod);
    extern ScaledCanvas *gfx;
    const uint16_t *fb = gfx->getFramebuffer();
    v2HostBackdrop(0, 0);
    CHECK(fb[200 * 466 + 20] == 0xA388);   // Berry Drop: the left trunk's lit edge, #a07040
    v2HostBackdrop(1, 0);
    CHECK(fb[340 * 466 + 100] == 0x7DE9);  // Rock Hopper: the track's lit grass on the game's ground line, #79bd4f
    v2HostBackdrop(2, 0);
    CHECK(fb[60 * 466 + 100] == 0x2BD9);   // PikaSurf: the deep water, #2f78c8
    v2HostBackdrop(3, 0);
    CHECK(fb[300 * 466 + 66] == 0xFFFF);   // Volley: the side line on the court's left wall
    v2HostBackdrop(4, 0);
    CHECK(fb[200 * 466 + 233] == 0x8E5E);  // Who's That?: the burst's light middle, #8cc8f4
    v2HostBackdrop(6, 0);
    CHECK(fb[182 * 466 + 330] == 0x8651);  // a wild battle: the foe's base under its feet, #86c98a
    runTicks(100);
  }

  {  // V2's music follows the screen (music_v2.h): the home's, Knomi Island's, a wild battle's (the zone its Pokemon
     // lives in: Magikarp's is the Beach), a legend's, the victory jingle, a track the console forces. It sounds, and
     // the Music switch silences it
    extern bool battleOpen;
    extern ZoneScreen zoneScreen;
    extern void closeBattle();
    extern Pet pet;
    hostSerialPush("AWAKE");
    hostSerialPush("HOLIDAY 0");  // (out of the holidays, whatever the date the test runs on)
    lastInteract = millis();
    runTicks(200);
    CHECK(hostMusicWanted() == MUS_HOME || hostMusicWanted() == MUS_NIGHT);
    // the holidays (holiday_v2.h): the home's carol instead, a hat on the Pokemon (its red), the snow (white specks)
    extern ScaledCanvas *gfx;
    auto holidayPx = [](uint16_t col) {
      const uint16_t *fb = gfx->getFramebuffer();
      int n = 0;
      for (int i = 0; i < 466 * 466; i++) n += fb[i] == col;
      return n;
    };
    const uint16_t hatRed = (0xe0 >> 3) << 11 | (0x38 >> 2) << 5 | 0x3c >> 3;  // the hat's red, #e0383c
    CHECK(holidayPx(hatRed) == 0);
    hostSerialPush("HOLIDAY 1");
    runTicks(200);  // (a frame drawn since, whatever the timing)
    CHECK(hostMusicWanted() == MUS_HOLIDAY || hostMusicWanted() == MUS_HOLIDAY_NIGHT);
    CHECK(holidayPx(hatRed) > 40);
    hostSerialPush("HOLIDAY 0");
    runTicks(200);
    CHECK(hostMusicWanted() == MUS_HOME || hostMusicWanted() == MUS_NIGHT);
    CHECK(holidayPx(hatRed) == 0);
    // the Holidays switch (Settings, the apps' menu, the web page's button): off, no holidays by the date either; on
    // by default, and kept
    CHECK(hostHolidays());
    hostSetHolidays(false);
    hostSerialPush("HOLIDAY AUTO");
    runTicks(200);
    CHECK(!hostHolidays());
    CHECK(hostMusicWanted() == MUS_HOME || hostMusicWanted() == MUS_NIGHT);
    CHECK(holidayPx(hatRed) == 0);
    hostSetHolidays(true);
    hostSerialPush("HOLIDAY 0");
    runTicks(50);
    hostSerialPush("ZONES");
    runTicks(200);
    CHECK(hostMusicWanted() == MUS_TRAVEL);
    {  // in a zone, the zone's own (Fedor: "each travel biome needs its own track too")
      extern uint8_t zoneCur;
      zoneCur = 1;
      zoneScreen = ZS_ZONE;
      runTicks(100);
      CHECK(hostMusicWanted() == MUS_ZONE_BEACH);
    }
    zoneScreen = ZS_NONE;
    extern bool bFoeShiny;
    hostSerialPush("WILD 129");
    runTicks(300);
    bFoeShiny = false;  // (one wild one in 100 is shiny)
    runTicks(100);
    CHECK(battleOpen && hostMusicWanted() == MUS_BEACH);
    bFoeShiny = true;  // a shiny one: the legend's music (Fedor: the same as for a legendary)
    runTicks(100);
    CHECK(battleOpen && hostMusicWanted() == MUS_LEGEND);
    bFoeShiny = false;
    runTicks(100);
    hostSerialPush("BTLWIN");
    runTicks(300);
    CHECK(hostMusicWanted() == MUS_VICTORY);
    closeBattle();
    runTicks(200);
    hostSerialPush("WILD 150");
    runTicks(300);
    CHECK(battleOpen && hostMusicWanted() == MUS_LEGEND);
    closeBattle();
    hostSerialPush("MUSIC 17");
    runTicks(100);
    CHECK(hostMusicWanted() == 17);
    audioSetEnabled(true);
    audioSetSleeping(false);
    musicSetEnabled(false);
    std::vector<int16_t> pcm(HOST_AUDIO_RATE * 10);
    hostAudioRender(pcm.data(), (int)pcm.size());  // the effects queued so far, out of the way
    CHECK(!anySound(HOST_AUDIO_RATE / 10));
    hostSerialPush("MUSIC 2");  // the home's
    runTicks(100);
    musicSetEnabled(true);
    CHECK(hostMusicEnabled());
    CHECK(anySound(HOST_AUDIO_RATE / 2));
    hostSetMusicEnabled(false);  // the Mac's Music item: the game's own switch
    CHECK(!musicEnabled());
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 4);  // (a quick fade)
    CHECK(!anySound(HOST_AUDIO_RATE / 10));
    musicSetEnabled(true);
    CHECK(anySound(HOST_AUDIO_RATE / 2));  // back where it was
    hostMusicHidden(true);  // a hidden window: it fades out
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE * 2);
    CHECK(!anySound(HOST_AUDIO_RATE / 10));
    hostMusicHidden(false);
    // the levels: SOUND's is the effects', the music's its own, apart; setting one switches it on
    auto rms = [&](int n) {
      hostAudioRender(pcm.data(), n);
      double e = 0;
      for (int i = 0; i < n; i++) e += (double)pcm[i] * pcm[i];
      return sqrt(e / n);
    };
    auto tapPeak = [&]() {
      sfxPlay(SFX_TAP);
      hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 5);
      int pk = 0;
      for (int i = 0; i < HOST_AUDIO_RATE / 5; i++) pk = std::max(pk, abs((int)pcm[i]));
      return pk;
    };
    CHECK(soundVolume() == 3 && musicVolume() == 3);  // High: how they always played
    musicSetEnabled(false);
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 4);
    CHECK(tapPeak() == 5000);
    soundSetVolume(1);
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 10);  // (it eases over a few ms)
    int low = tapPeak();
    CHECK(low > 1300 && low < 1700);  // Low: 0.3
    soundSetVolume(3);
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 10);
    audioSetEnabled(false);
    soundSetVolume(2);  // a level switches SOUND back on
    CHECK(audioEnabled() && hostSoundEnabled() && soundVolume() == 2);
    soundSetVolume(3);
    musicSetVolume(3);  // ...and the music
    CHECK(musicEnabled() && hostMusicVolume() == 3);
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 2);
    double high = rms(HOST_AUDIO_RATE);
    hostSetMusicVolume(1);  // the Mac's Music menu
    CHECK(musicVolume() == 1);
    hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 10);
    double quiet = rms(HOST_AUDIO_RATE);
    CHECK(high > 0 && quiet < high * 0.5 && quiet > high * 0.1);
    musicSetVolume(3);
    {  // Sound and Music apart (Fedor: "For sound, I want the two options to be split. the music and all other
       // sounds"): SOUND's level and its switch leave the music as it plays (2.1.3 had it at 0.3 at Low, silent off)
      hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 10);
      double full = rms(HOST_AUDIO_RATE);
      soundSetVolume(1);
      hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 10);
      double lowSnd = rms(HOST_AUDIO_RATE);
      audioSetEnabled(false);
      hostAudioRender(pcm.data(), HOST_AUDIO_RATE / 4);
      double offSnd = rms(HOST_AUDIO_RATE);
      CHECK(full > 0 && lowSnd > full * 0.6 && lowSnd < full * 1.6 && offSnd > full * 0.6 && offSnd < full * 1.6);
      audioSetEnabled(true);
      soundSetVolume(3);
    }
    {  // a Pokemon's cry (cry.h): its own, the same every time, short; it sounds with the effects, and not with SOUND
       // off
      Cry a, b;
      auto same = [](const Cry &x, const Cry &y) {
        if (x.n != y.n) return false;
        for (int i = 0; i < x.n; i++) {
          const CryNote &p = x.note[i], &q = y.note[i];
          if (p.frames != q.frames || p.f0 != q.f0 || p.sweep != q.sweep || p.trill != q.trill || p.v0 != q.v0 ||
              p.vstep != q.vstep || p.vevery != q.vevery || p.duty != q.duty || p.harm != q.harm || p.hv != q.hv ||
              p.n0 != q.n0 || p.nevery != q.nevery || p.nhz != q.nhz || p.nshort != q.nshort)
            return false;
        }
        return true;
      };
      cryBuild(a, 25, VOICE_PET);
      cryBuild(b, 25, VOICE_PET);
      CHECK(same(a, b));  // the same cry each time
      cryBuild(b, 26, VOICE_PET);
      CHECK(!same(a, b));  // Raichu's isn't Pikachu's
      CHECK(cryPitch(25) > cryPitch(26) && cryPitch(143) < 0);  // Pikachu higher than Raichu; Snorlax low
      for (int16_t d = 1; d <= DEX_COUNT; d++)
        for (uint8_t m : { VOICE_PET, VOICE_WIN }) {
          cryBuild(a, d, m);
          int ms = 0;
          for (int i = 0; i < a.n; i++) ms += a.note[i].frames * 1000 / CRY_FPS;
          CHECK(a.n >= 2 && ms > 200 && ms < 1600);  // two notes or more, under a second and a half or so
        }
      {  // the Catch 151 Dex page plays what the game plays: tools/voices.json is up to date (make -C host voices)
        std::vector<uint8_t> f = readFile(std::string(getcwd(nullptr, 0)) + "/../tools/voices.json");
        CHECK(std::string(f.begin(), f.end()) == cryVoicesJson());
      }
      musicSetEnabled(false);
      hostAudioRender(pcm.data(), HOST_AUDIO_RATE * 2);
      CHECK(!anySound(HOST_AUDIO_RATE / 10));
      voiceSay(25, VOICE_PET);
      CHECK(anySound(HOST_AUDIO_RATE));
      hostAudioRender(pcm.data(), HOST_AUDIO_RATE);
      audioSetEnabled(false);
      voiceSay(25, VOICE_PET);
      CHECK(!anySound(HOST_AUDIO_RATE));
      audioSetEnabled(true);
      musicSetEnabled(true);
    }
    hostSerialPush("MUSIC");
    runTicks(100);
    CHECK(hostMusicWanted() != 17);
  }

  CHECK(gCardStillChecked > 50 && gCardStillWrong == 0);  // (the cards kept: the same pictures)
  printf("  (how-to cards kept: %u frames checked, %u different)\n", (unsigned)gCardStillChecked, (unsigned)gCardStillWrong);
  gCardStillOn = gCardStillCheck = false;

  hostSerialPush("WIPE");
  runTicks(50);
  CHECK(hostRestartRequested());

  unlink((res + "/mons").c_str());
  unlink((res + "/fonts").c_str());
  rmdir(res.c_str());
  removeDir(saveSub);
  rmdir((save + "/a").c_str());
  rmdir(save.c_str());
}

// the keyboard zooms (Fedor: "Just the zoom one"): a tap on a letter zooms in round it and types nothing; zoomed, a
// tap types the letter under it and it stays zoomed (Fedor: "doesnt zoom out until you hit a blue up arrow", now a down one), a
// tap off the keys does nothing, and that arrow where the X was zooms out; the X closes
// what goes to the relay, caught (the gamer tag's checks): the scores and fish sent, and the tag the last one had
static int gTestScoresSent = 0, gTestScoresKeyed = 0;  // (and how many with the device's key, buddy.h)
static char gTestScoreTag[13];
static void testRelayCapture(const uint8_t *d, int n) {
  const BuddyMsg *m = (const BuddyMsg *)d;
  if (n != (int)sizeof(BuddyMsg) || (m->type != BM_SCORE && m->type != BM_FISH)) return;
  uint8_t key[BUDDY_KEY_LEN];
  buddyNetKey(key);
  gTestScoresSent++;
  gTestScoresKeyed += !memcmp(m->reg, key, BUDDY_KEY_LEN) && !buddyKeyBlank(key);
  memcpy(gTestScoreTag, m->nick, 12);
  gTestScoreTag[12] = 0;
}
static void testKeyboard() {
  extern bool kbOpen;
  extern char nameBuf[12];
  extern uint8_t nameLen;
  extern int16_t v2KbZoomX;
  auto tapAt = [](int16_t x, int16_t y) {
    hostPointer(x, y, true);
    runTicks(150);
    hostPointer(x, y, false);
    runTicks(300);
  };
  hostPointerFinger(true);  // a finger's taps, as on the Knomi (only the test turns them on): the zoom
  hostSerialPush("KEYBOARD");
  runTicks(300);
  CHECK(kbOpen && v2KbZoomX < 0);
  int n0 = nameLen;
  tapAt(133, 146);  // E, on the whole keyboard: zooms in
  CHECK(kbOpen && v2KbZoomX >= 0 && nameLen == n0);
  tapAt(233, 150);  // the zoomed E, in the middle: typed, still zoomed
  CHECK(v2KbZoomX >= 0 && nameLen == n0 + 1 && (nameBuf[n0] == 'E' || nameBuf[n0] == 'e'));
  tapAt(233, 150);  // again
  CHECK(v2KbZoomX >= 0 && nameLen == n0 + 2 && nameBuf[n0 + 1] == 'e');
  tapAt(233, 60);  // off the keys: nothing
  CHECK(v2KbZoomX >= 0 && nameLen == n0 + 2);
  tapAt(233, 422);  // the down arrow: the whole keyboard
  CHECK(v2KbZoomX < 0 && nameLen == n0 + 2 && kbOpen);
  tapAt(413, 146);  // P, at the right end: zooms in (no further than the keyboard's end)
  CHECK(v2KbZoomX > 0 && nameLen == n0 + 2);
  tapAt(233, 422);
  CHECK(v2KbZoomX < 0);
  tapAt(397, 262);  // backspace acts at once, unzoomed
  CHECK(v2KbZoomX < 0 && nameLen == n0 + 1);
  tapAt(233, 422);  // the X: out without renaming
  CHECK(!kbOpen);

  // the gamer tag (gamertag.h): asked for once, over the card of the first game chosen, while the player has none of
  // their own (Fedor, 2026-11-27: "Before anyone plays a mini game they chose, only for the first time, the playing as
  // window should come up and ask to make a name first, before playing"; "Now there is no need for windows to come up
  // later"; "If a player has just updated and they HAVENT set a name, this window should come up for them as well"); a
  // game's end never asks. No score goes to the relay without one; typed on the same keyboard, four at most, the bests
  // sent with it once it's picked; a rude one isn't kept; the Games menu's label opens it again, and back to the menu
  // after. (No tag at all is a save from before 2.2.19 only for a moment: Pet::begin() gives one. Then the given one)
  extern Pet pet;
  extern bool gamesMenuOpen, gameOpen, gTagKbOverGame;
  extern void gameEndToMenu(int g);
  pet.gamerTag[0] = 0;
  pet.tagAsked = true;  // (asked already: this part is the label's; the first game's ask is further down)
  pet.tagGiven = false;
  uint32_t board[7];
  memcpy(board, pet.boardHi, sizeof(board));
  memset(pet.boardHi, 0, sizeof(pet.boardHi));
  const uint32_t boardMatch0 = pet.boardMatch;  // (BerryMatch's and Pic Snap's bests count too: an earlier roll here
  const uint16_t boardSnap0 = pet.boardSnap;    // left one, so none until this part is done)
  pet.boardMatch = pet.boardSnap = 0;
  pet.gameHi = 40;  // an all-time record from before the leaderboard started over doesn't count
  gameEndToMenu(0);  // no score on the board yet: just the menu
  CHECK(gamesMenuOpen && !kbOpen);
  pet.boardHi[0] = 12;
  extern void scoreReport(uint8_t g);
  hostRelayConnected(testRelayCapture);  // (what goes to the relay, caught)
  runTicks(100);
  gTestScoresSent = gTestScoresKeyed = 0;
  scoreReport(0);
  runTicks(600);  // (and each kind of fish's, a few a second)
  CHECK(gTestScoresSent == 0);  // no tag: nothing goes
  gamesMenuOpen = false;
  gameEndToMenu(0);  // a scored game's end, with no tag: still just the menu (it's asked before a game, not after)
  CHECK(gamesMenuOpen && !kbOpen);
  gameEndToMenu(1);  // (Who's That?'s too)
  CHECK(gamesMenuOpen && !kbOpen);
  extern void v2GamesToCarts();
  v2GamesToCarts();
  tapAt(233, 72);  // the label on the Game Boy: its keyboard
  CHECK(kbOpen && !gamesMenuOpen);
  runTicks(200);
  tapAt(253, 146);  // Y: zooms in
  tapAt(233, 150);  // types it
  tapAt(233, 150);
  tapAt(233, 150);
  tapAt(233, 150);
  tapAt(233, 150);  // a fifth: four at most
  tapAt(233, 422);  // the down arrow
  tapAt(375, 320);  // OK
  CHECK(!kbOpen && gamesMenuOpen && !strcmp(pet.gamerTag, "YYYY"));
  CHECK(gTestScoresSent > 0 && !strcmp(gTestScoreTag, "YYYY"));  // the bests, with it
  CHECK(gTestScoresKeyed == gTestScoresSent);  // each with this device's key
  gamesMenuOpen = false;
  gameEndToMenu(0);  // a tag now: not asked
  CHECK(gamesMenuOpen && !kbOpen);
  // the tag a player was given (Fedor: "give each player random 4 player name until they change it"): the scores go
  // with it. The first game chosen: its card, with the tag's keyboard over it; OK keeps it as the player's own, and the
  // card plays. Not asked again, nor at a game's end
  gamerTagStarter(12345, pet.gamerTag);
  pet.tagGiven = true;
  pet.tagAsked = false;
  char given[GAMER_TAG_LEN + 1];
  strcpy(given, pet.gamerTag);
  gTestScoresSent = gTestScoresKeyed = 0;
  scoreReport(0);
  CHECK(gTestScoresSent == 1 && !strcmp(gTestScoreTag, given));
  auto chooseBerryDrop = [&]() {  // the Games menu, Berry Drop's cartridge, TAP TO PLAY
    gamesMenuOpen = false;
    hostSerialPush("GAMES");
    runTicks(300);
    tapAt(150, 128);
    tapAt(233, 358);
    runTicks(500);
  };
  auto leaveGame = [&]() {
    gameOpen = false;
    introCard = -1;
  };
  chooseBerryDrop();
  CHECK(gameOpen && introCard == 0 && kbOpen && gTagKbOverGame && pet.tagAsked);
  runTicks(200);
  tapAt(375, 320);  // OK: the given one, the player's own now; back to the card
  CHECK(gameOpen && introCard == 0 && !kbOpen && !gTagKbOverGame && !pet.tagGiven && !strcmp(pet.gamerTag, given));
  tapAt(233, 335);  // Ready, GO!
  runTicks(500);
  CHECK(gameOpen && introCard == -1);
  leaveGame();
  chooseBerryDrop();  // the next game: straight to its card
  CHECK(gameOpen && introCard == 0 && !kbOpen);
  leaveGame();
  // a player who updated without ever picking one (asked after games until 2.2.20, so their save has it unasked):
  // asked once, the first game they choose; its X keeps the given one, and it's not asked again
  gamerTagStarter(777, pet.gamerTag);
  pet.tagGiven = true;
  pet.tagAsked = false;
  strcpy(given, pet.gamerTag);
  gamesMenuOpen = false;
  gameEndToMenu(0);  // a game's end: not asked
  CHECK(gamesMenuOpen && !kbOpen);
  chooseBerryDrop();
  CHECK(gameOpen && introCard == 0 && kbOpen && gTagKbOverGame);
  runTicks(200);
  tapAt(233, 422);  // its X
  CHECK(gameOpen && introCard == 0 && !kbOpen && pet.tagGiven && !strcmp(pet.gamerTag, given));
  leaveGame();
  chooseBerryDrop();
  CHECK(gameOpen && introCard == 0 && !kbOpen);
  leaveGame();
  // Space over the first ask (on a computer, pressed as READY, GO!): no tag starts with a space, so nothing is typed
  // and the given tag stays; Enter keeps it. (It wiped the given one, and OK then said PICK ANOTHER: 2.2.21, 2.2.22)
  gamerTagStarter(4242, pet.gamerTag);
  pet.tagGiven = true;
  pet.tagAsked = false;
  strcpy(given, pet.gamerTag);
  chooseBerryDrop();
  CHECK(gameOpen && introCard == 0 && kbOpen && gTagKbOverGame);
  runTicks(200);
  hostTypeKey(' ');
  hostTypeKey(HOST_KEY_ENTER);
  runTicks(100);
  CHECK(gameOpen && introCard == 0 && !kbOpen && !pet.tagGiven && !strcmp(pet.gamerTag, given));
  leaveGame();
  // the Games menu closes as the pet falls asleep: it isn't drawn again while nothing on it changes, and sleep is
  // one of the things (it stayed up until the next minute)
  gamesMenuOpen = false;
  hostSerialPush("GAMES");
  runTicks(300);
  CHECK(gamesMenuOpen);
  pet.sleeping = true;
  runTicks(100);
  CHECK(!gamesMenuOpen);
  pet.sleeping = false;
  runTicks(100);
  gamesMenuOpen = false;
  gameEndToMenu(0);
  CHECK(gamesMenuOpen && !kbOpen);
  strcpy(pet.gamerTag, "YYYY");
  hostRelayConnected(nullptr);
  tapAt(233, 72);  // the label on the Game Boy: its keyboard again
  CHECK(kbOpen && !gamesMenuOpen);
  for (int i = 0; i < 4; i++) tapAt(397, 262);  // backspace
  tapAt(73, 204);  // A: zooms in round it
  tapAt(149, 250);  // A
  tapAt(269, 250);  // S
  tapAt(269, 250);  // S
  tapAt(233, 422);
  tapAt(375, 320);  // OK: rude, not kept, still open
  CHECK(kbOpen && !strcmp(pet.gamerTag, "YYYY"));
  tapAt(233, 422);  // the X: back to the menu, as it was
  CHECK(!kbOpen && gamesMenuOpen && !strcmp(pet.gamerTag, "YYYY"));
  gamesMenuOpen = false;
  memcpy(pet.boardHi, board, sizeof(board));
  pet.boardMatch = boardMatch0;
  pet.boardSnap = boardSnap0;

  // a mouse's taps (the Mac and Windows apps and the web game; Fedor: "remove the keyboard zoom from them"):
  // a letter on the whole keyboard is typed at once, and it never zooms
  hostPointerFinger(false);
  hostSerialPush("KEYBOARD");
  runTicks(300);
  n0 = nameLen;
  tapAt(133, 146);  // E: typed
  CHECK(kbOpen && v2KbZoomX < 0 && nameLen == n0 + 1 && (nameBuf[n0] == 'E' || nameBuf[n0] == 'e'));
  tapAt(413, 146);  // P
  CHECK(v2KbZoomX < 0 && nameLen == n0 + 2 && nameBuf[n0 + 1] == 'p');
  tapAt(233, 422);  // the X: out without renaming
  CHECK(!kbOpen);

  // typed on a computer's keyboard (host.h hostTypeKey(); Fedor: "allow players to use their keyboards to type"): only
  // while a keyboard is open; an empty name's first letter a capital as its keyboard shows, then as typed; Space a
  // space; Backspace; Enter is OK; Escape the X
  CHECK(!hostTyping());
  char oldNick[sizeof(pet.nick)];
  strcpy(oldNick, pet.nick);
  pet.nick[0] = 0;
  // (V2, Fedor: "with the old name prefilled so you know what happened": with no nick, its species' name is typed in
  // already, and OK on it as it is keeps it without a nick)
  hostSerialPush("KEYBOARD");
  runTicks(300);
  CHECK(kbOpen && hostTyping() && !strcmp(nameBuf, dexName(pet.speciesId)));
  hostTypeKey(HOST_KEY_ENTER);
  runTicks(100);
  CHECK(!kbOpen && !pet.nick[0]);
  hostSerialPush("KEYBOARD");
  runTicks(300);
  while (nameLen) hostTypeKey(HOST_KEY_BACKSPACE), runTicks(5);
  CHECK(kbOpen && nameLen == 0);
  for (const char *p = "pika chu"; *p; p++) hostTypeKey(*p);
  runTicks(100);
  CHECK(!strcmp(nameBuf, "Pika chu") && kbOpen);
  for (int i = 0; i < 4; i++) hostTypeKey(HOST_KEY_BACKSPACE);
  hostTypeKey('!');
  hostTypeKey(HOST_KEY_ENTER);
  runTicks(100);
  CHECK(!kbOpen && !strcmp(pet.nick, "Pika!"));
  hostSerialPush("KEYBOARD");
  runTicks(300);
  CHECK(kbOpen && !strcmp(nameBuf, "Pika!"));  // (a nick: it, typed in)
  hostTypeKey('X');
  hostTypeKey(HOST_KEY_ESCAPE);
  runTicks(100);
  CHECK(!kbOpen && !strcmp(pet.nick, "Pika!"));
  hostTypeKey('Z');  // nothing open: dropped
  runTicks(100);
  CHECK(!kbOpen && !strcmp(pet.nick, "Pika!"));
  strcpy(pet.nick, oldNick);
  // the gamer tag's: in capitals while its keyboard shows them, four at most; Enter keeps it
  char oldTag[sizeof(pet.gamerTag)];
  strcpy(oldTag, pet.gamerTag);
  extern void openTagKeyboard(bool fromGames);
  openTagKeyboard(false);
  runTicks(100);
  for (int i = 0; i < 4; i++) hostTypeKey(HOST_KEY_BACKSPACE);
  for (const char *p = "fedr2"; *p; p++) hostTypeKey(*p);
  hostTypeKey(HOST_KEY_ENTER);
  runTicks(100);
  CHECK(!kbOpen && !strcmp(pet.gamerTag, "FEDR"));
  // the one given is typed over whole: the first letter starts a new tag; <- clears it whole
  strcpy(pet.gamerTag, "KT47");
  pet.tagGiven = true;
  openTagKeyboard(false);
  runTicks(100);
  for (const char *p = "mo"; *p; p++) hostTypeKey(*p);
  hostTypeKey(HOST_KEY_ENTER);
  runTicks(100);
  CHECK(!kbOpen && !strcmp(pet.gamerTag, "MO") && !pet.tagGiven);
  strcpy(pet.gamerTag, "KT47");
  pet.tagGiven = true;
  openTagKeyboard(false);
  runTicks(100);
  hostTypeKey(HOST_KEY_BACKSPACE);
  for (const char *p = "ab"; *p; p++) hostTypeKey(*p);
  hostTypeKey(HOST_KEY_ENTER);
  runTicks(100);
  CHECK(!kbOpen && !strcmp(pet.gamerTag, "AB") && !pet.tagGiven);
  strcpy(pet.gamerTag, oldTag);
}

// each kind of fish's heaviest since the board started over (Fedor: "a record weight for each type of fish caught"):
// a new kind takes the next place, a lighter one of a kind is ignored, a heavier one replaces it; each is marked to
// go to the relay, and every one is when the relay connects (scoreReportAll())
// a control acts on the touch or the click, with no large copy while it's held (Fedor, 2026-11-18: "this instant
// click feels way better", then for the other builds too), here on the name keyboard: a finger's E zooms in, and
// the zoomed E is typed, while it's still down; a mouse's E is typed (a mouse has no zoom) when its button goes down
static void testTapOnPress() {
  extern bool kbOpen;
  extern uint8_t nameLen;
  extern int16_t v2KbZoomX;
  auto press = [](int16_t x, int16_t y, bool down) {
    hostPointer(x, y, down);
    runTicks(down ? 150 : 300);
  };
  hostPointerFinger(true);
  hostSerialPush("KEYBOARD");
  runTicks(300);
  CHECK(kbOpen && v2KbZoomX < 0);
  int n0 = nameLen;
  press(133, 146, true);  // a finger on E: zoomed in already
  CHECK(v2KbZoomX >= 0 && nameLen == n0);
  press(133, 146, false);  // the lift: nothing more
  CHECK(v2KbZoomX >= 0 && nameLen == n0);
  press(233, 150, true);  // the zoomed E: typed on the touch
  CHECK(nameLen == n0 + 1);
  press(233, 150, false);
  CHECK(nameLen == n0 + 1);
  press(233, 422, true);  // the down arrow: the whole keyboard
  press(233, 422, false);
  CHECK(v2KbZoomX < 0 && kbOpen);
  hostPointerFinger(false);  // a mouse
  press(133, 146, true);
  CHECK(nameLen == n0 + 2 && v2KbZoomX < 0);  // E, on the click, no zoom
  press(133, 146, false);
  CHECK(nameLen == n0 + 2);  // the release: nothing more
  press(233, 422, true);  // the X
  CHECK(!kbOpen);
  press(233, 422, false);
}

// Dungeon Crawler: a finger held still walks; slid up from there before it lifts (to walk the other way), it stays in
// the game. The swipe up out of it is for a touch that didn't walk (Fedor, 2026-12-01: the game closing by itself)
static void testDungeonWalkStays() {
  extern bool dungeonOpen, dnHeld;
  hostSerialPush("NOSAVE");
  hostSerialPush("AWAKE");
  runTicks(100);
  hostSerialPush("DUNGEON");
  runTicks(300);
  CHECK(dungeonOpen);
  hostPointer(233, 420, true);  // held still under your Pokemon: it walks down
  runTicks(550);
  CHECK(dnHeld);
  for (int k = 1; k <= 6; k++) {  // then up, 120 px, lifted within a second of the touch: a swipe up, before
    hostPointer(233, 420 - k * 20, true);
    runTicks(20);
  }
  hostPointer(233, 300, false);
  runTicks(300);
  CHECK(dungeonOpen);
  hostPointer(233, 400, true);  // a quick swipe up that didn't walk: out
  for (int k = 1; k <= 8; k++) {
    hostPointer(233, 400 - k * 30, true);
    runTicks(16);
  }
  hostPointer(233, 160, false);
  runTicks(300);
  CHECK(!dungeonOpen);
  hostSerialPush("DUNGEON");  // a slow one, its finger moving all along (it walks on the way): out too
  runTicks(300);
  CHECK(dungeonOpen);
  uint32_t t0 = millis();
  hostPointer(233, 420, true);
  for (int k = 1; k <= 30 && millis() - t0 < 700; k++) {
    hostPointer(233, 420 - k * 6, true);
    runTicks(20);
  }
  hostPointer(233, 260, false);
  runTicks(300);
  CHECK(!dungeonOpen);
}

// Dungeon Crawler: a finger walks as it touches, then on while it's held, turning as it slides around your Pokemon; its
// lift adds nothing. A tap on your Pokemon is still the bag (Fedor, 2026-12-12: quick taps on the Knomi missed their way)
// runs the game until its clock has gone on ms (runTicks() sleeps that long, but each tick also takes its own time)
static void runClock(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    hostTick();
    usleep(2000);
  }
}

static void testDungeonHoldWalks() {
  extern bool dungeonOpen, dnHeld, dnBagOpen;
  extern DnState dn;
  hostSerialPush("DUNGEON");
  runTicks(300);
  CHECK(dungeonOpen);
  for (int y = 0; y < DN_H; y++)  // one open room, nobody in it, the stairs in a corner
    for (int x = 0; x < DN_W; x++) dn.map[y][x] = (x == 0 || y == 0 || x == DN_W - 1 || y == DN_H - 1) ? DN_WALL : DN_FLOOR;
  dn.map[1][1] = DN_STAIRS;
  dn.stairsX = dn.stairsY = 1;
  for (auto &m : dn.mon) m.on = false;
  for (auto &f : dn.find) f.on = false;
  dn.fast = false;
  dn.x = 4;
  dn.y = 7;
  hostPointer(410, 240, true);  // the right: a step as it touches
  runClock(40);
  CHECK(dn.x == 5 && dn.y == 7);
  runClock(200);
  CHECK(dn.x == 5 && !dnHeld);  // held: the next after a moment (300 ms)
  runClock(120);
  CHECK(dn.x == 6 && dnHeld);
  runClock(1000);  // then one every 230 ms
  CHECK(dn.x >= 9 && dn.x <= 11 && dn.y == 7);
  hostPointer(380, 330, true);  // slid down a little: near the diagonal, it keeps going right
  int x0 = dn.x;
  runClock(260);
  CHECK(dn.x == x0 + 1 && dn.y == 7);
  hostPointer(250, 420, true);  // round under your Pokemon: down
  runClock(260);
  CHECK(dn.x == x0 + 1 && dn.y == 8);
  hostPointer(240, 240, true);  // on your Pokemon: it waits
  runClock(600);
  CHECK(dn.x == x0 + 1 && dn.y == 8);
  hostPointer(240, 240, false);  // and the lift: nothing, not the bag
  runClock(100);
  CHECK(dungeonOpen && !dnBagOpen && dn.x == x0 + 1 && dn.y == 8);
  hostPointer(60, 230, true);  // a quick tap to the left: one step
  runClock(60);
  hostPointer(60, 230, false);
  runClock(300);
  CHECK(dn.x == x0 && dn.y == 8);
  hostPointer(236, 230, true);  // a tap on your Pokemon: the bag
  runClock(60);
  hostPointer(236, 230, false);
  runClock(100);
  CHECK(dnBagOpen && dn.x == x0);
  hostPointer(410, 240, true);  // with it open, a touch beside it closes it and doesn't walk
  runClock(500);
  hostPointer(410, 240, false);
  runClock(100);
  CHECK(!dnBagOpen && dn.x == x0 && dn.y == 8);
  dn.x = 1;  // up, and on to the stairs: a pause on the new floor before the next step
  dn.y = 3;
  hostPointer(233, 60, true);
  runClock(40);
  CHECK(dn.y == 2 && dn.floor == 1);
  runClock(320);
  CHECK(dn.floor == 2);
  int nx = dn.x, ny = dn.y;
  runClock(550);
  CHECK(dn.x == nx && dn.y == ny);
  hostPointer(233, 60, false);
  runClock(100);
  hostSerialPush("QUIT");
  runTicks(100);
}

static void testFishKinds() {
  extern Pet pet;
  extern void scoreReportAll();
  Pet::BoardFish saved[Pet::BOARD_FISH_KINDS];
  memcpy(saved, pet.boardKinds, sizeof(saved));
  memset(pet.boardKinds, 0, sizeof(pet.boardKinds));
  pet.boardKindsUnsent = 0;
  CHECK(pet.boardKind(129, 90, false) && pet.boardKinds[0].dex == 129 && pet.boardKindsUnsent == 1);
  CHECK(pet.boardKind(130, 2000, true) && pet.boardKinds[1].dex == 130 && pet.boardKinds[1].shiny && pet.boardKindsUnsent == 3);
  pet.boardKindsUnsent = 0;
  CHECK(!pet.boardKind(129, 80, false) && pet.boardKinds[0].kg10 == 90 && !pet.boardKindsUnsent);
  CHECK(pet.boardKind(129, 110, true) && pet.boardKinds[0].kg10 == 110 && pet.boardKinds[0].shiny && pet.boardKindsUnsent == 1);
  CHECK(!pet.boardKind(0, 50, false) && !pet.boardKind(90, 0, false) && !pet.boardKinds[2].dex);
  pet.boardKindsUnsent = 0;
  scoreReportAll();
  CHECK(pet.boardKindsUnsent == 3);  // (fishKindsTick() sends them, a few a second, while the relay is there)
  pet.boardKindsUnsent = 0;
  memcpy(pet.boardKinds, saved, sizeof(saved));
}

// the Catch 151 Dex page says what the game says: tools/dex.json is the game's Pokedex, moves and type chart as they
// are now (make -C host dex), and it reads them right
static void testDexPage() {
  std::vector<uint8_t> f = readFile(std::string(getcwd(nullptr, 0)) + "/../tools/dex.json");
  std::string json = dexPageJson();
  CHECK(std::string(f.begin(), f.end()) == json);
  CHECK(json.find("\"25\":{\"type\":4,") != std::string::npos);  // Pikachu is electric
  CHECK(btlEffect(TY_ELECTRIC, TY_GROUND) == 0 && btlEffect(TY_WATER, TY_FIRE) == 4);  // (the chart's digits: x2)
  CHECK(json.find("\"132\":{\"type\":0,") != std::string::npos);
  CHECK(json.find("\"learn\":[],\"battle\":[]}") != std::string::npos);  // Ditto copies its foe's moves
  CHECK(json.find("\"legends\":[151,144,146,150,145]") != std::string::npos);  // Mew in the Forest... Mewtwo, Mansion
  CHECK(json.find("\"rarity\":1,\"zone\":0,\"min\":1,") != std::string::npos);  // (Bulbasaur: the Forest, from the start)
}

// the CRT screen (host_crt.h): its curved glass maps the middle to the middle, the rim a little past the canvas, taps
// the same way the picture goes; drawn, a lit canvas lights the middle, the strip past its edge shows the edge drawn
// on outward (since 2.1.4: no black bars), darkening softly into the rim, and past the round screen it's black
static void testCrt() {
  float cx, cy;
  CHECK(hostCrtPoint(500, 500, 1000, cx, cy) && fabsf(cx - 233) < 0.01f && fabsf(cy - 233) < 0.01f);
  const float d0 = 200 * 466.0f / 1000;  // 200 of 1000 screen pixels from the middle, in the canvas's pixels unbent
  CHECK(hostCrtPoint(300, 500, 1000, cx, cy) && cx > 233 - d0 && cx < 233 - d0 * 0.99f);  // magnified in the middle
  CHECK(!hostCrtPoint(998, 500, 1000, cx, cy) && cx >= 466);  // the rim: past the canvas (the bars keep clear of it)
  float ax, ay, bx, by;
  hostCrtPoint(250, 250, 500, ax, ay);  // the same place on any size
  hostCrtPoint(700, 700, 1400, bx, by);
  CHECK(fabsf(ax - bx) < 0.01f && fabsf(ay - by) < 0.01f);
  static uint8_t canvas[HOST_CANVAS_SIZE * HOST_CANVAS_SIZE * 4];
  for (int i = 0; i < HOST_CANVAS_SIZE * HOST_CANVAS_SIZE; i++) canvas[i * 4] = 200, canvas[i * 4 + 1] = 180, canvas[i * 4 + 2] = 120;
  const int side = 300;
  std::vector<uint8_t> out(side * side * 4);
  hostCrtPrepare(canvas, side);
  hostCrtRows(out.data(), side * 4, false, 0, side / 2, 1);  // in two halves, as on two threads
  hostCrtRows(out.data(), side * 4, false, side / 2, side, 1);
  auto at = [&](int x, int y, int c) { return out[(y * side + x) * 4 + c]; };
  int mid = 0;
  for (int y = 140; y < 160; y++) mid = mid > at(150, y, 0) ? mid : at(150, y, 0);
  CHECK(mid > 150);                                   // lit in the middle
  CHECK(at(1, 150, 0) > 60 && at(1, 150, 0) < mid * 3 / 4 && at(150, 1, 1) > 60 && at(150, 1, 1) < mid * 3 / 4);  // its edge
                                                                                       // drawn to the rim, darker there
  CHECK(at(0, 0, 0) < 30 && at(299, 299, 1) < 30);   // the corners past the round screen: black
  std::vector<uint8_t> bgr(side * side * 4);
  hostCrtRows(bgr.data(), side * 4, true, 140, 141, 1);
  CHECK(bgr[(140 * side + 150) * 4 + 2] == out[(140 * side + 150) * 4 + 0]);  // BGRA swaps red and blue only
  // whites and light greys stay apart (2.1.2 glowed both to nearly 255): white on the left, the HP bar's beige on
  // the right; the beige stays darker than the white and keeps its tint
  for (int i = 0; i < HOST_CANVAS_SIZE * HOST_CANVAS_SIZE; i++) {
    bool white = i % HOST_CANVAS_SIZE < HOST_CANVAS_SIZE / 2;
    canvas[i * 4] = white ? 255 : 222, canvas[i * 4 + 1] = white ? 255 : 211, canvas[i * 4 + 2] = white ? 255 : 189;
  }
  hostCrtPrepare(canvas, side);
  hostCrtRows(out.data(), side * 4, false, 0, side, 1);
  double sum[2][3] = {};
  for (int y = 120; y < 180; y++)
    for (int x = 0; x < 60; x++)
      for (int c = 0; c < 3; c++) sum[0][c] += at(60 + x, y, c), sum[1][c] += at(180 + x, y, c);
  auto luma = [&](int h) { return (0.299 * sum[h][0] + 0.587 * sum[h][1] + 0.114 * sum[h][2]) / 3600; };
  CHECK(luma(0) > 225 && luma(0) - luma(1) > 15);
  CHECK((sum[1][0] - sum[1][2]) / 3600 > 30);  // still beige, not white
}

// The XL's three frames (host_hal.h hostXl()): on the XL, a screen drawn straight into the frame to be shown must paint
// all of itself, or what it didn't paint shows an older screen there (2.2.19 to 2.2.22: the Games menu drew its power
// light alone, and the XL flipped to the home screen or a game's SCORE panel with each flicker). Here every frame drawn
// straight starts as poison, and each one flushed is checked; every screen below is walked through, each a while
static void testXlFrames() {
  extern ScaledCanvas *gfx;
  extern bool gamesMenuOpen, kbOpen, partyOpen, cardOpen, cardAch, galleryOpen;
  extern ZoneScreen zoneScreen;
  extern void v2GamesToCarts();
  auto tapAt = [](int16_t x, int16_t y) {
    hostPointer(x, y, true);
    runTicks(150);
    hostPointer(x, y, false);
    runTicks(300);
  };
  auto show = [](const char *where, int ms) {
    gHostXlWhere = where;
    runTicks(ms);
  };
  hostPointerFinger(false);
  hostSerialPush("NOSAVE");
  hostSerialPush("AWAKE");
  runTicks(200);
  gfx->hostXl(true);
  gHostXlBad = gHostXlFrames = 0;
  show("home", 1500);
  // the Games menu left alone, its light flickering over it as it was (a few times a second); its pages turned
  gamesMenuOpen = false;
  hostSerialPush("GAMES");
  show("the Games menu, its light flickering", 3000);
  CHECK(gamesMenuOpen);
  tapAt(430, 228);  // the right arrow: the next page slides in
  show("the Games menu's next page", 1500);
  tapAt(36, 228);
  show("the Games menu's first page again", 1500);
  tapAt(150, 128);  // Berry Drop's cartridge: its page, the leaderboard
  show("a game's page, its light flickering", 2500);
  tapAt(430, 228);
  show("the next game's page", 1500);
  v2GamesToCarts();
  show("the cartridges again", 800);
  gamesMenuOpen = false;
  show("home again", 600);
  // each game: under its card, then played a while (its bot where it has one), then quit
  static char where[64];
  for (int g = 0; g <= 8; g++) {
    char cmd[16];
    snprintf(cmd, sizeof(cmd), "PLAY %d", g);
    hostSerialPush(cmd);
    snprintf(where, sizeof(where), "game %d under its card", g);
    show(where, 1500);
    tapAt(233, 335);  // Ready, GO!
    snprintf(where, sizeof(where), "game %d", g);
    show(where, 2000);
    hostSerialPush("QUIT");
    show("after a game", 500);
  }
  // the keyboards, the Party Boost, the trophy room, the Pokedex, the zones
  hostSerialPush("KEYBOARD");
  show("the name's keyboard", 800);
  hostTypeKey(HOST_KEY_ESCAPE);
  hostSerialPush("GAMERTAG");
  show("the gamer tag's keyboard", 800);
  hostTypeKey(HOST_KEY_ESCAPE);
  show("after the keyboards", 400);
  CHECK(!kbOpen);
  hostSerialPush("PARTY");
  show("the Party Boost", 800);
  partyOpen = false;
  hostSerialPush("TROPHIES");
  show("the trophy room", 1000);
  cardOpen = cardAch = false;
  hostSerialPush("GAL");
  show("the Pokedex", 1500);
  if (galleryOpen) hostSerialPush("GAL");
  hostSerialPush("ZONES");
  show("the zones", 1200);
  zoneScreen = ZS_NONE;
  show("home at the end", 800);
  gfx->hostXl(false);
  if (gHostXlBad) printf("  | XL frames: %u of %u not painted whole; the first: %s\n", gHostXlBad, gHostXlFrames, gHostXlFirstBad);
  CHECK(gHostXlFrames > 200);  // (it saw the screens drawn)
  CHECK(gHostXlBad == 0);
}

// Pic Snap's lens with fewer pictures than steps (picsnap_v2.h psLaySlot()): each step shows the picture made nearest
// it. 2.2.23 fixed six pictures (made at 0, 1, 2, 3, 4 and 6), where step 4 showed the one made at 3
// V2: the start-up (startup_v2.h). Off unless the app asks for it (hostSetStartup()), so every test here started in the
// game; the console's STARTUP plays it. The logo falls onto black and rests in the middle; a tap skips it and presses
// nothing under it; left alone, it opens onto the game by itself.
static void testStartup() {
  extern bool gStartupWanted, gamesMenuOpen, galleryOpen, cardOpen, clockOpen, kbOpen, battleOpen, v2RadialOpen;
  extern uint8_t choiceKind;
  CHECK(!hostStartupPlaying());
  auto runGame = [](uint32_t ms) {  // by the game's clock: a tick takes longer than runTicks() counts (ASan most of all)
    const uint32_t t0 = millis();
    while (millis() - t0 < ms) {
      hostTick();
      usleep(2000);
    }
  };
  std::vector<uint8_t> rgba(HOST_CANVAS_SIZE * HOST_CANVAS_SIZE * 4);
  auto px = [&](int x, int y) {
    const uint8_t *p = &rgba[(y * HOST_CANVAS_SIZE + x) * 4];
    return (uint32_t)((p[0] << 16) | (p[1] << 8) | p[2]);
  };
  hostSerialPush("STARTUP");
  runGame(300);
  CHECK(gStartupWanted && hostStartupPlaying());
  runGame(1400);  // landed, the gleam gone: the logo resting in the middle, on black
  CHECK(hostStartupPlaying());
  hostFrameRGBA(rgba.data());
  CHECK(px(12, 233) == 0 && px(454, 233) == 0 && px(233, 12) == 0 && px(233, 454) == 0);
  const uint32_t red = px(146 + 43 * 2 + 1, 182 + 3 * 2 + 1);  // the icon's red top (2 px a logo pixel: the pixel grid)
  CHECK((red >> 16) > 200 && ((red >> 8) & 255) < 130 && (red & 255) < 120);
  const uint32_t cream = px(146 + 1 * 2 + 1, 182 + 40 * 2 + 1);  // CATCH's C
  CHECK((cream >> 16) > 200 && ((cream >> 8) & 255) > 180);
  // a tap skips it, and nothing under it opens (on the home this is the Game Boy: the games)
  const bool was[] = { gamesMenuOpen, galleryOpen, cardOpen, clockOpen, kbOpen, battleOpen, v2RadialOpen };
  const uint8_t wasChoice = choiceKind;
  hostPointer(90, 335, true);
  runGame(150);
  CHECK(!hostStartupPlaying());
  hostPointer(90, 335, false);
  runGame(500);
  const bool now[] = { gamesMenuOpen, galleryOpen, cardOpen, clockOpen, kbOpen, battleOpen, v2RadialOpen };
  CHECK(memcmp(was, now, sizeof(was)) == 0 && choiceKind == wasChoice);
  hostFrameRGBA(rgba.data());
  CHECK(px(233, 12) != 0 || px(12, 233) != 0);  // the game's own picture again
  // left alone: over in about two and a half seconds
  hostSerialPush("STARTUP");
  runGame(2000);
  CHECK(hostStartupPlaying());
  runGame(1000);
  CHECK(!hostStartupPlaying());
  gStartupWanted = false;
}

static void testSnapLens() {
  extern int snapLensShown(int lays, int step), snapLensMade(int lays, int slot);
  for (int lays = 1; lays <= PS_LENS_STEPS; lays++)
    for (int step = 0; step <= PS_BLUR_MAX; step++) {
      int nearest = 99;
      for (int s = 0; s < lays; s++) nearest = std::min(nearest, abs(snapLensMade(lays, s) - step));
      CHECK(abs(snapLensShown(lays, step) - step) == nearest);
    }
  CHECK(snapLensShown(6, 4) == 4);
  CHECK(snapLensShown(PS_LENS_STEPS, 3) == 3);  // (all of them: each its own)
}

// the friend beside yours takes turns with the others (2.4.0, Fedor: "when there is more than one visitor/friend, lets
// have them cycle on the homepage every few minutes"): one walks in, and when its turn is up (HOMETURN: its 3 minutes)
// it walks off and the next walks in, round them all and back to the first; a tap is for the one standing there
static void testHomeTurns() {
  extern int8_t homeWho;
  extern uint8_t homePhase;
  extern int partyFriends(int8_t *who);
  extern int buddyAt(int16_t x, int16_t y);
  hostSerialPush("NOSAVE");
  hostSerialPush("AWAKE");
  hostSerialPush("FAKEBUDDY 133 28 EEVEE");
  hostSerialPush("FAKEBUDDY 7 24");
  runTicks(4000);
  int8_t who[8];
  int n = partyFriends(who);
  int8_t first = homeWho;
  CHECK(n >= 2 && first >= 0 && homePhase == 0);
  CHECK(buddyAt(110, 200) == first);  // (PARTY_ONE_X, over its feet on the hill)
  hostSerialPush("HOMETURN");
  runTicks(1000);
  CHECK(homeWho == first && homePhase == 1 && buddyAt(110, 200) < 0);  // walking off: not for tapping
  runTicks(5000);
  CHECK(homeWho != first && homeWho != -2 && homePhase == 0);  // the next, in its place
  for (int k = 1; k < n; k++) {
    hostSerialPush("HOMETURN");
    runTicks(6000);
  }
  CHECK(homeWho == first);  // round them all, and back
}

// the yard (the party screen) is rest as sleep is, awake and lit (Fedor 2026-12-17: "the pokemon recharges and nothing
// else is spent. The screen shouldnt dim or slow down"): while it's open the pet's minutes are rest (what a minute of
// rest does: test_pet.cpp the_yard_rests_like_sleep), and home again they're awake ones. (Runs after testHomeTurns:
// its two friends are still around, so the yard has someone in it)
static void testYardRests() {
  extern Pet pet;
  extern bool partyOpen;
  extern uint8_t dimStage;
  extern PowerCtx powerCtx(uint32_t now);
  CHECK(!pet.resting);
  hostSerialPush("PARTY");
  runTicks(500);
  PowerCtx c = powerCtx(millis());
  CHECK(partyOpen && pet.resting && !pet.sleeping);
  CHECK(dimStage == 0 && !c.sleeping && frameIntervalMs(c) == 100);  // full light, the usual frame rate
  partyOpen = false;
  runTicks(500);
  CHECK(!pet.resting);
}

// yours and the friend beside it at home never cover each other (Fedor, 2026-12-11: "The guest pokemon should never
// overlap yours", Pikachu over Moltres's wings in the README): the rule for where they stand, over every width from a
// Pidgey's to Moltres's wings and Gyarados walking: a gap always; yours steps right 40 px at most and stays on the
// screen; the friend at half size only when at full size it would pass the edge. (The 151 by 151 with their real
// sprites: console HOMESPOTS, in host_shot; the test's game has no sprite pack)
static void testHomeSpots() {
  extern void homeSpotsFor(int mL, int mR, int mRb, int gL4, int gR4, int gL2, int gR2, int &mineX, int &guestX,
                           int &guestS, int &pbX);
  int bad = 0, pairs = 0, halves = 0;
  for (int mL = 30; mL <= 170; mL += 10)
    for (int mR = 30; mR <= 170; mR += 10)
      for (int gL = 30; gL <= 180; gL += 10)
        for (int gR = 30; gR <= 180; gR += 10) {
          int mRb = mR - 10, mx, gx, gs, pb, gL2 = gL / 2 + 1, gR2 = gR / 2 + 1;  // (level with the balloons: a bit less)
          homeSpotsFor(mL, mR, mRb, gL, gR, gL2, gR2, mx, gx, gs, pb);
          int fl = gs == 4 ? gL : gL2, fr = gs == 4 ? gR : gR2;
          bool ok = (!gs || (mx - mL) - (gx + fr) >= 8)                  // the friend clear of yours (0: in the yard)
                    && (pb - 36) - (mx + mRb) >= 8                       // ...and yours clear of the balloons
                    && pb >= 352 && pb <= 372                            // the balloons move right 20 at most
                    && mx <= 273                                          // yours steps right 40 at most
                    && (mx <= 233 || mx + mR <= 448)                     // ...and not past the screen's edge
                    && (gs || gx < 36) && (gs != 2 || gx >= 36 || gx - fl >= 18);  // the yard: its middle under the rim
          int mx4, gx4, gs4, pb4;  // at half size or in the yard only if full size wouldn't fit
          if (gs != 4) {
            homeSpotsFor(mL, mR, mRb, gL, gR, gL, gR, mx4, gx4, gs4, pb4);
            ok = ok && gx4 - gL < 18;
          }
          bad += !ok, pairs++, halves += gs != 4;
        }
  printf("  home spots: %d widths, %d at half size or in the yard, %d wrong\n", pairs, halves, bad);
  CHECK(bad == 0);
  int mx, gx, gs, pb;
  homeSpotsFor(50, 66, 62, 58, 58, 29, 29, mx, gx, gs, pb);  // Pikachu beside Pikachu: as it was
  CHECK(mx == 233 && gx == 110 && gs == 4 && pb == 352);
}

int main() {
  testCanvas();
  testCrt();
  testU8g2();
  testPrefs();
  testSaveRename();
  testBuddy();
  testRelay();
  testAudio();
  testClock();
  testGame();
  testHomeSpots();
  testKeyboard();
  testTapOnPress();
  testFishKinds();
  testDexPage();
  testSnapLens();
  testStartup();
  testDungeonWalkStays();
  testDungeonHoldWalks();
  testXlFrames();
  testHomeTurns();
  testYardRests();
  printf("host layer: %d checks, %d failures\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
