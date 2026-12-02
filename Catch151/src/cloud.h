// Save codes: every game has a code of three words (LAKE MOON FISH), on Settings' Save Code page (relay/SAVES.md has
// the server and why it's built this way).
//
// The device playing a game keeps its save on the server: about once an hour, when it closes or sleeps, right after a
// SWAP, a RAISE, an evolution or a catch, and at once when another device asks for it (through the relay). Typing the
// code on another device (LOAD A GAME: Settings, or the first screen's four starters) loads the game there: that device
// takes the save (Pet::importText) and restarts on it, and the game gets a new code. The first device goes back to the
// four starters when it hears (at once if it's online). So the code is the game's cloud save and its way to another
// device in one: it works until it's used, however long that takes. No accounts, no passwords, nothing personal.
//
// Everything here runs on the game's thread and never blocks: it asks the platform for one HTTPS request at a time
// (cloudNetStart) and is told the answer (cloudNetDone). The screens are cloud_v2.h's; what they show comes from here.
#pragma once
#include <stdint.h>
#include <string>
class Pet;

#define CLOUD_LABEL_MAX 16         // "Knomi 5C94", "Mac 1A2B", "Windows 77C0", "Web 9E3D", "XL 3F0A"
#define CLOUD_CODE_LETTERS 12      // a code: three words of four letters (savecode_words.h)
#define CLOUD_CODE_MAX 15          // ...shown with a space between the words
#define CLOUD_UPLOAD_EVERY_S 3600  // the hourly upload, if the save changed
#define CLOUD_UPLOAD_GAP_S 30      // ...and never closer than this (closing, sleeping, a SWAP)
#define CLOUD_LOAD_POLL_MS 2000    // a load waiting for the other device's last minutes asks again after this
#define CLOUD_RETRY_MS 60000UL     // a request that got no answer, tried again after this
#define CLOUD_BUSY_GIVE_UP_MS 20000UL  // a code or NEW CODE waiting this long for a network to send it on: "No connection"
#define CLOUD_RECHECK_MS 60000UL   // a touch after this long without a word from the server: is this game still here?
                                   // (the relay's nudge says at once; this is for when it couldn't)

// a game's Pokemon in a line, for the server's summary
struct CloudSummary {
  int16_t dex = -1;   // -1: none yet (an egg)
  uint8_t lv = 0;
  uint8_t caught = 0; // the Pokedex's count
  bool shiny = false;
  uint8_t ver = 0;    // the save's version (SAVE_VERSION) on the device that sent it
  char nick[16] = "";
};

// what's on screen of the save code's (cloud_v2.h draws it)
enum CloudView : uint8_t {
  CV_NONE,
  CV_ENTER,    // typing a code (the keyboard)
  CV_REPLACE,  // LOAD A GAME on a device with a game: "Load another game here?"
  CV_BUSY,     // a code on its way, or NEW CODE
  CV_MESSAGE,  // a result: loaded, moved away, a code that didn't work...
};

// what a CV_MESSAGE says (cloud_v2.h has the words)
enum CloudMsg : uint8_t {
  CM_NONE, CM_LOADED, CM_MOVED, CM_BAD_CODE, CM_ALREADY, CM_TOO_MANY, CM_OFFLINE, CM_UPDATE_FIRST, CM_FAILED,
};

void cloudBegin(Pet &pet, const char *platform, uint32_t deviceId);  // after the save is loaded
void cloudLoop(uint32_t nowMs);  // every pass of the loop
bool cloudAvailable();           // false: this copy has no server (a test copy without one)
bool cloudOffline();             // the last request got no answer
bool cloudBusy();                // a request is on its way
bool cloudWaiting();             // a load is waiting for the other device's last minutes
bool cloudLoading();             // a code typed is on its way (else CV_BUSY is NEW CODE's)
const char *cloudLabel();        // this device's name ("Mac 1A2B")
const char *cloudCode();         // this game's code, "LAKE MOON FISH" ("" until the server gave it one)
bool cloudSaved();               // the server has this game's save
uint32_t cloudSavedAgoS();       // how long ago it was last saved there (0: just now, or not known)
const char *cloudMovedName();    // CM_MOVED: the Pokemon that went...
const char *cloudMovedTo();      // ...and where ("" if not known)
bool cloudHasGame();             // this device plays a game (not the four starters' first screen)

// what the screens do
CloudView cloudView();
CloudMsg cloudMessage();
void cloudLoadGame();             // LOAD A GAME: asks first on a device with a game, then the keyboard
void cloudTypeCode();             // the keyboard
void cloudReplaceYes();           // CV_REPLACE: LOAD
void cloudEnterCode(const char *letters);  // the keyboard's OK: 12 letters
void cloudNewCode();              // NEW CODE: the old one stops working
void cloudClose();                // the X, OK, CANCEL: back to what was under it

// the instant hand-over: the relay's connection carries this device's push id (the first 16 hex of its token's
// SHA-256, as the server works it out), and a BM_CLOUD from the relay means another device is loading this game: its
// last minutes go now
const char *cloudPushId();        // "" without a server
void cloudNudged();
void cloudSha256(const uint8_t *data, size_t len, uint8_t out[32]);  // (and the tests)

// what the game tells it
void cloudTouched();              // a tap while playing: after a quiet minute, is this game still here?
void cloudPause();                // closing, sleeping, hidden, the screen off: upload now if it changed

// ----- the platform's side -----
// One request at a time: method, path ("/v1/load"), JSON body ("" for none), the device's token as 64 hex
// characters. false: it can't start one now (no network yet, or one is running); it's asked again later.
bool cloudNetStart(const char *method, const char *path, const std::string &body, const char *token);
bool cloudNetReady();             // a network to try (a board's Wi-Fi up; a computer always)
void cloudNetPoll();              // a board: hands a finished request's answer to cloudNetDone() (cloudLoop() calls it)
void cloudNetMayRun(bool ok);     // a board: whether a request may run now (the sketch: nothing being played that the
                                  // relay's pause would cut into); a computer ignores it
bool cloudNetConfigured();        // a server at all (a computer's test copy without POKEMACGOCHI_CLOUD_URL has none)
const char *cloudPlatform();      // the first word of this device's name: "Knomi", "XL", "Mac", "Windows", "Web"
// ...and the answer, on the game's thread: the HTTP status (0: no answer) and the body
void cloudNetDone(int status, const std::string &body);
void cloudRestart();              // after taking a game, or losing it to another device: start again (ESP.restart())

// tests: the client's whole state back to new, its token kept
void cloudTestReset();
