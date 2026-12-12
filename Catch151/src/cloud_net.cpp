// Save codes on a board (src/cloud.h): its requests over HTTPS, the server's certificate checked against the roots
// the Wi-Fi updates and the relay already trust (ota_roots.h: Cloudflare's). A second TLS connection doesn't fit beside
// the relay's, so the relay closes while one runs, as it does for an update check (buddyNetRelayHold), and opens again
// after: a few seconds without buddies on the relay. Each request runs on a task of its own, so the screen never
// waits for the network; the answer goes back to the game from cloudNetPoll(), on the loop. Written for any ESP32
// board, not only the Knomi.
#include "cloud.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(BOARD_HOST)
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include "ota_roots.h"
#include "buddy_net.h"
#include "ota_update.h"

#define CLOUD_URL "https://catch151-saves.fedor-dd0.workers.dev"  // (host.h's HOST_CLOUD_URL: the same server)
#define CLOUD_TIMEOUT_MS 12000

static bool gMayRun = false;
static bool gHeld = false;
static volatile bool gRunning = false, gDone = false;
static String gMethod, gUrl, gAuth, gBody, gAnswer;
static int gStatus = 0;

const char *cloudPlatform() {
#ifdef BOARD_WS21
  return "XL";  // (Catch 151 XL: the Waveshare 2.1 board, a Knomi to the game otherwise)
#else
  return "Knomi";
#endif
}
bool cloudNetConfigured() { return true; }
void cloudNetMayRun(bool ok) { gMayRun = ok; }
bool cloudNetReady() { return gMayRun && WiFi.status() == WL_CONNECTED; }

static void cloudTask(void *) {
  int status = 0;
  String answer;
  {
    NetworkClientSecure client;
    client.setCACert(OTA_ROOTS);
    HTTPClient http;
    http.setTimeout(CLOUD_TIMEOUT_MS);
    http.setConnectTimeout(CLOUD_TIMEOUT_MS);
    if (http.begin(client, gUrl)) {
      http.addHeader("Authorization", gAuth);
      if (gBody.length()) http.addHeader("Content-Type", "application/json");
      int code = gBody.length() ? http.sendRequest(gMethod.c_str(), (uint8_t *)gBody.c_str(), gBody.length())
                                : http.sendRequest(gMethod.c_str());
      if (code > 0) {
        status = code;
        answer = http.getString();
      }
      http.end();
    }
  }
  gStatus = status;
  gAnswer = answer;
  __atomic_store_n(&gDone, true, __ATOMIC_RELEASE);
  vTaskDelete(nullptr);
}

bool cloudNetStart(const char *method, const char *path, const std::string &body, const char *token) {
  if (gRunning || !cloudNetReady()) return false;
  gMethod = method;
  gUrl = String(CLOUD_URL) + path;
  gAuth = String("Bearer ") + token;
  gBody = body.c_str();
  gDone = false;
  buddyNetRelayHold(true);  // the relay's TLS memory, for this one
  gHeld = true;
  gRunning = true;
  if (xTaskCreatePinnedToCore(cloudTask, "cloud", 12288, nullptr, 1, nullptr, 0) != pdPASS) {
    gRunning = false;
    buddyNetRelayHold(false);
    gHeld = false;
    return false;
  }
  return true;
}

void cloudNetPoll() {
  if (!gRunning || !__atomic_load_n(&gDone, __ATOMIC_ACQUIRE)) return;
  gRunning = false;
  if (gHeld) {
    buddyNetRelayHold(false);
    gHeld = false;
  }
  std::string answer(gAnswer.c_str(), gAnswer.length());
  gAnswer = String();
  gBody = String();
  Serial.printf("cloud: %s %s -> %d\n", gMethod.c_str(), gUrl.c_str() + strlen(CLOUD_URL), gStatus);
  cloudNetDone(gStatus, answer);
}

void cloudRestart() {
  // an update installed this start is kept only once the game has run 30 s (otaConfirmBoot(), 2.2.23): a restart
  // before then would roll it back. This start clearly works, so it's kept now
  otaConfirmBoot();
  delay(200);
  boardBeforeRestart();
  ESP.restart();  // the game starts again on the save it just took, or on the four starters
}
#endif
