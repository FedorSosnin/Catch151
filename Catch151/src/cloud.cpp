// The save codes' client (cloud.h): the game's code, its uploads, loading a game from a code, and the requests behind
// each screen.
#include "cloud.h"
#include "pet.h"
#include "textprefs.h"
#include "dex.h"
#include <Preferences.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
#include <esp_random.h>
#else
#include <random>
#endif

#define CLOUD_NS "c151cloud"  // this device's token and its game's code: kept apart from the save, never sent with it

enum Op : uint8_t { OP_NONE, OP_NEW, OP_STATE, OP_UPLOAD, OP_CODE, OP_RELEASE, OP_LOAD };

static Pet *gPet = nullptr;
static Preferences gPrefs;
static bool gAvail = false;
static char gTok[65] = "";
static char gPush[17] = "";
static char gLabel[CLOUD_LABEL_MAX + 1] = "";
// kept (CLOUD_NS)
static char gGame[17] = "";                  // this game's id on the server ("": none yet)
static char gCode[CLOUD_CODE_MAX + 1] = "";  // ...and its code
static uint32_t gKpid = 0;                   // the game's own id (Pet::keptId) when it got gGame: another means START OVER
static uint32_t gGen = 0, gUph = 0, gUpt = 0;  // the server's gen; the last sent save's hash, and when (server time)
static bool gNeedCode = false;               // just loaded here: ask for a new code (the typed one works until then)
static char gRelease[17] = "";               // a game this device played before loading another: let it go
static uint8_t gShow = CM_NONE;              // a message for after the restart (loaded here, or moved away)
static char gMovedName[24] = "", gMovedTo[CLOUD_LABEL_MAX + 1] = "";
// this run's
static Op gInFlight = OP_NONE;
static std::string gSent;  // the save an upload carries: its hash once it lands
static CloudView gView = CV_NONE;
static CloudMsg gMsg = CM_NONE;
static uint32_t gNowUtc = 0, gNowAt = 0;  // the server's clock, as of millis() gNowAt
static bool gOffline = false;
static bool gWantState = false, gWantUpload = false;
static bool gLoading = false, gWaiting = false;
static char gTyped[CLOUD_CODE_LETTERS + 1] = "";  // the code being loaded
static uint32_t gNextTry = 0, gNextPoll = 0, gLastContact = 0, gLastAsk = 0;
static uint32_t gBusySince = 0;  // when the wait for an answer began (busy())
static uint32_t gSig = 0;  // who's with you, the Pokedex: a change uploads soon (SWAP, RAISE, evolving, a catch)

// ----- small JSON, for flat answers -----
static std::string jq(const char *s) {
  std::string o = "\"";
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c == '\n') o += "\\n";
    else if (c >= 32 && c < 127) o += (char)c;
  }
  return o + "\"";
}
// the raw value after "key": (a string unquoted and unescaped; an object or a number as it is). false: not there
static bool jget(const std::string &b, const char *key, std::string &out) {
  std::string k = std::string("\"") + key + "\"";
  size_t at = 0;
  for (;;) {
    at = b.find(k, at);
    if (at == std::string::npos) return false;
    size_t p = at + k.size();
    while (p < b.size() && (b[p] == ' ' || b[p] == '\t' || b[p] == '\n')) p++;
    if (p < b.size() && b[p] == ':') { at = p + 1; break; }
    at = p;  // (the same letters as a value: look on)
  }
  while (at < b.size() && (b[at] == ' ' || b[at] == '\t' || b[at] == '\n')) at++;
  out.clear();
  if (at >= b.size()) return false;
  if (b[at] == '"') {
    for (size_t p = at + 1; p < b.size(); p++) {
      char c = b[p];
      if (c == '"') return true;
      if (c == '\\' && p + 1 < b.size()) {
        char e = b[++p];
        if (e == 'n') out += '\n';
        else if (e == 'u' && p + 4 < b.size()) {
          unsigned v = (unsigned)strtoul(b.substr(p + 1, 4).c_str(), nullptr, 16);
          if (v < 128) out += (char)v;
          p += 4;
        } else out += e;
      } else out += c;
    }
    return false;
  }
  if (b[at] == '{') {
    int depth = 0;
    bool str = false;
    for (size_t p = at; p < b.size(); p++) {
      char c = b[p];
      if (str) { if (c == '\\') p++; else if (c == '"') str = false; continue; }
      if (c == '"') str = true;
      else if (c == '{') depth++;
      else if (c == '}' && --depth == 0) { out = b.substr(at, p - at + 1); return true; }
    }
    return false;
  }
  size_t e = at;
  while (e < b.size() && b[e] != ',' && b[e] != '}' && b[e] != ']' && b[e] != ' ' && b[e] != '\n') e++;
  out = b.substr(at, e - at);
  return true;
}
static std::string jstr(const std::string &b, const char *key) {
  std::string v;
  return jget(b, key, v) && v != "null" ? v : std::string();
}
static long jint(const std::string &b, const char *key, long def = 0) {
  std::string v;
  return jget(b, key, v) && !v.empty() && (v[0] == '-' || (v[0] >= '0' && v[0] <= '9')) ? strtol(v.c_str(), nullptr, 10) : def;
}
static bool jbool(const std::string &b, const char *key) {
  std::string v;
  return jget(b, key, v) && v == "true";
}

// ----- the game's Pokemon in a line of JSON (the server's summary) -----
static CloudSummary mySummary() {
  CloudSummary s;
  if (!gPet) return s;
  s.dex = gPet->isEgg() ? -1 : gPet->speciesId;
  s.lv = gPet->isEgg() ? 0 : (uint8_t)gPet->level();
  s.caught = (uint8_t)gPet->registeredCount();
  s.shiny = gPet->shiny && !gPet->isEgg();
  s.ver = SAVE_VERSION;
  strncpy(s.nick, gPet->nick, sizeof(s.nick) - 1);
  return s;
}
static std::string summaryJson(const CloudSummary &s) {
  char b[64];
  snprintf(b, sizeof(b), "{\"dex\":%d,\"lv\":%u,\"nick\":", s.dex, s.lv);
  std::string o = b + jq(s.nick);
  snprintf(b, sizeof(b), ",\"caught\":%u,\"shiny\":%s,\"v\":%u}", s.caught, s.shiny ? "true" : "false", s.ver);
  return o + b;
}

// its name, for the messages: its nickname, or its species' in capitals
static void monName(char *out, size_t n) {
  if (!gPet || gPet->isEgg()) {
    out[0] = 0;
    return;
  }
  const char *s = gPet->nick[0] ? gPet->nick : dexName(gPet->speciesId);
  size_t i = 0;
  for (; s[i] && i + 1 < n; i++) out[i] = (s[i] >= 'a' && s[i] <= 'z') ? (char)(s[i] - 32) : s[i];
  out[i] = 0;
}

// who's with you and the Pokedex, in a number: a change is a moment worth sending soon
static uint32_t signature() {
  if (!gPet) return 0;
  return (uint32_t)(gPet->speciesId + 1) * 2654435761u ^ (gPet->shiny ? 0x9e37u : 0u) ^ (uint32_t)gPet->keptCount() << 20 ^
         (uint32_t)gPet->registeredCount() << 9 ^ (uint32_t)gPet->level() << 1;
}

// ----- kept -----
static void keep() {
  gPrefs.putString("game", gGame);
  gPrefs.putString("code", gCode);
  gPrefs.putUInt("kpid", gKpid);
  gPrefs.putUInt("gen", gGen);
  gPrefs.putUInt("uph", gUph);
  gPrefs.putUInt("upt", gUpt);
  gPrefs.putBool("ncode", gNeedCode);
  gPrefs.putString("rel", gRelease);
  gPrefs.putUChar("show", gShow);
  gPrefs.putString("mnm", gMovedName);
  gPrefs.putString("mto", gMovedTo);
}
static void forgetGame() {
  gGame[0] = gCode[0] = 0;
  gKpid = gGen = gUph = gUpt = 0;
  gNeedCode = false;
}

static void newToken(uint8_t *t) {
#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
  esp_fill_random(t, 32);
#else
  std::random_device rd;
  for (int i = 0; i < 32; i += 4) {
    uint32_t v = rd();
    memcpy(t + i, &v, 4);
  }
#endif
}

void cloudBegin(Pet &pet, const char *platform, uint32_t deviceId) {
  gPet = &pet;
  snprintf(gLabel, sizeof(gLabel), "%s %04X", platform, (unsigned)(deviceId & 0xFFFF));
  gPrefs.begin(CLOUD_NS, false);
  uint8_t tok[32];
  if (gPrefs.getBytes("tok", tok, sizeof(tok)) != sizeof(tok)) {
    newToken(tok);
    gPrefs.putBytes("tok", tok, sizeof(tok));
  }
  for (int i = 0; i < 32; i++) snprintf(gTok + i * 2, 3, "%02x", tok[i]);
  uint8_t h[32];
  cloudSha256(tok, sizeof(tok), h);  // the server keeps this hash of the token: its first 8 bytes are the push id
  for (int i = 0; i < 8; i++) snprintf(gPush + i * 2, 3, "%02x", h[i]);
  gPrefs.getString("game", gGame, sizeof(gGame));
  gPrefs.getString("code", gCode, sizeof(gCode));
  gKpid = gPrefs.getUInt("kpid", 0);
  gGen = gPrefs.getUInt("gen", 0);
  gUph = gPrefs.getUInt("uph", 0);
  gUpt = gPrefs.getUInt("upt", 0);
  gNeedCode = gPrefs.getBool("ncode", false);
  gPrefs.getString("rel", gRelease, sizeof(gRelease));
  gShow = gPrefs.getUChar("show", CM_NONE);
  gPrefs.getString("mnm", gMovedName, sizeof(gMovedName));
  gPrefs.getString("mto", gMovedTo, sizeof(gMovedTo));
  // the game here isn't the one the server has under gGame (START OVER, or the save erased): that one is let go (its
  // code still loads it anywhere), and this one gets a code of its own once it's chosen
  if (gGame[0] && gKpid != pet.gameId()) {
    if (!gRelease[0]) strncpy(gRelease, gGame, sizeof(gRelease) - 1);
    forgetGame();
    keep();
  }
  if (gShow != CM_NONE) {  // loaded here, or moved away, just before the restart: said now
    gView = CV_MESSAGE;
    gMsg = (CloudMsg)gShow;
    gShow = CM_NONE;
    gPrefs.putUChar("show", CM_NONE);
  }
  gWantState = gGame[0] != 0;  // still this device's? (it plays meanwhile)
  gSig = signature();
  gAvail = cloudNetConfigured();
}

// ----- what the screens read -----
bool cloudAvailable() { return gAvail; }
bool cloudOffline() { return gOffline; }
bool cloudBusy() { return gInFlight != OP_NONE; }
bool cloudWaiting() { return gLoading && gWaiting; }
bool cloudLoading() { return gLoading; }
const char *cloudLabel() { return gLabel; }
const char *cloudCode() { return gNeedCode ? "" : gCode; }
bool cloudSaved() { return gGame[0] && gUpt; }
bool cloudHasGame() { return gPet && !gPet->awaitingStarter(); }
const char *cloudMovedName() { return gMovedName; }
const char *cloudMovedTo() { return gMovedTo; }
CloudView cloudView() { return gView; }
CloudMsg cloudMessage() { return gMsg; }
static uint32_t utcNow() { return gNowUtc ? gNowUtc + (millis() - gNowAt) / 1000 : 0; }
uint32_t cloudSavedAgoS() {
  uint32_t n = utcNow();
  return n && gUpt && n > gUpt ? n - gUpt : 0;
}

// ----- requests -----
static bool start(Op op, const char *method, const char *path, const std::string &body) {
  if (!gAvail || gInFlight != OP_NONE) return false;
  if (!cloudNetStart(method, path, body, gTok)) return false;
  gInFlight = op;
  return true;
}
static std::string labelJson() { return std::string("\"label\":") + jq(gLabel); }
static std::string gamePath(const char *id, const char *tail = "") { return std::string("/v1/games/") + id + tail; }
// the save as it is now, and whether it changed since it was last sent. "" (no memory for it): nothing to send
static bool dirty(std::string &text) {
  text = gPet->exportText();
  return !text.empty() && TextPrefs::hash(text) != gUph;
}
static void startUpload(const std::string &text) {
  char b[24];
  snprintf(b, sizeof(b), "{\"gen\":%lu,", (unsigned long)gGen);
  gSent = text;
  if (start(OP_UPLOAD, "PUT", gamePath(gGame).c_str(), std::string(b) + "\"save\":" + jq(text.c_str()) + ",\"summary\":" + summaryJson(mySummary()) + "}"))
    gWantUpload = false;
}
static void startNew() {
  gSent = gPet->exportText();
  if (gSent.empty()) return;
  start(OP_NEW, "POST", "/v1/games", "{" + labelJson() + ",\"save\":" + jq(gSent.c_str()) + ",\"summary\":" + summaryJson(mySummary()) + "}");
}
static void startLoad() {
  char b[64];
  snprintf(b, sizeof(b), "{\"code\":\"%s\",\"v\":%d,", gTyped, SAVE_VERSION);
  if (start(OP_LOAD, "POST", "/v1/load", std::string(b) + labelJson() + "}")) gNextPoll = millis() + CLOUD_LOAD_POLL_MS;
}
static void show(CloudMsg m) {
  gView = CV_MESSAGE;
  gMsg = m;
}
// the screen that waits for its answer (a code on its way, NEW CODE): it has no X, so it always ends, in the answer, or
// in "No connection" when there's none (cloudNetDone()) or no request can even start (cloudLoop())
static void busy() {
  gView = CV_BUSY;
  gBusySince = millis();
}

// Another device loaded this game: this one goes back to the four starters (Fedor: "the other device should no longer
// have the original anymore and should go back to the first title screen with the 4 pokemon"), and says where it went
static void movedAway(const std::string &to) {
  monName(gMovedName, sizeof(gMovedName));
  strncpy(gMovedTo, to.c_str(), sizeof(gMovedTo) - 1);
  gMovedTo[sizeof(gMovedTo) - 1] = 0;
  forgetGame();
  gShow = CM_MOVED;
  keep();
  gPet->gameGone();  // as START OVER: the save and its kept ones gone (the language and sound stay)
  gView = CV_NONE;
  cloudRestart();
}

void cloudNetDone(int status, const std::string &body) {
  Op op = gInFlight;
  gInFlight = OP_NONE;
  if (status == 0) {
    gOffline = true;
    gNextTry = millis() + CLOUD_RETRY_MS;
    if (op == OP_STATE) gWantState = true;
    if (op == OP_UPLOAD) gWantUpload = true;
    if (op == OP_LOAD) {
      gLoading = gWaiting = false;
      show(CM_OFFLINE);
    }
    // NEW CODE with no answer said nothing and waited for good: no X, the requests failing a minute apart (Fedor's XL,
    // 2026-12-02, "stuck on save code screen"). It says so now. The new code is still asked for a minute later: the
    // server may have made it, and the old one then works no more
    if (op == OP_CODE && gView == CV_BUSY && !gLoading) show(CM_OFFLINE);  // (a load waiting behind it goes on)
    return;
  }
  gOffline = false;
  gLastContact = millis();
  long now = jint(body, "now");
  if (now > 0) {
    gNowUtc = (uint32_t)now;
    gNowAt = millis();
  }
  std::string err = jstr(body, "error");
  if (op == OP_LOAD) {
    if (status == 202) {  // the other device is sending its last minutes: ask again
      gWaiting = true;
      gNextPoll = millis() + CLOUD_LOAD_POLL_MS;
      return;
    }
    gLoading = gWaiting = false;
    if (status != 200) {
      show(status == 404 ? CM_BAD_CODE : err == "update_first" ? CM_UPDATE_FIRST : status == 429 ? CM_TOO_MANY : CM_FAILED);
      return;
    }
    std::string save = jstr(body, "save"), id = jstr(body, "game");
    if (id.size() != 16) {
      show(CM_FAILED);
      return;
    }
    Pet::ImportResult r = gPet->importText(save.data(), save.size());
    if (r != Pet::IMPORT_OK) {  // (the server has it for this device now; its code still loads it: typed again, here too)
      show(r == Pet::IMPORT_NEWER ? CM_UPDATE_FIRST : CM_FAILED);
      return;
    }
    if (gGame[0] && strcmp(gGame, id.c_str())) strncpy(gRelease, gGame, sizeof(gRelease) - 1);  // the one it played
    strncpy(gGame, id.c_str(), sizeof(gGame) - 1);
    gGame[16] = 0;
    gKpid = gPet->gameId();
    gGen = (uint32_t)jint(body, "gen", 1);
    gUph = TextPrefs::hash(save);
    gUpt = (uint32_t)jint(body, "saved_at", gNowUtc);
    gCode[0] = 0;
    gNeedCode = true;  // a new code, once it's in: the one typed stops working then
    gShow = CM_LOADED;
    keep();
    gView = CV_NONE;
    cloudRestart();  // the game starts again on it
    return;
  }
  if (status == 409 && err == "moved") {  // (any call about this game)
    movedAway(jstr(body, "to_label"));
    return;
  }
  if (status >= 500 || status == 429) {
    gNextTry = millis() + (status == 429 ? 30000UL : CLOUD_RETRY_MS);
    if (op == OP_STATE) gWantState = true;
    if (op == OP_UPLOAD) gWantUpload = true;
    if (op == OP_CODE && gView == CV_BUSY) show(CM_FAILED);
    if (op == OP_NEW && status == 429) gNextTry = millis() + 3600000UL;  // (too many new games from here today)
    return;
  }
  switch (op) {
    case OP_NEW:
      if (status == 200) {
        strncpy(gGame, jstr(body, "game").c_str(), sizeof(gGame) - 1);
        strncpy(gCode, jstr(body, "code").c_str(), sizeof(gCode) - 1);
        gKpid = gPet->gameId();
        gGen = (uint32_t)jint(body, "gen", 1);
        gUph = TextPrefs::hash(gSent);
        gUpt = gNowUtc;
        gNeedCode = false;
        keep();
      } else {
        gNextTry = millis() + CLOUD_RETRY_MS;
      }
      break;
    case OP_STATE:
      if (status == 404) {  // gone from the server: this game gets a new code
        forgetGame();
        keep();
      } else if (status == 200) {
        uint32_t g = (uint32_t)jint(body, "gen", gGen);
        if (g != gGen) {  // (an upload whose answer was lost: the server's is this one's)
          gGen = g;
          keep();
        }
        if (jbool(body, "pending")) gWantUpload = true;  // another device is loading it: its last minutes, now
      }
      break;
    case OP_UPLOAD:
      if (status == 200) {
        gGen = (uint32_t)jint(body, "gen", gGen + 1);
        gUph = TextPrefs::hash(gSent);
        gUpt = gNowUtc;
        keep();
        if (jbool(body, "released")) movedAway(jstr(body, "to_label"));  // it's on the device that was waiting now
      } else if (status == 409 && err == "stale") {
        gGen = (uint32_t)jint(body, "gen", gGen);  // its own upload whose answer was lost: go on from there
        gWantUpload = true;
      } else if (status == 404) {
        forgetGame();
        keep();
      }
      break;
    case OP_CODE:
      if (status == 200) {
        strncpy(gCode, jstr(body, "code").c_str(), sizeof(gCode) - 1);
        gNeedCode = false;
        keep();
      }
      if (gView == CV_BUSY) gView = CV_NONE;
      break;
    case OP_RELEASE:  // let go, or it wasn't this device's any more: either way, done
      gRelease[0] = 0;
      keep();
      break;
    default:
      break;
  }
}

void cloudLoop(uint32_t nowMs) {
  cloudNetPoll();
  if (gView == CV_BUSY && gInFlight == OP_NONE && !cloudNetReady() && nowMs - gBusySince >= CLOUD_BUSY_GIVE_UP_MS) {
    // waiting for a request that can't even start (no network): no waiting for good either. It was never sent, so
    // nothing's asked for later: a load stops, and NEW CODE keeps the code there is (one with none still gets its first)
    gLoading = gWaiting = false;
    if (gCode[0]) gNeedCode = false;
    show(CM_OFFLINE);
  }
  if (!gAvail || gInFlight != OP_NONE || !cloudNetReady()) return;
  if (gLoading) {  // the player's own: no waiting after a failure
    if ((int32_t)(nowMs - gNextPoll) >= 0) startLoad();
    return;
  }
  if ((int32_t)(nowMs - gNextTry) < 0) return;  // after no answer: a while before trying again
  if (gNeedCode && gGame[0]) {
    start(OP_CODE, "POST", gamePath(gGame, "/code").c_str(), "{}");
    return;
  }
  if (gRelease[0]) {
    start(OP_RELEASE, "POST", gamePath(gRelease, "/release").c_str(), "{}");
    return;
  }
  if (!cloudHasGame()) return;  // the four starters: nothing to keep yet
  if (!gGame[0]) {
    startNew();
    return;
  }
  if (gWantState) {
    if (start(OP_STATE, "GET", gamePath(gGame).c_str(), "")) gWantState = false;
    return;
  }
  uint32_t now = utcNow();
  uint32_t sig = signature();
  if (sig != gSig && (!now || now >= gUpt + CLOUD_UPLOAD_GAP_S)) {  // a SWAP, a RAISE, an evolution, a catch
    gSig = sig;
    gWantUpload = true;
  }
  if (gWantUpload || (now && now >= gUpt + CLOUD_UPLOAD_EVERY_S)) {
    std::string text;
    if (dirty(text)) startUpload(text);
    else {
      gWantUpload = false;
      if (now) gUpt = now;  // unchanged: nothing to send for another hour
    }
  }
}

// ----- the instant hand-over -----
const char *cloudPushId() { return gAvail ? gPush : ""; }
void cloudNudged() {
  if (!gAvail || !gGame[0]) return;
  gWantUpload = true;  // its latest, at once: the server hands it on with the answer
  gNextTry = 0;
}

// SHA-256 (FIPS 180-4), small and the same on every device: the push id above
void cloudSha256(const uint8_t *data, size_t len, uint8_t out[32]) {
  static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
  uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
  auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
  uint64_t bits = (uint64_t)len * 8;
  size_t total = ((len + 8) / 64 + 1) * 64;
  for (size_t off = 0; off < total; off += 64) {
    uint8_t blk[64];
    for (int i = 0; i < 64; i++) {
      size_t at = off + i;
      blk[i] = at < len ? data[at] : at == len ? 0x80 : at >= total - 8 ? (uint8_t)(bits >> (8 * (total - 1 - at))) : 0;
    }
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)blk[i * 4] << 24 | (uint32_t)blk[i * 4 + 1] << 16 | (uint32_t)blk[i * 4 + 2] << 8 | blk[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; i++) {
      uint32_t t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
      uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      k = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
    }
    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += k;
  }
  for (int i = 0; i < 8; i++)
    for (int j = 0; j < 4; j++) out[i * 4 + j] = (uint8_t)(h[i] >> (24 - 8 * j));
}

// ----- what the screens do -----
void cloudLoadGame() {
  gView = cloudHasGame() ? CV_REPLACE : CV_ENTER;
  gMsg = CM_NONE;
}
void cloudTypeCode() {
  gView = CV_ENTER;
  gMsg = CM_NONE;
}
void cloudReplaceYes() { cloudTypeCode(); }
void cloudEnterCode(const char *letters) {
  int n = 0;
  for (const char *p = letters; *p && n < CLOUD_CODE_LETTERS; p++) {
    char ch = *p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p;
    if (ch >= 'A' && ch <= 'Z') gTyped[n++] = ch;
  }
  gTyped[n] = 0;
  if (n != CLOUD_CODE_LETTERS) {
    show(CM_BAD_CODE);
    return;
  }
  char mine[CLOUD_CODE_LETTERS + 1];
  int m = 0;
  for (const char *p = gCode; *p && m < CLOUD_CODE_LETTERS; p++)
    if (*p >= 'A' && *p <= 'Z') mine[m++] = *p;
  mine[m] = 0;
  if (gGame[0] && !gNeedCode && !strcmp(mine, gTyped)) {  // this game's own: it's here already
    show(CM_ALREADY);
    return;
  }
  if (gInFlight != OP_NONE && !gLoading) {  // (another request first: the load goes after it)
    gLoading = true;
    gWaiting = false;
    gNextPoll = 0;
    busy();
    return;
  }
  gLoading = true;
  gWaiting = false;
  gNextPoll = 0;
  busy();
  if (cloudNetReady()) startLoad();
}
void cloudNewCode() {
  if (!gGame[0]) return;
  gNeedCode = true;  // (the old one goes as the new one comes)
  busy();
  gNextTry = 0;
}
void cloudClose() {
  if (gView == CV_BUSY) return;  // (waits for its answer)
  gView = CV_NONE;
  gMsg = CM_NONE;
}

// A touch after a minute without a word from the server asks if this game is still here (another device may have
// loaded it while this one couldn't be told). It plays on meanwhile
void cloudTouched() {
  if (!gAvail || !gGame[0]) return;
  uint32_t ms = millis();
  if (ms - gLastContact >= CLOUD_RECHECK_MS && ms - gLastAsk >= CLOUD_RECHECK_MS) {
    gLastAsk = ms;
    gWantState = true;
    gNextTry = 0;
  }
}
void cloudPause() {
  if (!gAvail || !gGame[0] || gInFlight != OP_NONE) return;
  uint32_t now = utcNow();
  if (now && now < gUpt + CLOUD_UPLOAD_GAP_S) return;
  std::string text;
  if (dirty(text)) startUpload(text);
}

void cloudTestReset() {
  gPrefs.begin(CLOUD_NS, false);
  gPrefs.clear();
  gPrefs.end();
  gAvail = false;
  forgetGame();
  gRelease[0] = gMovedName[0] = gMovedTo[0] = gTyped[0] = 0;
  gShow = CM_NONE;
  gInFlight = OP_NONE;
  gView = CV_NONE;
  gMsg = CM_NONE;
  gNowUtc = gNowAt = 0;
  gOffline = gWantState = gWantUpload = gLoading = gWaiting = false;
  gNextTry = gNextPoll = gLastContact = gLastAsk = gSig = gBusySince = 0;
}
