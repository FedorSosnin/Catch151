// Cloud save: the save as text (src/textprefs.h, Pet::exportText / importText).
#include "framework.h"
#include "shim/Arduino.h"
#include "shim/Preferences.h"
#include "../src/pet.h"
#include "../src/textprefs.h"
#include <string>
#include <vector>

// a played save: a Pikachu with a nickname, some of the Pokedex, records, a gamer tag
static void playedPet(Pet &p) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  if (p.awaitingStarter()) p.chooseStarter(25);
  p.eggTap();
  p.eggTap();
  p.eggTap();
  p.rename("SPARKY");
  p.fullness = 61;
  p.joy = 47;
  p.lifeMin = 4321;
  p.fishHi = 77;
  p.pinHi = 123456;
  strcpy(p.gamerTag, "FED");
  p.catchWild(7);
  p.catchWild(133, true);
  p.flushSave();
}

// the version's line, as the text has it (a uint32, little endian)
static std::string sverLine(uint32_t v) {
  char b[24];
  snprintf(b, sizeof b, "sver %02x%02x%02x%02x", (unsigned)(v & 255), (unsigned)(v >> 8 & 255), (unsigned)(v >> 16 & 255), (unsigned)(v >> 24));
  return b;
}

static std::string replaced(std::string s, const std::string &from, const std::string &to) {
  size_t at = s.find(from);
  if (at != std::string::npos) s.replace(at, from.size(), to);
  return s;
}

TEST(cloud, save_text_round_trips) {
  Pet a;
  playedPet(a);
  std::string text = a.exportText();
  TextPrefs t;
  CHECK(t.parse(text));
  CHECK_EQ(t.text(), text);
  CHECK(t.size() > 80);
  CHECK(text.find(sverLine(SAVE_VERSION) + "\n") != std::string::npos);
  CHECK(text.size() < SAVE_TEXT_MAX);
}

TEST(cloud, import_gives_the_same_game_after_the_restart) {
  Pet a;
  playedPet(a);
  std::string text = a.exportText();
  mockNvsReset();  // another device: a new game of its own
  Pet b;
  b.begin();
  CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_OK);
  Pet c;  // the restart
  c.begin();
  CHECK_EQ(c.speciesId, 25);
  CHECK_EQ(std::string(c.nick), std::string("SPARKY"));
  CHECK_EQ(c.fullness, 61);
  CHECK_EQ(c.joy, 47);
  CHECK_EQ(c.lifeMin, 4321u);
  CHECK_EQ(c.pinHi, 123456u);
  CHECK_EQ(std::string(c.gamerTag), std::string("FED"));
  CHECK(c.isRegistered(7));
  CHECK(c.hasForm(133, true));
  CHECK_EQ(c.registeredCount(), a.registeredCount());
  CHECK_EQ(c.exportText(), text);  // every key, the same
}

TEST(cloud, import_keeps_when_it_was_last_seen) {
  Pet a;
  playedPet(a);
  a.setClock(1790000000);
  std::string text = a.exportText();
  mockNvsReset();
  Pet b;
  b.begin();
  b.setClock(1790009999);  // this device's own clock: not the save's
  CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_OK);
  Pet c;
  c.begin();
  CHECK_EQ(c.savedEpoch(), 1790000000u);
}

TEST(cloud, a_newer_save_is_refused_and_nothing_changes) {
  Pet a;
  playedPet(a);
  std::string text = replaced(a.exportText(), sverLine(SAVE_VERSION), sverLine(SAVE_VERSION + 1));
  mockNvsReset();
  Pet b;
  b.begin();
  b.rename("MINE");
  b.flushSave();
  std::string before = b.exportText();
  CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_NEWER);
  Pet c;
  c.begin();
  CHECK_EQ(c.exportText(), before);
}

TEST(cloud, broken_text_is_refused_whole) {
  Pet a;
  playedPet(a);
  std::string good = a.exportText();
  const char *bad[] = {
    "joy 2f\nfull 3G\n",        // not hex
    "joy 2F\n",                 // capitals
    "joy 2\n",                  // half a byte
    "joy  2f\n",                // two spaces
    "j-y 2f\n",                 // a key with a dash
    "averyveryverylongkey 01\n",  // 20 letters: past the NVS's 15
    "joy\n",                    // no value
    "\n",                       // an empty line
  };
  mockNvsReset();
  Pet b;
  b.begin();
  b.flushSave();
  std::string before = b.exportText();
  for (const char *line : bad) {
    std::string text = good + line;
    CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_BAD);
  }
  std::string lots = good;
  for (int i = 0; i < SAVE_LINES_MAX; i++) lots += "x" + std::to_string(i) + " 00\n";
  CHECK_EQ(b.importText(lots.data(), lots.size()), Pet::IMPORT_BAD);
  CHECK_EQ(b.importText("", 0), Pet::IMPORT_BAD);
  std::string noVersion = replaced(good, sverLine(SAVE_VERSION) + "\n", "");
  CHECK_EQ(b.importText(noVersion.data(), noVersion.size()), Pet::IMPORT_BAD);
  Pet c;
  c.begin();
  CHECK_EQ(c.exportText(), before);
}

TEST(cloud, text_reads_a_computers_save_file) {
  // the lines a computer's file has (host/host_prefs.cpp): an empty value, a last line without its newline
  TextPrefs t;
  CHECK(t.parse(std::string("init 01\nnick -\njoy 2f")));
  CHECK_EQ(t.getUChar("joy", 0), 0x2f);
  CHECK(t.isKey("nick"));
  CHECK_EQ(t.text(), std::string("init 01\njoy 2f\nnick -\n"));
}

TEST(cloud, hash_tells_a_changed_save) {
  Pet a;
  playedPet(a);
  uint32_t h = TextPrefs::hash(a.exportText());
  CHECK_EQ(TextPrefs::hash(a.exportText()), h);
  a.joy = 12;
  CHECK(TextPrefs::hash(a.exportText()) != h);
}

// ---------------------------------------------------------------- the client (src/cloud.cpp), on a fake server
#include "../src/cloud.h"

static struct {
  bool open = false, up = true;
  std::string method, path, body;
  int restarts = 0;
} net;
bool cloudNetStart(const char *method, const char *path, const std::string &body, const char *token) {
  if (!net.up || net.open || strlen(token) != 64) return false;
  net.open = true;
  net.method = method;
  net.path = path;
  net.body = body;
  return true;
}
bool cloudNetReady() { return net.up; }
bool cloudNetConfigured() { return true; }
void cloudNetPoll() {}
void cloudNetMayRun(bool) {}
const char *cloudPlatform() { return "Mac"; }
void cloudRestart() { net.restarts++; }
static void answer(int status, const std::string &body) {
  net.open = false;
  cloudNetDone(status, body);
}
static std::string asked() { return net.open ? net.method + " " + net.path : std::string("(nothing)"); }
static void tick(uint32_t ms = 0) {
  if (ms) mockAdvanceMillis(ms);
  cloudLoop(millis());
}
static const char *NOW = "\"now\":1790000000";
static std::string j(const std::string &s) { return "{" + s + "," + NOW + "}"; }
static std::string jsonSave(const std::string &text) {  // a save in a JSON string
  std::string o;
  for (char c : text) o += c == '\n' ? std::string("\\n") : std::string(1, c);
  return "\"" + o + "\"";
}

static void cloudFresh(Pet &p) {
  playedPet(p);
  cloudTestReset();
  net = {};
  cloudBegin(p, "Mac", 0x12341A2B);
}
static const char *GAME = "0123456789abcdef";
static std::string gamePath(const char *tail = "") { return std::string("/v1/games/") + GAME + tail; }
// a played game that has its code: its first save went up, gen 1
static void withCode(Pet &p) {
  cloudFresh(p);
  tick();
  CHECK_EQ(asked(), std::string("POST /v1/games"));
  answer(200, j("\"game\":\"0123456789abcdef\",\"code\":\"LAKE MOON FISH\",\"gen\":1"));
}
// another device's game, as text: ZAP, with two that wait in its Pokedex
static std::string otherGame(uint32_t &id) {
  Pet a;
  playedPet(a);
  a.rename("ZAP");
  KeptMon k;
  k.dex = 4;
  k.ageMinutes = 22 * MINUTES_PER_LEVEL;
  a.dbgKeep(k);
  k.dex = 7;
  a.dbgKeep(k);
  id = a.gameId();
  return a.exportText();
}

TEST(cloud, its_label_names_the_platform_and_the_device) {
  Pet p;
  cloudFresh(p);
  CHECK_EQ(std::string(cloudLabel()), std::string("Mac 1A2B"));
  CHECK_EQ(std::string(cloudCode()), std::string(""));
  CHECK(!cloudSaved());
}

TEST(cloud, a_played_game_gets_its_code_with_its_first_save) {
  Pet p;
  cloudFresh(p);
  tick();
  CHECK_EQ(asked(), std::string("POST /v1/games"));
  CHECK(net.body.find("\"label\":\"Mac 1A2B\"") != std::string::npos);
  CHECK(net.body.find(sverLine(SAVE_VERSION) + "\\n") != std::string::npos);
  CHECK(net.body.find("\\nkept ") != std::string::npos);  // the Pokedex's raised ones with it
  CHECK(net.body.find("\"summary\":{\"dex\":25,") != std::string::npos);
  answer(200, j("\"game\":\"0123456789abcdef\",\"code\":\"LAKE MOON FISH\",\"gen\":1"));
  CHECK_EQ(std::string(cloudCode()), std::string("LAKE MOON FISH"));
  CHECK(cloudSaved());
  CHECK_EQ(cloudSavedAgoS(), 0u);
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));  // saved: nothing to send
  // it's kept: the next start knows its code, and asks if the game is still here
  cloudBegin(p, "Mac", 0x12341A2B);
  CHECK_EQ(std::string(cloudCode()), std::string("LAKE MOON FISH"));
  tick();
  CHECK_EQ(asked(), gamePath().insert(0, "GET "));
}

TEST(cloud, the_four_starters_have_nothing_to_keep_yet) {
  mockNvsReset();
  Pet p;
  p.begin();
  CHECK(p.awaitingStarter());
  cloudTestReset();
  net = {};
  cloudBegin(p, "Mac", 0x12341A2B);
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));
  p.chooseStarter(4);
  tick();
  CHECK_EQ(asked(), std::string("POST /v1/games"));
}

TEST(cloud, it_uploads_hourly_if_changed_and_soon_after_a_swap_or_a_catch) {
  Pet p;
  withCode(p);
  tick(3601000);
  CHECK_EQ(asked(), std::string("(nothing)"));  // unchanged: nothing sent, for another hour
  p.fullness = 12;
  tick(1000);
  CHECK_EQ(asked(), std::string("(nothing)"));
  tick(3601000);
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
  CHECK(net.body.find("{\"gen\":1,") == 0);
  answer(200, j("\"gen\":2"));
  KeptMon k;  // a SWAP: one more waits in the Pokedex
  k.dex = 1;
  p.dbgKeep(k);
  tick(5000);
  CHECK_EQ(asked(), std::string("(nothing)"));  // (30 seconds apart at least)
  tick(26000);
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
  CHECK(net.body.find("{\"gen\":2,") == 0);
  answer(200, j("\"gen\":3"));
  p.catchWild(16);  // a catch
  tick(31000);
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
}

TEST(cloud, putting_it_away_sends_its_last_minutes) {
  Pet p;
  withCode(p);
  p.joy = 3;
  cloudPause();
  CHECK_EQ(asked(), std::string("(nothing)"));  // just saved: not again so soon
  mockAdvanceMillis(31000);
  cloudPause();
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
  answer(200, j("\"gen\":2"));
  mockAdvanceMillis(31000);
  cloudPause();
  CHECK_EQ(asked(), std::string("(nothing)"));  // unchanged
}

TEST(cloud, loaded_on_another_device_it_goes_back_to_the_starters_and_says_where) {
  Pet p;
  withCode(p);
  {
    Preferences dev;  // this device's language and sound, in the save's namespace
    dev.begin(SAVE_NS, false);
    dev.putUChar("lang", 3);
    dev.putBool("snd", false);
    dev.end();
  }
  tick(61000);
  cloudTouched();  // a touch after a quiet minute: still here?
  tick();
  CHECK_EQ(asked(), gamePath().insert(0, "GET "));
  answer(409, j("\"error\":\"moved\",\"to_label\":\"Web 9E3D\""));
  CHECK_EQ(net.restarts, 1);
  Pet q;  // the restart: the four starters, the language and sound as they were
  q.begin();
  CHECK(q.awaitingStarter());
  CHECK_EQ(q.keptCount(), 0);
  Preferences dev;
  dev.begin(SAVE_NS, true);
  CHECK_EQ(dev.getUChar("lang", 0), 3);
  CHECK(!dev.getBool("snd", true));
  dev.end();
  cloudBegin(q, "Mac", 0x12341A2B);
  CHECK_EQ(cloudView(), CV_MESSAGE);
  CHECK_EQ(cloudMessage(), CM_MOVED);
  CHECK_EQ(std::string(cloudMovedName()), std::string("SPARKY"));
  CHECK_EQ(std::string(cloudMovedTo()), std::string("Web 9E3D"));
  CHECK_EQ(std::string(cloudCode()), std::string(""));
  cloudClose();
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));
  cloudBegin(q, "Mac", 0x12341A2B);  // said once
  CHECK_EQ(cloudView(), CV_NONE);
}

TEST(cloud, its_upload_hands_it_to_the_device_waiting_then_it_goes_back_to_the_starters) {
  Pet p;
  withCode(p);
  p.joy = 9;
  cloudNudged();  // the relay: another device is loading it
  tick();
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
  answer(200, j("\"gen\":2,\"released\":true,\"to_label\":\"Knomi 5C94\""));
  CHECK_EQ(net.restarts, 1);
  Pet q;
  q.begin();
  CHECK(q.awaitingStarter());
  cloudBegin(q, "Mac", 0x12341A2B);
  CHECK_EQ(cloudMessage(), CM_MOVED);
  CHECK_EQ(std::string(cloudMovedTo()), std::string("Knomi 5C94"));
}

TEST(cloud, a_touch_soon_after_asks_nothing) {
  Pet p;
  withCode(p);
  tick(10000);
  cloudTouched();
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));
  tick(61000);
  cloudTouched();
  tick();
  CHECK_EQ(asked(), gamePath().insert(0, "GET "));
  answer(200, j("\"gen\":1,\"saved_at\":1790000000,\"pending\":false,\"summary\":{}"));
  tick(1000);
  cloudTouched();  // (just heard from it)
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));
}

TEST(cloud, loading_a_code_takes_the_game_restarts_and_gets_it_a_new_code) {
  uint32_t zapId = 0;
  std::string zap = otherGame(zapId);
  Pet p;
  cloudFresh(p);  // this device's own game, with its own code
  tick();
  answer(200, j("\"game\":\"aaaaaaaaaaaaaaaa\",\"code\":\"SOCK TUNA HAWK\",\"gen\":3"));
  cloudLoadGame();
  CHECK_EQ(cloudView(), CV_REPLACE);  // a game here: asked first
  cloudReplaceYes();
  CHECK_EQ(cloudView(), CV_ENTER);
  cloudEnterCode("lake moon fish");
  CHECK_EQ(cloudView(), CV_BUSY);
  CHECK_EQ(asked(), std::string("POST /v1/load"));
  CHECK(net.body.find("\"code\":\"LAKEMOONFISH\"") != std::string::npos);
  CHECK(net.body.find("\"v\":" + std::to_string(SAVE_VERSION)) != std::string::npos);
  CHECK(net.body.find("\"label\":\"Mac 1A2B\"") != std::string::npos);
  answer(202, j("\"pending\":true,\"wait\":8"));  // the other device is sending its last minutes
  CHECK(cloudWaiting());
  tick(1000);
  CHECK_EQ(asked(), std::string("(nothing)"));
  tick(1000);
  CHECK_EQ(asked(), std::string("POST /v1/load"));
  answer(200, j("\"game\":\"0123456789abcdef\",\"gen\":5,\"saved_at\":1789999990,\"summary\":{\"dex\":25},\"save\":" + jsonSave(zap)));
  CHECK_EQ(net.restarts, 1);
  Pet q;  // the restart: ZAP, and the two that wait
  q.begin();
  CHECK_EQ(std::string(q.nick), std::string("ZAP"));
  CHECK_EQ(q.keptCount(), 2);
  CHECK_EQ(q.gameId(), zapId);
  cloudBegin(q, "Mac", 0x12341A2B);
  CHECK_EQ(cloudMessage(), CM_LOADED);
  CHECK_EQ(std::string(cloudCode()), std::string(""));  // its new code comes first
  tick();
  CHECK_EQ(asked(), gamePath("/code").insert(0, "POST "));
  answer(200, j("\"code\":\"BEAR CAKE DUSK\""));
  CHECK_EQ(std::string(cloudCode()), std::string("BEAR CAKE DUSK"));
  tick();
  CHECK_EQ(asked(), std::string("POST /v1/games/aaaaaaaaaaaaaaaa/release"));  // the game it had: let go, its code still works
  answer(200, j("\"ok\":1"));
  tick();
  CHECK_EQ(asked(), gamePath().insert(0, "GET "));
  answer(200, j("\"gen\":5,\"pending\":false"));
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));
}

TEST(cloud, the_four_starters_load_a_code_without_a_question) {
  mockNvsReset();
  Pet p;
  p.begin();
  cloudTestReset();
  net = {};
  cloudBegin(p, "Mac", 0x12341A2B);
  cloudLoadGame();
  CHECK_EQ(cloudView(), CV_ENTER);
}

TEST(cloud, typed_codes_are_checked_and_their_errors_said) {
  Pet p;
  withCode(p);
  cloudEnterCode("LAKE-MOON-FISH");  // its own: here already, nothing asked
  CHECK_EQ(cloudMessage(), CM_ALREADY);
  CHECK_EQ(asked(), std::string("(nothing)"));
  cloudEnterCode("LAKE MOON");
  CHECK_EQ(cloudMessage(), CM_BAD_CODE);
  struct { int status; const char *body; CloudMsg msg; } cases[] = {
    { 404, "\"error\":\"bad_code\"", CM_BAD_CODE }, { 409, "\"error\":\"update_first\"", CM_UPDATE_FIRST },
    { 429, "\"error\":\"rate_limited\"", CM_TOO_MANY }, { 503, "\"error\":\"unavailable\"", CM_FAILED },
  };
  for (auto &c : cases) {
    cloudEnterCode("BEAR CAKE DUSK");
    CHECK_EQ(asked(), std::string("POST /v1/load"));
    answer(c.status, j(c.body));
    CHECK_EQ(cloudView(), CV_MESSAGE);
    CHECK_EQ(cloudMessage(), c.msg);
  }
  cloudEnterCode("BEAR CAKE DUSK");
  answer(0, "");
  CHECK_EQ(cloudMessage(), CM_OFFLINE);
  // a save this copy can't read, or a broken one: nothing taken, no restart
  uint32_t id;
  std::string newer = replaced(otherGame(id), sverLine(SAVE_VERSION), sverLine(SAVE_VERSION + 1));
  Pet q;
  withCode(q);
  cloudEnterCode("BEAR CAKE DUSK");
  answer(200, j("\"game\":\"bbbbbbbbbbbbbbbb\",\"gen\":2,\"save\":" + jsonSave(newer)));
  CHECK_EQ(cloudMessage(), CM_UPDATE_FIRST);
  cloudEnterCode("BEAR CAKE DUSK");
  answer(200, j("\"game\":\"bbbbbbbbbbbbbbbb\",\"gen\":2,\"save\":\"joy 2f\""));
  CHECK_EQ(cloudMessage(), CM_FAILED);
  CHECK_EQ(net.restarts, 0);
  CHECK_EQ(std::string(cloudCode()), std::string("LAKE MOON FISH"));  // its own game and code, as they were
}

TEST(cloud, new_code_replaces_the_one_shown) {
  Pet p;
  withCode(p);
  cloudNewCode();
  CHECK_EQ(cloudView(), CV_BUSY);
  tick();
  CHECK_EQ(asked(), gamePath("/code").insert(0, "POST "));
  answer(200, j("\"code\":\"BEAR CAKE DUSK\""));
  CHECK_EQ(cloudView(), CV_NONE);
  CHECK_EQ(std::string(cloudCode()), std::string("BEAR CAKE DUSK"));
}

// Fedor's XL, 2026-12-02 ("stuck on save code screen"): NEW CODE's requests got no answer, a minute apart, and its
// screen (no X) waited for good. It says "No connection" and closes; the new code is still asked for after
TEST(cloud, new_code_with_no_answer_says_so_and_closes) {
  Pet p;
  withCode(p);
  cloudNewCode();
  CHECK(!cloudLoading());  // (its own words: "Getting its new code...")
  tick();
  CHECK_EQ(asked(), gamePath("/code").insert(0, "POST "));
  answer(0, "");
  CHECK_EQ(cloudView(), CV_MESSAGE);
  CHECK_EQ(cloudMessage(), CM_OFFLINE);
  cloudClose();
  CHECK_EQ(cloudView(), CV_NONE);
  CHECK_EQ(std::string(cloudCode()), std::string(""));  // (the server may have made the new one: the old may not work)
  tick(61000);
  CHECK_EQ(asked(), gamePath("/code").insert(0, "POST "));
  answer(200, j("\"code\":\"BEAR CAKE DUSK\""));
  CHECK_EQ(cloudView(), CV_NONE);
  CHECK_EQ(std::string(cloudCode()), std::string("BEAR CAKE DUSK"));
}

// ...and with no network to send it on at all, it gives up after a while: nothing was sent, so the code stays
TEST(cloud, new_code_or_a_load_with_no_network_gives_up) {
  Pet p;
  withCode(p);
  net.up = false;
  cloudNewCode();
  tick(CLOUD_BUSY_GIVE_UP_MS - 1000);
  CHECK_EQ(cloudView(), CV_BUSY);
  tick(2000);
  CHECK_EQ(cloudView(), CV_MESSAGE);
  CHECK_EQ(cloudMessage(), CM_OFFLINE);
  cloudClose();
  CHECK_EQ(std::string(cloudCode()), std::string("LAKE MOON FISH"));
  net.up = true;
  tick(61000);
  CHECK(asked() != gamePath("/code").insert(0, "POST "));
  // a code typed with no network: the same
  net.up = false;
  cloudLoadGame();
  cloudReplaceYes();
  cloudEnterCode("bear cake dusk");
  CHECK_EQ(cloudView(), CV_BUSY);
  CHECK(cloudLoading());
  tick(CLOUD_BUSY_GIVE_UP_MS + 1000);
  CHECK_EQ(cloudView(), CV_MESSAGE);
  CHECK_EQ(cloudMessage(), CM_OFFLINE);
  CHECK(!cloudLoading());
  net.up = true;
  if (net.open) answer(200, j("\"ok\":1"));  // (whatever went out once the network was back)
  tick(1000);
  CHECK(asked() != std::string("POST /v1/load"));  // (the load stopped: nothing goes out for it later)
}

TEST(cloud, start_over_lets_the_old_game_go_and_the_new_one_gets_a_code) {
  Pet p;
  withCode(p);
  p.factoryReset();  // START OVER: the restart
  Pet q;
  q.begin();
  cloudBegin(q, "Mac", 0x12341A2B);
  CHECK_EQ(std::string(cloudCode()), std::string(""));
  tick();
  CHECK_EQ(asked(), gamePath("/release").insert(0, "POST "));
  answer(200, j("\"ok\":1"));
  tick();
  CHECK_EQ(asked(), std::string("(nothing)"));  // the four starters
  q.chooseStarter(7);
  tick();
  CHECK_EQ(asked(), std::string("POST /v1/games"));
}

TEST(cloud, no_answer_tries_again_a_minute_later) {
  Pet p;
  withCode(p);
  p.joy = 1;
  cloudNudged();
  tick();
  answer(0, "");
  CHECK(cloudOffline());
  tick(30000);
  CHECK_EQ(asked(), std::string("(nothing)"));
  tick(31000);
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
}

TEST(cloud, its_own_lost_answer_goes_on_from_the_servers_gen) {
  Pet p;
  withCode(p);
  p.joy = 1;
  cloudNudged();
  tick();
  answer(409, j("\"error\":\"stale\",\"gen\":9"));
  tick();
  CHECK_EQ(asked(), gamePath().insert(0, "PUT "));
  CHECK(net.body.find("{\"gen\":9,") == 0);
}

TEST(cloud, a_game_gone_from_the_server_gets_a_new_code) {
  Pet p;
  withCode(p);
  cloudBegin(p, "Mac", 0x12341A2B);
  tick();
  answer(404, j("\"error\":\"not_found\""));
  CHECK_EQ(std::string(cloudCode()), std::string(""));
  tick();
  CHECK_EQ(asked(), std::string("POST /v1/games"));
}

TEST(cloud, sha256_matches_the_standard) {
  auto hex = [](const char *s) {
    uint8_t h[32];
    cloudSha256((const uint8_t *)s, strlen(s), h);
    char o[65];
    for (int i = 0; i < 32; i++) snprintf(o + i * 2, 3, "%02x", h[i]);
    return std::string(o);
  };
  CHECK_EQ(hex(""), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
  CHECK_EQ(hex("abc"), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  CHECK_EQ(hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
           std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));  // two blocks
  std::string a64(64, 'a');
  CHECK_EQ(hex(a64.c_str()), std::string("ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"));
}

// one that waits in the Pokedex (the Lv 100 Club), with things of its own to check
static KeptMon keptOne(int16_t dex, bool sh, uint16_t lv, const char *nick) {
  KeptMon k;
  k.dex = dex;
  k.shiny = sh;
  k.ageMinutes = (uint32_t)(lv - 1) * MINUTES_PER_LEVEL;
  strncpy(k.nick, nick, sizeof k.nick - 1);
  k.geneAtk = 105;
  k.trDef = 9;
  k.battleWins = 12;
  k.bond = 3;
  return k;
}

TEST(cloud, the_pokedex_raised_ones_go_with_the_save) {
  Pet a;
  playedPet(a);
  a.dbgKeep(keptOne(4, false, 23, "BLAZE"));
  a.dbgKeep(keptOne(26, true, 100, "ZAP"));
  std::string text = a.exportText();
  mockNvsReset();  // another device, with a game of its own and nothing waiting
  Pet b;
  b.begin();
  CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_OK);
  CHECK_EQ(b.keptCount(), 2);  // in memory already: a save before the restart keeps them
  Pet c;
  c.begin();
  CHECK_EQ(c.keptCount(), 2);
  CHECK_EQ(c.keptAt(0)->dex, 4);
  CHECK_EQ(std::string(c.keptAt(0)->nick), std::string("BLAZE"));
  CHECK_EQ(c.keptAt(0)->level(), 23);
  CHECK_EQ(c.keptAt(1)->dex, 26);
  CHECK(c.keptAt(1)->shiny);
  CHECK_EQ(c.keptAt(1)->level(), 100);
  CHECK_EQ(c.keptAt(1)->battleWins, 12);
  CHECK_EQ(c.keptAt(1)->trDef, 9);
  CHECK_EQ(c.exportText(), text);  // the game, its list and its id, the same
}

TEST(cloud, the_one_with_you_is_never_sent_twice) {
  Pet a;
  playedPet(a);
  a.dbgKeep(keptOne(4, false, 23, "BLAZE"));
  a.dbgKeep(keptOne(a.speciesId, a.shiny, 9, "OLD"));  // as after a SWAP, before the list's next write
  TextPrefs t;
  CHECK(t.parse(a.exportText()));
  uint8_t img[KEPT_HEAD + 3 * KEPT_REC];
  CHECK_EQ(t.getBytes("kept", img, sizeof img), (size_t)(KEPT_HEAD + KEPT_REC));  // BLAZE alone
}

TEST(cloud, a_broken_list_is_refused_and_nothing_changes) {
  Pet a;
  playedPet(a);
  a.dbgKeep(keptOne(4, false, 23, "BLAZE"));
  std::string good = a.exportText();
  TextPrefs t;
  CHECK(t.parse(good));
  std::vector<std::string> bad;
  {  // a record's byte changed: its CRC no longer holds
    size_t at = good.find("\nkept ") + 6 + KEPT_HEAD * 2 + 10;
    std::string s = good;
    s[at] = s[at] == '0' ? '1' : '0';
    bad.push_back(s);
  }
  {  // the list names another game
    TextPrefs u;
    u.parse(good);
    u.putUInt("kpid", t.getUInt("kpid", 0) + 1);
    bad.push_back(u.text());
  }
  {  // version 2 without its list, or without its id
    TextPrefs u;
    u.parse(good);
    uint8_t one = 0;
    u.putBytes("kept", &one, 1);
    bad.push_back(u.text());
    bad.push_back(replaced(good, "\nkpid ", "\nkpix "));
  }
  mockNvsReset();
  Pet b;
  b.begin();
  b.dbgKeep(keptOne(7, false, 5, "MINE"));
  b.flushSave();
  std::string before = b.exportText();
  for (const std::string &s : bad) CHECK_EQ(b.importText(s.data(), s.size()), Pet::IMPORT_BAD);
  CHECK_EQ(b.exportText(), before);
  Pet c;
  c.begin();
  CHECK_EQ(c.exportText(), before);
}

TEST(cloud, a_full_list_fits_and_comes_back_whole) {
  Pet a;
  playedPet(a);
  int n = 0;
  for (int16_t d = 1; d <= 151; d++)
    for (int f = 0; f < 2; f++)
      if (!a.withYou(d, f)) a.dbgKeep(keptOne(d, f, 1 + (d * 7 + f) % 100, "K")), n++;
  CHECK_EQ(a.keptCount(), n);
  std::string text = a.exportText();
  CHECK(text.size() < SAVE_TEXT_MAX);
  mockNvsReset();
  Pet b;
  b.begin();
  CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_OK);
  Pet c;
  c.begin();
  CHECK_EQ(c.keptCount(), n);
  CHECK_EQ(c.keptAt(n - 1)->dex, 151);
  CHECK_EQ(c.exportText(), text);
}

TEST(cloud, a_save_from_before_the_list_still_loads) {
  Pet a;
  playedPet(a);
  a.dbgKeep(keptOne(4, false, 23, "BLAZE"));
  TextPrefs u;
  u.parse(a.exportText());
  u.putUInt("sver", 1);
  std::string text = replaced(replaced(u.text(), "\nkpid ", "\nzzz1 "), "\nkept ", "\nzzz2 ");
  mockNvsReset();
  Pet b;
  b.begin();
  CHECK_EQ(b.importText(text.data(), text.size()), Pet::IMPORT_OK);
  Pet c;
  c.begin();
  CHECK_EQ(c.speciesId, a.speciesId);
  CHECK_EQ(c.keptCount(), 0);
}
