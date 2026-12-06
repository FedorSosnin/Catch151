// Catch 151 for Web: the browser front end of the host layer (host/host.h), like mac/main.mm is
// the Mac one. The page (shell.html) owns the canvas, the input and the sound; this file
// starts the game once the saved files are back from IndexedDB and exposes what the page calls.
#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>
#include "host.h"

#define RES_DIR "/res"    // sprites.tpkz and fonts/, packed into the .data file
#define SAVE_DIR "/save"  // IndexedDB-backed: survives reloads and closing the browser

static uint8_t *gFrame = nullptr;
static bool gStarted = false;

// each sound effect, for the page to buzz (Module.haptic decides how, and whether)
EM_JS(void, jsHaptic, (int sfx), { if (Module.haptic) Module.haptic(sfx); });
static void haptic(uint8_t sfx) { jsHaptic(sfx); }
EM_JS(void, jsOpenUrl, (const char *u), { window.open(UTF8ToString(u), '_blank', 'noopener'); });
static void openUrl(const char *u) { jsOpenUrl(u); }  // About's links: a new tab

// network time (host.h): the page asks its own site, past the cache, and hands back the answer's Date
// header in seconds (0: none). The page and the game come from the same place, so the header is readable.
EM_JS(void, jsNetTime, (), {
  fetch(location.origin + location.pathname, { method: 'HEAD', cache: 'no-store' })
    .then(r => { const t = Date.parse(r.headers.get('Date') || ''); Module._webNetTime(isNaN(t) ? 0 : Math.floor(t / 1000)); })
    .catch(() => Module._webNetTime(0));
});

// cloud save (host.h): the page sends each request with fetch and hands back the status (0: no answer) and the
// body. keepalive when the tab is being hidden or closed, so the last upload still goes
EM_JS(void, jsCloud, (const char *m, const char *u, const char *a, const char *b, int keep), {
  const body = UTF8ToString(b), opt = { method: UTF8ToString(m), headers: { Authorization: UTF8ToString(a) }, cache: 'no-store', keepalive: !!keep };
  if (body) { opt.body = body; opt.headers['Content-Type'] = 'application/json'; }
  const done = (status, text) => {
    const bytes = new TextEncoder().encode(text), p = Module._malloc(bytes.length + 1);
    HEAPU8.set(bytes, p);
    HEAPU8[p + bytes.length] = 0;
    Module._webCloudDone(status, p, bytes.length);
    Module._free(p);
  };
  fetch(UTF8ToString(u), opt).then(r => r.text().then(t => done(r.status, t))).catch(() => done(0, ''));
});
static void cloudPump(bool keep) {
  const char *m, *u, *a, *b;
  if (hostCloudRequest(&m, &u, &a, &b)) jsCloud(m, u, a, b, keep);
}
// its server: the game's own on the real site. A copy served from this computer (a test) has none, unless the page's
// address names one with ?cloud= (a local test server); the real site never takes one from its address
EM_JS(int, jsCloudLocal, (), { return /^(localhost|127\.0\.0\.1|\[::1\])$/.test(location.hostname) ? 1 : 0; });
EM_JS(char *, jsCloudParam, (), {
  const q = new URLSearchParams(location.search).get('cloud') || '';
  const bytes = new TextEncoder().encode(q), p = Module._malloc(bytes.length + 1);
  HEAPU8.set(bytes, p);
  HEAPU8[p + bytes.length] = 0;
  return p;
});

extern "C" {

// the page has mounted /save and read it back from IndexedDB: the game can start
EMSCRIPTEN_KEEPALIVE void webStart(void) {
  if (gStarted) return;
  gStarted = true;
  gFrame = (uint8_t *)malloc(HOST_CANVAS_SIZE * HOST_CANVAS_SIZE * 4);
  hostSetHaptic(haptic);
  hostSetOpenUrl(openUrl);
  char *param = jsCloudParam();
#ifdef WEB_TEST  // a test copy (WEB_TEST=1 webgame/build.sh): no cloud save wherever it's served from
  hostSetCloud(param[0] ? param : NULL, "Web");
#else
  hostSetCloud(jsCloudLocal() ? (param[0] ? param : NULL) : HOST_CLOUD_URL, "Web");
#endif
  free(param);
  hostSetStartup(true);  // the logo dropping in first
  hostInit(RES_DIR, SAVE_DIR);
}

// one animation frame: a game pass, and the new picture if there is one (else 0)
EMSCRIPTEN_KEEPALIVE uint8_t *webFrame(void) {
  if (!gStarted) return nullptr;
  hostTick();
  if (hostNetTimeWanted()) jsNetTime();
  cloudPump(false);
  if (hostRestartRequested()) {  // erased the save: start over in a fresh page
    hostFlushSave();
    EM_ASM({ Module.saveAndReload(); });
    return nullptr;
  }
  if (!hostFrameDirty()) return nullptr;
  hostFrameRGBA(gFrame);
  return gFrame;
}

EMSCRIPTEN_KEEPALIVE void webNetTime(uint32_t utc) { hostNetTime(utc); }
EMSCRIPTEN_KEEPALIVE void webCloudDone(int status, const char *body, int len) { hostCloudDone(status, body, len); }
// the tab hidden or closing: cloud save's last upload, if the game has one (sent with keepalive)
EMSCRIPTEN_KEEPALIVE void webCloudPause(void) {
  if (!gStarted) return;
  hostCloudPause();
  cloudPump(true);
}
EMSCRIPTEN_KEEPALIVE void webPointer(int x, int y, int down) { hostPointer(x, y, down != 0); }
EMSCRIPTEN_KEEPALIVE void webHover(void) { hostPointerHover(); }
EMSCRIPTEN_KEEPALIVE void webHoverAt(int x, int y) { hostPointerHoverAt(x, y); }  // a mouse over it, no button (-1: gone)
EMSCRIPTEN_KEEPALIVE void webTilt(int left, int right) { hostTiltKeys(left != 0, right != 0); }
EMSCRIPTEN_KEEPALIVE void webArrows(int up, int down) { hostArrowKeys(up != 0, down != 0); }
EMSCRIPTEN_KEEPALIVE void webButton(int down) { hostButton(down != 0); }
EMSCRIPTEN_KEEPALIVE int webTyping(void) { return hostTyping(); }  // a keyboard open in the game: keys type
EMSCRIPTEN_KEEPALIVE void webTypeKey(int key) { hostTypeKey(key); }
EMSCRIPTEN_KEEPALIVE void webSave(void) {
  if (gStarted) hostFlushSave();
}
EMSCRIPTEN_KEEPALIVE int webSoundOn(void) { return hostSoundEnabled(); }
EMSCRIPTEN_KEEPALIVE void webSetSound(int on) { hostSetSoundEnabled(on != 0); }
// V2's music: 0 off, 1..3 its level, or -1 for a build without it (V1): the page hides its button
EMSCRIPTEN_KEEPALIVE int webMusicLevel(void) { return hostMusicEnabled() ? hostMusicVolume() : 0; }
EMSCRIPTEN_KEEPALIVE void webSetMusicLevel(int level) {
  if (level <= 0) hostSetMusicEnabled(false);
  else hostSetMusicVolume(level);
}
EMSCRIPTEN_KEEPALIVE void webMusicHidden(int hidden) { hostMusicHidden(hidden != 0); }
EMSCRIPTEN_KEEPALIVE int webAutoUpdate(void) { return hostAutoUpdate(); }
EMSCRIPTEN_KEEPALIVE void webSetAutoUpdate(int on) { hostSetAutoUpdate(on != 0); }
EMSCRIPTEN_KEEPALIVE int webHolidays(void) { return hostHolidays(); }  // the Holidays button (the hats, the snow, the carol)
EMSCRIPTEN_KEEPALIVE void webSetHolidays(int on) { hostSetHolidays(on != 0); }
EMSCRIPTEN_KEEPALIVE int webQuietForUpdate(void) { return hostQuietForUpdate(); }
EMSCRIPTEN_KEEPALIVE void webAudio(int16_t *out, int frames) { hostAudioRender(out, frames); }
EMSCRIPTEN_KEEPALIVE int webAudioRate(void) { return HOST_AUDIO_RATE; }
EMSCRIPTEN_KEEPALIVE void webTiltSensor(float x) { hostTiltSensor(x); }
#ifdef WEB_TEST
// a test copy's console (webgame/test_bar.html): a line as typed on the Mac's, e.g. NOSAVE, then the game under test
EMSCRIPTEN_KEEPALIVE void webConsole(const char *line) { hostSerialPush(line); }
#endif

// ---- the buddy relay: the page owns the WebSocket (Module.relaySend) ----
EM_JS(void, jsRelaySend, (const uint8_t *data, int len), { Module.relaySend(HEAPU8.slice(data, data + len)); });
static void relaySend(const uint8_t *data, int len) { jsRelaySend(data, len); }
EMSCRIPTEN_KEEPALIVE void webRelayUp(int up) { hostRelayConnected(up ? relaySend : nullptr); }
EMSCRIPTEN_KEEPALIVE void webRelayPeers(int n) { hostRelayPeers(n); }
EMSCRIPTEN_KEEPALIVE void webRelayIn(const uint8_t *data, int len) { hostRelayReceived(data, len); }
EMSCRIPTEN_KEEPALIVE const char *webRelayUrl(void) { return HOST_RELAY_URL; }
EMSCRIPTEN_KEEPALIVE const char *webCloudPush(void) { return hostCloudPushId(); }  // cloud save's push id ("" for none)
EMSCRIPTEN_KEEPALIVE const char *webRelayV4Url(void) { return HOST_RELAY_V4_URL; }

}  // extern "C"

int main() { return 0; }  // the page calls webStart() when the save is ready
