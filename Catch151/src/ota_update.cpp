#include "ota_update.h"

// (the Waveshare 2.1, Catch 151 XL, reads its own update channel, OTA_BASE_URL_XL: the Knomi's firmware would not
// drive its screen. docs/WAVESHARE_21.md)
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Preferences.h>
#include <NetworkClientSecure.h>
#include <esp_partition.h>
#include <esp_ota_ops.h>
#include "rtcbat.h"  // clockWifiSignOff()
#include <mbedtls/sha256.h>
#include <mbedtls/pk.h>
#include "ota.h"
#include "ota_roots.h"
#include "update_key.h"  // the key the updates are signed with (ota.h: signed updates)
#include "buddy_net.h"

static OtaState state = OTA_IDLE;
static char newVer[16] = "", spritesSha[65] = "", fwSha[65] = "";
static uint32_t spritesSize = 0, fwSize = 0;
static bool fwNewer = false, spritesStale = false;
static uint8_t buf[4096];  // one flash sector: sprite reads, writes and the held-back header
#ifdef BOARD_WS21
static const char *gBase = OTA_BASE_URL_XL;  // the XL's own channel, and only it
#else
static const char *gBase = OTA_BASE_URL;
#endif
// what was installed before the restart into it, and a version that didn't start here (ota.h otaTriedFailed())
static char gTried[16] = "", gBad[16] = "";
static const char *gRunning = "";

// The buddy relay's TLS connection closed while an update talks to the site: two at once don't
// fit in memory (1.22 on a Knomi: 111 KB free before the relay, 66 KB after, http -1)
struct RelayHold {
  RelayHold() { buddyNetRelayHold(true); }
  ~RelayHold() { buddyNetRelayHold(false); }
};

OtaState otaState() { return state; }
const char *otaNewVersion() { return newVer; }
bool otaAutoOk() { return !fwNewer || otaByItselfOk(newVer, gBad); }

// the core marks every firmware good at boot unless this says to wait: we confirm it
// ourselves once it has run for a while (otaConfirmBoot), so a broken update rolls back.
// extern "C": the core's weak default is a C function (esp32-hal-misc.c), which a C++ one doesn't replace. Until 2.2.23
// it didn't, and every update was marked good as it started, before any of the game ran (found on the XL, 2026-11-28).
// tools/check_board_elf.sh fails a board build that links the core's
extern "C" bool verifyRollbackLater() { return true; }

static void otaPut(const char *key, const char *v) {
  Preferences p;
  p.begin("ota", false);
  if (v && v[0]) p.putString(key, v);
  else p.remove(key);
  p.end();
}

// at boot: a firmware installed before the restart, and an older one running now, it didn't start (rolled back)
void otaBoot(const char *current) {
  gRunning = current;
  Preferences p;
  p.begin("ota", false);  // (read-write: read-only, a namespace not made yet logs an error at each boot)
  if (p.isKey("tried")) p.getString("tried", gTried, sizeof(gTried));
  if (p.isKey("bad")) p.getString("bad", gBad, sizeof(gBad));
  p.end();
  if (otaTriedFailed(gTried, current)) {
    Serial.printf("ota: %s didn't start here, back on %s: it isn't installed by itself again (Settings can, by hand)\n", gTried, current);
    snprintf(gBad, sizeof(gBad), "%s", gTried);
    otaPut("bad", gBad);
    gTried[0] = 0;
    otaPut("tried", nullptr);
  } else if (gBad[0]) {
    Serial.printf("ota: %s didn't start here before: it goes in only by hand\n", gBad);
  }
}

void otaConfirmBoot() {
  esp_ota_img_states_t st;
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("ota: new firmware confirmed");
  }
  // it started: nothing to undo. One that didn't start before and was put in by hand works now
  if (gTried[0] && otaVersionCmp(gTried, gRunning) == 0) gTried[0] = 0, otaPut("tried", nullptr);
  if (gBad[0] && otaVersionCmp(gBad, gRunning) <= 0) gBad[0] = 0, otaPut("bad", nullptr);
}

static const esp_partition_t *spritesPart() {
  return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "ffat");
}

static void toHex(const uint8_t *d, char *out) {
  for (int i = 0; i < 32; i++) sprintf(out + i * 2, "%02x", d[i]);
}

// do the sprites in flash match the site's? (sha256 of the first sprites_size bytes, ~0.5 s)
static bool spritesMatch() {
  const esp_partition_t *p = spritesPart();
  if (!p || !spritesSize || spritesSize > p->size) return false;
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  for (uint32_t off = 0; off < spritesSize; off += sizeof(buf)) {
    uint32_t n = spritesSize - off < sizeof(buf) ? spritesSize - off : sizeof(buf);
    if (esp_partition_read(p, off, buf, n) != ESP_OK) { mbedtls_sha256_free(&ctx); return false; }
    mbedtls_sha256_update(&ctx, buf, n);
  }
  uint8_t sum[32];
  char hex[65];
  mbedtls_sha256_finish(&ctx, sum);
  mbedtls_sha256_free(&ctx);
  toHex(sum, hex);
  return strcmp(hex, spritesSha) == 0;
}

// update.json's signature (ota.h): ECDSA P-256 over its sha256, by the key in update_key.h
static bool signedRight(const String &body, const String &sigHex) {
  uint8_t sig[OTA_SIG_MAX], sum[32], spki[sizeof(OTA_SPKI_HEAD) + sizeof(UPDATE_PUBLIC_KEY)];
  const size_t sigLen = otaHexBytes(sigHex.c_str(), sig, sizeof(sig));
  if (!sigLen) return false;
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  mbedtls_sha256_update(&ctx, (const uint8_t *)body.c_str(), body.length());
  mbedtls_sha256_finish(&ctx, sum);
  mbedtls_sha256_free(&ctx);
  memcpy(spki, OTA_SPKI_HEAD, sizeof(OTA_SPKI_HEAD));
  memcpy(spki + sizeof(OTA_SPKI_HEAD), UPDATE_PUBLIC_KEY, sizeof(UPDATE_PUBLIC_KEY));
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int r = mbedtls_pk_parse_public_key(&pk, spki, sizeof(spki));
  if (r == 0) r = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, sum, sizeof(sum), sig, sigLen);
  mbedtls_pk_free(&pk);
  if (r) Serial.printf("ota: update.json's signature didn't check out (-0x%04x)\n", -r);
  return r == 0;
}

// The console's OTASIGTEST: the check above, on this board, against a message the release key signed (2026-11-28, with
// openssl, as tools/sign_update_json.sh signs), and against that message with a letter changed: true if the first
// checks out and the second doesn't. A board whose check was wrong would take no update again, so a release that
// changes it is tried on a board by USB first
bool otaSignatureSelfTest() {
  static const char MSG[] = "Catch 151: signed updates, the self-test (OTASIGTEST)";
  static const char SIG[] = "3045022100d0891a3cee3b3b0ff0d9bb47ec90ad48b70da1748637dd91e10a08ef1bed7954"
                            "02203d2640c1cee89cb5b4530e5263de32af562cc92b29e496416ee6d9c0af5e1c81";
  String good(MSG), bad(MSG);
  bad.setCharAt(0, 'K');
  const bool ok = signedRight(good, String(SIG));
  Serial.println("ota: (a changed message, which mustn't check out:)");
  return ok && !signedRight(bad, String(SIG));
}

// a small text file from the site: false if it didn't come
static bool getText(NetworkClientSecure &client, const String &url, String &out) {
  HTTPClient http;
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) return false;
  const int code = http.GET();
  if (code == 200) out = http.getString();
  http.end();
  return code == 200;
}

bool otaCheck(const char *current) {
  if (WiFi.status() != WL_CONNECTED) {
    state = OTA_FAILED;
    return false;
  }
  RelayHold hold;
  NetworkClientSecure client;
  client.setCACert(OTA_ROOTS);
  // Catch 151's site, redirects followed in case it moves again (the XL: its own channel), and the signature beside it
  String body, sig;
  const bool got = getText(client, String(gBase) + "update.json", body);
  char sz[16], fsz[16];
  if (!got || !otaJsonField(body.c_str(), "version", newVer, sizeof(newVer)) ||
      !otaJsonField(body.c_str(), "sprites_size", sz, sizeof(sz)) ||
      !otaJsonField(body.c_str(), "sprites_sha256", spritesSha, sizeof(spritesSha))) {
    Serial.println("ota: couldn't read update.json");
    newVer[0] = 0;
    state = OTA_FAILED;
    return false;
  }
  // signed by the release machine's key, or nothing is taken (ota.h)
  if (!getText(client, String(gBase) + OTA_SIG_URL, sig) || !signedRight(body, sig)) {
    Serial.printf("ota: update.json (v%s) isn't signed right: nothing taken\n", newVer);
    newVer[0] = 0;
    state = OTA_FAILED;
    return false;
  }
#ifdef BOARD_WS21
  char board[8];
  if (!otaJsonField(body.c_str(), "board", board, sizeof(board)) || strcmp(board, OTA_BOARD_XL) != 0) {
    Serial.println("ota: that update.json isn't the XL's: nothing taken");
    state = OTA_FAILED;
    return false;
  }
#else
  // the Knomi's has no "board"; one that names a board is another board's (the XL's: it would take its firmware)
  char board[16];
  if (otaJsonField(body.c_str(), "board", board, sizeof(board)) && strcmp(board, "knomi") != 0) {
    Serial.printf("ota: that update.json is for board \"%s\": nothing taken\n", board);
    state = OTA_FAILED;
    return false;
  }
#endif
  spritesSize = strtoul(sz, nullptr, 10);
  fwNewer = otaVersionCmp(newVer, current) > 0;
  if (fwNewer && (!otaJsonField(body.c_str(), "firmware_size", fsz, sizeof(fsz)) ||
                  !otaJsonField(body.c_str(), "firmware_sha256", fwSha, sizeof(fwSha)) || strlen(fwSha) != 64)) {
    Serial.printf("ota: update.json (v%s) doesn't say which firmware: nothing taken\n", newVer);
    state = OTA_FAILED;
    return false;
  }
  fwSize = fwNewer ? strtoul(fsz, nullptr, 10) : 0;
  // also repairs sprites left half-written by a cut update. Only from a site at least as new as this firmware: a board
  // flashed ahead of the site has newer sprites than it (2026-11-28: the same sprites today, so nothing has happened yet)
  spritesStale = otaVersionCmp(newVer, current) >= 0 && !spritesMatch();
  state = fwNewer || spritesStale ? OTA_AVAILABLE : OTA_LATEST;
  Serial.printf("ota: site v%s (signed), running v%s, sprites %s%s\n", newVer, current, spritesStale ? "differ" : "match",
                fwNewer && !otaByItselfOk(newVer, gBad) ? ", and it didn't start here before: by hand only" : "");
  return true;
}

// Downloads firmware.bin into the other app slot, its sha256 worked out as it comes: only if all of it came and it's
// the one update.json was signed with does it become the slot that boots (Update.end()). Else nothing has changed
static bool writeFirmware(OtaProgressCb cb, uint8_t from, uint8_t to) {
  if (!fwSize) return false;
  NetworkClientSecure client;
  client.setCACert(OTA_ROOTS);
  HTTPClient http;
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, String(gBase) + "firmware/firmware.bin")) return false;
  bool ok = false;
  const char *why = "the download";
  const int code = http.GET();
  if (code == 200 && (uint32_t)http.getSize() == fwSize && Update.begin(fwSize, U_FLASH)) {
    NetworkClient *s = http.getStreamPtr();
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0);
    uint32_t got = 0, last = millis();
    ok = true;
    while (ok && got < fwSize) {
      const uint32_t want = fwSize - got < sizeof(buf) ? fwSize - got : sizeof(buf);
      const size_t n = s->readBytes(buf, want);
      if (!n) {
        if (millis() - last > 15000) ok = false;
        continue;
      }
      last = millis();
      mbedtls_sha256_update(&ctx, buf, n);
      if (Update.write(buf, n) != n) ok = false, why = "writing it";
      got += n;
      if (cb) cb(from + (uint32_t)(to - from) * got / fwSize);
    }
    uint8_t sum[32];
    char hex[65];
    mbedtls_sha256_finish(&ctx, sum);
    mbedtls_sha256_free(&ctx);
    toHex(sum, hex);
    if (ok && strcmp(hex, fwSha) != 0) ok = false, why = "its sha256 (not the one signed for)";
    if (ok) {
      ok = Update.end();  // (the core checks the image too, then makes it the slot that boots)
      if (!ok) why = Update.errorString();
    } else {
      Update.abort();
    }
  } else if (code == 200) {
    why = (uint32_t)http.getSize() != fwSize ? "its size (not the one signed for)" : "no room for it";
  }
  http.end();
  if (ok) Serial.println("ota: firmware written");
  else Serial.printf("ota: firmware FAILED (http %d): %s\n", code, why);
  return ok;
}

// Downloads sprites.bin over the sprites partition. The first sector (with the "TPKZ" magic)
// is written last and only if the whole file arrived with the right sha256: a cut download
// leaves no valid header, so the game just runs without sprites until the next update.
static bool writeSprites(OtaProgressCb cb, uint8_t from, uint8_t to) {
  const esp_partition_t *p = spritesPart();
  // (V2: the partition's last 64 KB hold the Lv 100 Club's kept Pokemon, pet.cpp: the sprites never reach them)
  if (!p || p->size < 0x10000 || spritesSize > p->size - 0x10000) return false;
  NetworkClientSecure client;
  client.setCACert(OTA_ROOTS);
  HTTPClient http;
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, String(gBase) + "firmware/sprites.bin")) return false;
  bool ok = false;
  if (http.GET() == 200 && (uint32_t)http.getSize() == spritesSize) {
    uint32_t span = (spritesSize + 4095) & ~4095UL;
    static uint8_t head[4096];
    if (esp_partition_erase_range(p, 0, span) == ESP_OK) {
      NetworkClient *s = http.getStreamPtr();
      mbedtls_sha256_context ctx;
      mbedtls_sha256_init(&ctx);
      mbedtls_sha256_starts(&ctx, 0);
      uint32_t got = 0, last = millis();
      ok = true;
      while (ok && got < spritesSize) {
        uint32_t want = spritesSize - got < sizeof(buf) ? spritesSize - got : sizeof(buf);
        size_t n = s->readBytes(buf, want);
        if (!n) {
          if (millis() - last > 15000) ok = false;
          continue;
        }
        last = millis();
        mbedtls_sha256_update(&ctx, buf, n);
        // the header sector is held back; everything else goes straight to flash
        uint32_t off = got;
        const uint8_t *src = buf;
        size_t left = n;
        if (off < sizeof(head)) {
          size_t h = sizeof(head) - off < left ? sizeof(head) - off : left;
          memcpy(head + off, src, h);
          off += h;
          src += h;
          left -= h;
        }
        if (left && esp_partition_write(p, off, src, left) != ESP_OK) ok = false;
        got += n;
        if (cb) cb(from + (uint32_t)(to - from) * got / spritesSize);
      }
      uint8_t sum[32];
      char hex[65];
      mbedtls_sha256_finish(&ctx, sum);
      mbedtls_sha256_free(&ctx);
      toHex(sum, hex);
      ok = ok && strcmp(hex, spritesSha) == 0;
      uint32_t headLen = spritesSize < sizeof(head) ? spritesSize : sizeof(head);
      if (ok) ok = esp_partition_write(p, 0, head, headLen) == ESP_OK;
    }
  }
  http.end();
  Serial.printf("ota: sprites %s\n", ok ? "written" : "FAILED");
  return ok;
}

bool otaInstall(OtaProgressCb cb) {
  if (state != OTA_AVAILABLE || WiFi.status() != WL_CONNECTED) return false;
  RelayHold hold;
  bool both = fwNewer && spritesStale;
  if (cb) cb(0);
  // firmware first: if it fails nothing has changed. It only becomes the boot slot once complete and the one signed for
  if (fwNewer) {
    if (!writeFirmware(cb, 0, both ? 70 : 100)) {
      state = OTA_FAILED;
      return false;
    }
    // noted, so if it doesn't start the firmware put back says so, and doesn't install it by itself again (otaBoot())
    snprintf(gTried, sizeof(gTried), "%s", newVer);
    otaPut("tried", gTried);
  }
  if (spritesStale && !writeSprites(cb, both ? 70 : 0, 100)) {
    // a new firmware is already in place: restart into it anyway, the next check repairs the sprites
    if (!fwNewer) {
      state = OTA_FAILED;
      return false;
    }
  }
  if (cb) cb(100);
  Serial.println("ota: restarting");
  clockWifiSignOff();  // (so the router takes it straight back: rtcbat.cpp)
  delay(300);
  ESP.restart();
  return true;
}

#else

OtaState otaState() { return OTA_IDLE; }
const char *otaNewVersion() { return ""; }
bool otaAutoOk() { return true; }
bool otaCheck(const char *) { return false; }
bool otaInstall(OtaProgressCb) { return false; }
void otaBoot(const char *) {}
void otaConfirmBoot() {}
bool otaSignatureSelfTest() { return false; }

#endif
