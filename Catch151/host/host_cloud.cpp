// Cloud save on a computer and the web (src/cloud.h): the game asks for one request at a time, and the front end
// (mac/, windows/, webgame/) sends it with the system's own HTTPS and passes the answer back (host.h).
#include "host.h"
#include "host_internal.h"
#include "../src/cloud.h"
#include <string>

static std::string gBase, gPlatform = "Mac";
static bool gPending = false, gHanded = false;
static std::string gMethod, gUrl, gAuth, gBody;

extern "C" void hostSetCloud(const char *baseUrl, const char *platform) {
  gBase = baseUrl ? baseUrl : "";
  while (!gBase.empty() && gBase.back() == '/') gBase.pop_back();
  if (platform && *platform) gPlatform = platform;
}

const char *cloudPlatform() { return gPlatform.c_str(); }
bool cloudNetConfigured() { return !gBase.empty(); }
bool cloudNetReady() { return !gBase.empty(); }  // (the system says when there's no network: the answer is 0)
void cloudNetPoll() {}             // (the front end hands answers over itself: hostCloudDone())
void cloudNetMayRun(bool) {}       // (a computer's requests never pause anything)

bool cloudNetStart(const char *method, const char *path, const std::string &body, const char *token) {
  if (gBase.empty() || gPending) return false;
  gMethod = method;
  gUrl = gBase + path;
  gAuth = std::string("Bearer ") + token;
  gBody = body;
  gPending = true;
  gHanded = false;
  return true;
}

extern "C" bool hostCloudRequest(const char **method, const char **url, const char **auth, const char **body) {
  if (!gPending || gHanded) return false;
  gHanded = true;
  *method = gMethod.c_str();
  *url = gUrl.c_str();
  *auth = gAuth.c_str();
  *body = gBody.c_str();
  return true;
}

extern "C" void hostCloudDone(int status, const char *body, int len) {
  if (!gPending) return;
  gPending = gHanded = false;
  cloudNetDone(status, body && len > 0 ? std::string(body, (size_t)len) : std::string());
}

extern "C" void hostCloudPause(void) { cloudPause(); }
extern "C" const char *hostCloudPushId(void) { return cloudPushId(); }

void cloudRestart() { hostRequestRestart(); }  // the front end saves and starts the game again on the new save
