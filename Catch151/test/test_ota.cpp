// Wi-Fi updates: version order and reading update.json (ota.h).
#include "framework.h"
#include "shim/Arduino.h"
#include "../src/ota.h"

TEST(ota, versions_compare_number_by_number) {
  CHECK_EQ(otaVersionCmp("1.19", "1.18"), 1);
  CHECK_EQ(otaVersionCmp("1.18", "1.18"), 0);
  CHECK_EQ(otaVersionCmp("1.9", "1.10"), -1);   // not alphabetical
  CHECK_EQ(otaVersionCmp("2.0", "1.99"), 1);
  CHECK_EQ(otaVersionCmp("1.18-knomi", "1.18"), 0);
  CHECK_EQ(otaVersionCmp("1.18.1", "1.18"), 1);
}

TEST(ota, reads_update_json) {
  const char *j = "{\n  \"version\": \"1.19\",\n  \"sprites_size\": 1290000,\n  \"sprites_sha256\": \"ab12cd\"\n}\n";
  char v[16], sz[16], sha[65];
  CHECK(otaJsonField(j, "version", v, sizeof(v)));
  CHECK(strcmp(v, "1.19") == 0);
  CHECK(otaJsonField(j, "sprites_size", sz, sizeof(sz)));
  CHECK(strcmp(sz, "1290000") == 0);
  CHECK(otaJsonField(j, "sprites_sha256", sha, sizeof(sha)));
  CHECK(strcmp(sha, "ab12cd") == 0);
}

TEST(ota, missing_or_too_long_is_refused) {
  const char *j = "{\"version\":\"1.19\",\"sprites\":\"x\"}";
  char v[4];
  CHECK(!otaJsonField(j, "sprites_size", v, sizeof(v)));  // "sprites" is not "sprites_size"
  CHECK(!otaJsonField(j, "version", v, sizeof(v)));       // "1.19" + 0 doesn't fit in 4
  CHECK(!otaJsonField("<html>404</html>", "version", v, sizeof(v)));
}

TEST(ota, auto_update_waits_for_an_idle_knomi_by_day) {
  CHECK_MSG(otaAutoNow(true, false, false, 9), "idle, awake, by day: now");
  CHECK_MSG(!otaAutoNow(false, false, false, 9), "not while someone's using it");
  CHECK_MSG(!otaAutoNow(true, true, false, 9), "not with something a restart would lose");
  CHECK_MSG(!otaAutoNow(true, false, false, 6) && otaAutoNow(true, false, false, 7) && otaAutoNow(true, false, false, 19) &&
            !otaAutoNow(true, false, false, 20), "awake: 7:00 to 19:59");
  CHECK_MSG(otaAutoNow(true, false, true, 12), "the light left off all day no longer holds it off for good");
  CHECK_MSG(!otaAutoNow(true, false, true, 9) && otaAutoNow(true, false, true, 10) && otaAutoNow(true, false, true, 17) &&
            !otaAutoNow(true, false, true, 18), "asleep: 10:00 to 17:59 only");
  CHECK_MSG(!otaAutoNow(true, false, true, 2) && !otaAutoNow(true, false, false, 23), "never at night");
}

// signed updates (ota.h): update.json.sig is the signature in hex, read back to its bytes; anything else gives none
TEST(ota, signature_hex_read_back) {
  uint8_t b[OTA_SIG_MAX];
  CHECK_EQ(otaHexBytes("3045022100ff\n", b, sizeof(b)), (size_t)6);
  CHECK(b[0] == 0x30 && b[1] == 0x45 && b[5] == 0xff);
  CHECK_EQ(otaHexBytes("  A0b1 \r\n", b, sizeof(b)), (size_t)2);
  CHECK(b[0] == 0xa0 && b[1] == 0xb1);
  CHECK_EQ(otaHexBytes("30450", b, sizeof(b)), (size_t)0);          // cut in half
  CHECK_EQ(otaHexBytes("30zz", b, sizeof(b)), (size_t)0);           // not hex
  CHECK_EQ(otaHexBytes("3045 0221", b, sizeof(b)), (size_t)0);      // two of them
  CHECK_EQ(otaHexBytes("<html>404</html>", b, sizeof(b)), (size_t)0);
  CHECK_EQ(otaHexBytes("", b, sizeof(b)), (size_t)0);
  CHECK_EQ(otaHexBytes("000102", b, 2), (size_t)0);                 // doesn't fit
}

// the update.json a release signs names its firmware: read as the other fields
TEST(ota, reads_the_firmware_fields) {
  const char *j = "{\n  \"version\": \"2.2.23\",\n  \"firmware_size\": 2187952,\n  \"firmware_sha256\": \"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\",\n  \"sprites_size\": 2512731,\n  \"sprites_sha256\": \"69ed\"\n}\n";
  char sz[16], sha[65], ssz[16];
  CHECK(otaJsonField(j, "firmware_size", sz, sizeof(sz)) && strcmp(sz, "2187952") == 0);
  CHECK(otaJsonField(j, "firmware_sha256", sha, sizeof(sha)) && strlen(sha) == 64);
  CHECK(otaJsonField(j, "sprites_size", ssz, sizeof(ssz)) && strcmp(ssz, "2512731") == 0);
}

// a release that didn't start: the firmware put back is older than the one tried, which then goes in only by hand
TEST(ota, a_release_that_didnt_start_isnt_put_in_again_by_itself) {
  CHECK_MSG(otaTriedFailed("2.2.24", "2.2.23"), "2.2.24 tried, 2.2.23 running: it rolled back");
  CHECK_MSG(!otaTriedFailed("2.2.24", "2.2.24"), "the one tried is running");
  CHECK_MSG(!otaTriedFailed("", "2.2.23") && !otaTriedFailed(nullptr, "2.2.23"), "nothing tried");
  CHECK_MSG(!otaTriedFailed("2.2.23", "2.2.24"), "flashed past it by USB");
  CHECK_MSG(!otaByItselfOk("2.2.24", "2.2.24"), "the one that didn't start: by hand only");
  CHECK_MSG(otaByItselfOk("2.2.25", "2.2.24"), "a newer one: as usual");
  CHECK_MSG(otaByItselfOk("2.2.24", "") && otaByItselfOk("2.2.24", nullptr), "none bad");
}
