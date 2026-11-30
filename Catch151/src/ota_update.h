#pragma once
#include <stdint.h>
// Wi-Fi updates (Knomi and XL): reads update.json from the web installer's site, checks its signature (ota.h), and
// installs the new firmware in the other app slot, plus the sprites if they changed. The save (NVS) is never
// touched. A new firmware that doesn't reach otaConfirmBoot() is rolled back on the next boot, and then not
// installed by itself again (otaBoot(), otaAutoOk()). Elsewhere these are stubs that do nothing.

enum OtaState : uint8_t { OTA_IDLE, OTA_LATEST, OTA_AVAILABLE, OTA_FAILED };
typedef void (*OtaProgressCb)(uint8_t pct);

OtaState otaState();
const char *otaNewVersion();
bool otaCheck(const char *current);  // blocking (1-3 s); false if the site couldn't be read
bool otaInstall(OtaProgressCb cb);   // blocking; on success it restarts and never returns
bool otaAutoOk();                    // may what was found go in by itself? Not a version that didn't start here
void otaBoot(const char *current);   // at boot: did the last firmware installed start? (before any check)
void otaConfirmBoot();               // the running firmware works: no rollback
bool otaSignatureSelfTest();         // the console's OTASIGTEST: the signature check right on this board?
// The XL: true while an update writes what it downloaded into flash. Its screen can't be refilled then (ws21_hal.h), so
// the progress is drawn alike on every row (Catch151.ino drawUpdateProgress()). Elsewhere always false
bool otaWritingFlash();
// The XL's console OTAWIPETEST: the running firmware copied into memory, then written over the other app slot behind
// that screen, as an update writes. The slot that boots is never changed. false if it couldn't (no room, a write)
bool otaWipeTest(OtaProgressCb cb);
