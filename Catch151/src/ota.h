#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Wi-Fi updates: the pure parts (tested on the PC). The Knomi reads update.json from the web
// installer's site, written by tools/build_knomi_web.sh, and its signature (below):
//   {"version": "2.2.23", "firmware_size": 2187952, "firmware_sha256": "cd34...", "sprites_size": 1290000,
//    "sprites_sha256": "ab12..."}
// Catch 151's own site (2.2.0 on). The old one (PokeKnomiGochi/) keeps a frozen copy of 2.2.0 for the Knomis that hadn't
// moved yet when the repo was renamed (Fedor: "Catch151 is the new game name"); unsigned, nothing is taken from it now
#define OTA_BASE_URL "https://fedorsosnin.github.io/Catch151/"
// Catch 151 XL (the Waveshare 2.1) has its own: the Knomi's firmware doesn't drive its screen, nor the XL's the
// Knomi's. Its update.json also says "board": "xl", and the XL takes nothing that doesn't (tools/build_xl_web.sh)
#define OTA_BASE_URL_XL "https://fedorsosnin.github.io/Catch151/xl/"
#define OTA_BOARD_XL "xl"
#define OTA_CHECK_EVERY_MS (24UL * 60 * 60 * 1000)  // the automatic check: once a day
#define OTA_FIRST_CHECK_MS (2UL * 60 * 1000)        // and the first, 2 minutes after boot
#define OTA_CHECK_V2_MS (60UL * 60 * 1000)           // V2: every hour, so a release made overnight is in by morning

// "1.19" > "1.18", "1.9" < "1.10": compares number by number. -1, 0 or 1.
inline int otaVersionCmp(const char *a, const char *b) {
  while (*a || *b) {
    long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
    if (x != y) return x < y ? -1 : 1;
    while (*a && *a != '.') a++;  // a suffix like "-knomi" doesn't count
    while (*b && *b != '.') b++;
    if (*a == '.') a++;
    if (*b == '.') b++;
  }
  return 0;
}

// the value of "key" in a flat JSON object, as text (strings without their quotes). false if missing.
inline bool otaJsonField(const char *json, const char *key, char *out, size_t n) {
  if (!n) return false;
  size_t kl = strlen(key);
  for (const char *p = strchr(json, '"'); p; p = strchr(p + 1, '"')) {
    if (strncmp(p + 1, key, kl) != 0 || p[kl + 1] != '"') continue;
    p += kl + 2;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != ':') return false;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    bool quoted = *p == '"';
    if (quoted) p++;
    size_t i = 0;
    while (*p && (quoted ? *p != '"' : (*p != ',' && *p != '}' && *p != ' ' && *p != '\n' && *p != '\r'))) {
      if (i + 1 >= n) return false;  // doesn't fit: better nothing than a cut value
      out[i++] = *p++;
    }
    if (quoted && *p != '"') return false;
    out[i] = 0;
    return i > 0;
  }
  return false;
}

// Signed updates (2.2.23 on). Beside update.json, update.json.sig holds its signature in hex: ECDSA P-256 over
// SHA-256, DER, by the key that signs the Mac and Windows updates (update_key.h, tools/sign_update.sh, made by
// tools/build_knomi_web.sh and build_xl_web.sh). A board takes nothing from an update.json whose signature doesn't
// check out. It names the firmware's size and sha256 ("firmware_size", "firmware_sha256"), and the sprites' as before:
// the firmware written becomes the one that boots only if it's the one signed for, and the sprites the same. Whoever
// serves the site (or gets between), only the release machine's key can put a firmware or sprites on a board
#define OTA_SIG_URL "update.json.sig"
#define OTA_SIG_MAX 80  // (a P-256 signature in DER: 70 to 72 bytes)
// hex to bytes (white space round it allowed): how many, 0 if it isn't hex, is cut, or doesn't fit
inline size_t otaHexBytes(const char *hex, uint8_t *out, size_t cap) {
  auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
  while (*hex == ' ' || *hex == '\n' || *hex == '\r' || *hex == '\t') hex++;
  size_t n = 0;
  while (*hex && *hex != ' ' && *hex != '\n' && *hex != '\r' && *hex != '\t') {
    const int a = nib(hex[0]), b = hex[1] ? nib(hex[1]) : -1;
    if (a < 0 || b < 0 || n >= cap) return 0;
    out[n++] = (uint8_t)(a << 4 | b);
    hex += 2;
  }
  while (*hex == ' ' || *hex == '\n' || *hex == '\r' || *hex == '\t') hex++;
  return *hex ? 0 : n;
}
// the public key as mbedTLS reads it (a SubjectPublicKeyInfo): this, then update_key.h's 65 bytes (0x04, X, Y)
static const uint8_t OTA_SPKI_HEAD[26] = { 0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01,
                                           0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00 };

// A release that doesn't start: the bootloader puts back the firmware from before (the new one never reached
// otaConfirmBoot()), and the hourly check would install the new one again, and again. So the version installed is noted
// before the restart into it ("tried"), and an older one running after means it didn't start here ("bad"): it doesn't
// go in by itself again, only from Settings by hand, and a newer one goes in as usual
inline bool otaTriedFailed(const char *tried, const char *running) { return tried && tried[0] && otaVersionCmp(tried, running) > 0; }
inline bool otaByItselfOk(const char *found, const char *bad) { return !bad || !bad[0] || otaVersionCmp(found, bad) != 0; }

// V2's auto-update: may the version found go in by itself now? The sketch says what's going on:
//   idle: the screen dimmed or off (nobody's using it)     busy: something a restart would lose is under way
//   asleep: the pet's light is off                         hour: the local hour, 0..23
// Any screen will do, not only the home screen: menus stay open when left alone, so a Knomi left on Settings (where
// it shows the update) never got it. By day only, as the restart lights the screen; with the light left off (only
// the light wakes the pet, so it can sleep all day) only in the middle of the day, when no bedroom is dark.
inline bool otaAutoNow(bool idle, bool busy, bool asleep, int hour) {
  if (!idle || busy) return false;
  return asleep ? hour >= 10 && hour < 18 : hour >= 7 && hour < 20;
}
