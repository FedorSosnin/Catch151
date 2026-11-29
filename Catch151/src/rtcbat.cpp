#include "rtcbat.h"
#include "savename.h"
#include "pin_config.h"  // define XPOWERS_CHIP_AXP2101

#ifdef BOARD_KNOMI_V2
// No RTC or PMU. The time is a software clock set via NTP over the wifi
// the Knomi already had saved in the NVS (WiFi.begin() without credentials), so the
// firmware doesn't handle the password. Without a network, setup() seeds with the last saved time.
#include <Preferences.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include <time.h>
#include "timezones.h"
#include "wifi_known.h"
#define WIFI_TIMEOUT_MS 30000UL
#define NTP_RESYNC_MS (24UL * 3600UL * 1000UL)
#define NTP_RETRY_MS (10UL * 60UL * 1000UL)
#define WIFI_RECONNECT_MS 60000UL
// A try that fails, for whatever reason (refused, the handshake timed out, the network not in view), is tried again
// after a minute, then two, then three, then the usual; and before a restart of its own (an update) the Knomi says
// goodbye first (clockWifiSignOff()), so the router lets it straight back in. (Fedor's test Knomi, 2026-11-14 and
// -18, heard the network well and was turned away; a refusal used to wait a minute, anything else 10)
#define WIFI_FAILED_RETRY_MS 60000UL
#define WIFI_FAILED_QUICK 3

// The clock keeps UTC (millis() on top of a base) and shows it in the chosen time zone: changing the zone
// moves the hours, never the time that passed. fromNet: the base came from NTP and nobody set it since.
static uint32_t baseUtc = 0, baseMs = 0;
static bool fromNet = false;
static int tzIdx = TIME_ZONE_DEFAULT;
// The radio's transmit power: 0 leaves the default (about 20 dBm); otherwise WiFi.setTxPower()'s steps of a quarter
// dBm (34 = 8.5 dBm). Saved as "txp". Some ESP32-S3 boards hear a network well but are turned away at full power
// and get in at a lower one (the console's TXPOWER, for Fedor's test Knomi, 2026-11-18)
static int8_t txPow = 0;

static uint32_t civilEpoch(const struct tm &t);

static void tzUse(int i) {
  setenv("TZ", TIME_ZONES[i].posix, 1);
  tzset();
}

// the saved city (by name, so the list can grow); New York until one is picked
static void tzLoad() {
  Preferences p;
  p.begin(SAVE_NS, true);  // read-only
  char city[24] = "";
  if (p.isKey("tzc")) p.getString("tzc", city, sizeof(city));
  txPow = p.getChar("txp", 0);
  p.end();
  for (int i = 0; i < TIME_ZONE_COUNT; i++)
    if (!strcmp(city, TIME_ZONES[i].city)) tzIdx = i;
  tzUse(tzIdx);
}

static int32_t offsetAt(uint32_t utc) {  // local minus UTC in the zone in use
  time_t t = utc;
  struct tm lt;
  localtime_r(&t, &lt);
  return (int32_t)(civilEpoch(lt) - utc);
}

static uint32_t rtcUtc() {
  if (!baseUtc) return 0;
  uint32_t d = millis() - baseMs;
  if (d >= 86400000UL) {  // moves the base along once a day, so millis() wrapping (49 days) can't bite
    baseUtc += d / 1000;
    baseMs += d / 1000 * 1000;
    d = millis() - baseMs;
  }
  return baseUtc + d / 1000;
}

#ifdef BOARD_WS21
// The Waveshare 2.1's PCF85063 keeps the time while the game isn't running (UTC, written at each network time and
// each time set by hand), so a restart without Wi-Fi still knows the time and how long it was off. Network time
// still wins when it comes. With the slide switch off it only keeps time if a rechargeable cell is fitted on its
// socket (J4): docs/WAVESHARE_21.md, "Battery".
#include <Wire.h>
#include <SensorPCF85063.hpp>
static SensorPCF85063 hwRtc;
static bool hwRtcOk = false;
// A fresh board's chip runs on whatever date it left the factory with (this one said January 2026): taken as the
// time, the first save got that date, and when network time came, the months between counted as time away (Fedor's
// Pikachu was Lv.100 on its first day). So the chip's time counts only once the game has written it: it marks its
// spare RAM byte then. The chip's own flag that its clock stopped (a flat backup cell) also rules it out.
#define PCF_ADDR 0x51
#define PCF_RAM 0x03      // its one byte of RAM
#define PCF_SECONDS 0x04  // bit 7: the clock stopped since it was last set
#define PCF_OURS 0xC5     // in the RAM byte: the time is the game's
static int pcfReg(uint8_t r) {
  Wire.beginTransmission(PCF_ADDR);
  Wire.write(r);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((uint8_t)PCF_ADDR, (uint8_t)1) != 1) return -1;
  return Wire.read();
}
static uint32_t hwRtcRead() {
  if (!hwRtcOk) return 0;
  const int ram = pcfReg(PCF_RAM), sec = pcfReg(PCF_SECONDS);
  if (ram != PCF_OURS || sec < 0 || (sec & 0x80)) {
    Serial.printf("clock: the PCF85063's time isn't the game's (RAM %02X, seconds %02X): not used\n", ram & 0xFF,
                  sec & 0xFF);
    return 0;
  }
  RTC_DateTime t = hwRtc.getDateTime();
  if (t.getYear() < 2025 || t.getYear() > 2120) return 0;  // never set, or lost
  struct tm tmv = {};
  tmv.tm_year = t.getYear() - 1900;
  tmv.tm_mon = t.getMonth() - 1;
  tmv.tm_mday = t.getDay();
  tmv.tm_hour = t.getHour();
  tmv.tm_min = t.getMinute();
  tmv.tm_sec = t.getSecond();
  return civilEpoch(tmv);  // (not mktime(): TZ is the chosen zone's here)
}
static void hwRtcWrite(uint32_t utc) {
  if (!hwRtcOk || !utc) return;
  time_t tt = utc;
  struct tm tmv;
  gmtime_r(&tt, &tmv);
  hwRtc.setDateTime(RTC_DateTime(tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec));
  Wire.beginTransmission(PCF_ADDR);  // (setting the time clears the stopped flag) and it's the game's from now on
  Wire.write(PCF_RAM);
  Wire.write(PCF_OURS);
  Wire.endTransmission();
}
#endif

bool rtcBegin() {
  tzLoad();
#ifdef BOARD_WS21
  hwRtcOk = hwRtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (!hwRtcOk) Serial.println("PCF85063 not detected");
  if (uint32_t u = hwRtcRead()) {
    baseUtc = u;
    baseMs = millis();
    Serial.printf("clock: %lu from the PCF85063\n", (unsigned long)u);
  }
#endif
  return true;
}
uint32_t rtcEpoch() {
  uint32_t u = rtcUtc();
  return u ? u + offsetAt(u) : 0;
}
static void setLocal(uint32_t e) {  // local: back to UTC (twice, for a day that changes to or from summer time)
  uint32_t u = e - offsetAt(e);
  baseUtc = e - offsetAt(u);
  baseMs = millis();
  fromNet = false;
}
void rtcSetEpoch(uint32_t e) {
  setLocal(e);
#ifdef BOARD_WS21
  hwRtcWrite(baseUtc);
#endif
}
#ifdef BOARD_WS21
void rtcSetSeed(uint32_t e) { setLocal(e); }
#endif
bool clockFromNetwork() { return fromNet; }
uint32_t clockUtc() { return fromNet ? rtcUtc() : 0; }
uint32_t clockGapMin() { return 0; }  // millis() runs through light sleep: no gaps

int clockTzIndex() { return tzIdx; }
void clockSetTz(int i) {
  if (i < 0 || i >= TIME_ZONE_COUNT) return;
  tzIdx = i;
  tzUse(i);
  Preferences p;
  p.begin(SAVE_NS, false);
  p.putString("tzc", TIME_ZONES[i].city);
  p.end();
}
uint32_t clockLocalIn(int tz, uint32_t utc) {
  if (tz < 0 || tz >= TIME_ZONE_COUNT) return utc;
  tzUse(tz);
  uint32_t l = utc + offsetAt(utc);
  tzUse(tzIdx);
  return l;
}

// If the clock was still on setup()'s fixed seed, the jump to network time measures no
// absence: applying it would age the pet up to the 2-week cap.
#define CLOCK_REAL_MIN 1790000000UL  // September 2026, well above the seed
static bool wasSeed = false;
bool clockWasSeed() { return wasSeed; }

// seconds since 1970 of a civil date, without going through the time zone (Hinnant's days)
static uint32_t civilEpoch(const struct tm &t) {
  int y = t.tm_year + 1900, m = t.tm_mon + 1;
  y -= m <= 2;
  int era = y / 400;
  unsigned yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + t.tm_mday - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  uint32_t days = era * 146097 + (int)doe - 719468;
  return days * 86400UL + t.tm_hour * 3600UL + t.tm_min * 60UL + t.tm_sec;
}

enum { CLK_IDLE, CLK_CONNECTING, CLK_WAIT_NTP, CLK_SCANNING };
static uint8_t st = CLK_IDLE;
static uint32_t t0 = 0, lastTry = 0, wait = 0;
static bool first = true, paused = false;
static bool stayedOn = false;   // wifi stays on after the last network time
static uint8_t wifiStatus = 0;  // 0 not tried, 1 last network time correct, 2 no connection
static char savedSsid[33] = "";
static volatile uint8_t lastReason = 0;  // last disconnect reason: tells whether it's the password or the coverage
static uint8_t failed = 0;               // failed tries in a row (WIFI_FAILED_RETRY_MS)

const char *clockWifiSsid() { return savedSsid; }
uint8_t clockWifiLastReason() { return lastReason; }

// The networks it remembers (wifi_known.h), the most recent first, in their own namespace: START OVER keeps them,
// as it keeps the Wi-Fi. An older firmware's one saved network joins the list at the first try.
static WifiKnown known[WIFI_KNOWN_MAX];
static int knownN = -1;              // -1: not loaded yet
static char lastFailed[33] = "";     // the network the last try failed on: the next one tries another it hears
static void knownLoad() {
  if (knownN >= 0) return;
  knownN = 0;
  memset(known, 0, sizeof(known));
  Preferences p;
  if (!p.begin("wifinets", true)) return;  // (no namespace yet)
  if (p.getBytesLength("list") == sizeof(known)) p.getBytes("list", known, sizeof(known));
  p.end();
  while (knownN < WIFI_KNOWN_MAX && known[knownN].ssid[0]) knownN++;
}
static void knownSave() {
  Preferences p;
  p.begin("wifinets", false);
  p.putBytes("list", known, sizeof(known));
  p.end();
}
void clockWifiRemember(const char *ssid, const char *pass) {
  knownLoad();
  knownN = wifiKnownAdd(known, knownN, ssid, pass);
  knownSave();
  lastFailed[0] = 0;
  Serial.printf("wifi: remembers %d network%s\n", knownN, knownN == 1 ? "" : "s");
}
bool clockWifiKnown(const char *ssid) {
  knownLoad();
  return wifiKnownFind(known, knownN, ssid) >= 0;
}
bool clockWifiKnownPass(const char *ssid, char *pass, size_t n) {
  knownLoad();
  int k = wifiKnownFind(known, knownN, ssid);
  if (k < 0) return false;
  strlcpy(pass, known[k].pass, n);
  return true;
}
int clockWifiKnownCount() {
  knownLoad();
  return knownN;
}
// starts a try on the k-th known network (-1: whatever the driver has saved)
static void joinKnown(int k) {
  if (k >= 0) {
    strlcpy(savedSsid, known[k].ssid, sizeof(savedSsid));
    Serial.printf("[%lu] wifi: trying '%s' (tx %d)\n", (unsigned long)millis(), savedSsid, clockWifiTxPower());
    WiFi.begin(known[k].ssid, known[k].pass);
  } else {
    Serial.printf("[%lu] wifi: no network saved\n", (unsigned long)millis());
    WiFi.begin();
  }
  clockWifiTxApply();
}

void clockWifiTxApply() {
  if (txPow && WiFi.getMode() != WIFI_OFF) WiFi.setTxPower((wifi_power_t)txPow);
}
void clockWifiSetTxPower(int q) {
  txPow = (int8_t)q;
  Preferences p;
  p.begin(SAVE_NS, false);
  p.putChar("txp", txPow);
  p.end();
  clockWifiTxApply();
}
int clockWifiTxPower() { return WiFi.getMode() != WIFI_OFF ? (int)WiFi.getTxPower() : txPow; }

// every connection event on the console, with its time and the reason the access point gave (Wi-Fi trouble)
void clockWifiHook() {
  static bool hooked = false;
  if (hooked) return;
  hooked = true;
  WiFi.onEvent([](WiFiEvent_t e, WiFiEventInfo_t i) {
    if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      uint8_t r = i.wifi_sta_disconnected.reason;
      lastReason = r;
      Serial.printf("[%lu] wifi: dropped, reason %u %s (rssi %d, tx %d)\n", (unsigned long)millis(), r,
                    WiFi.disconnectReasonName((wifi_err_reason_t)r), (int)i.wifi_sta_disconnected.rssi, (int)WiFi.getTxPower());
    } else if (e == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
      Serial.printf("[%lu] wifi: associated, channel %u\n", (unsigned long)millis(), (unsigned)i.wifi_sta_connected.channel);
    } else if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
      Serial.printf("[%lu] wifi: got an address\n", (unsigned long)millis());
    }
  });
}
uint8_t clockWifiStatus() { return wifiStatus; }
void clockSetWifiSsid(const char *s) { strlcpy(savedSsid, s, sizeof(savedSsid)); wifiStatus = 0; }

// the wifi change screen takes priority over the radio; when it ends it retries right away
void clockWifiScanLog() {
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  clockWifiTxApply();
  int n = WiFi.scanNetworks(false, true);
  for (int i = 0; i < n; i++)
    Serial.printf("scan: '%s' %s ch %ld %ld dBm auth %d\n", WiFi.SSID(i).c_str(), WiFi.BSSIDstr(i).c_str(),
                  (long)WiFi.channel(i), (long)WiFi.RSSI(i), (int)WiFi.encryptionType(i));
  WiFi.scanDelete();
}

void clockWifiSignOff() {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFi.disconnect(true);  // (a deauthentication the router hears, and the radio off)
  delay(150);
}

void clockPollPause(bool p) {
  paused = p;
  st = CLK_IDLE;
  if (!p) first = true;
}

// Non-blocking state machine: connects, waits for NTP and repeats every 24 h. The wifi stays
// on if there was a network (the buddy needs it, and the Knomi is always plugged in via USB).
static bool clockStep();
uint8_t clockPoll() { return clockStep() ? CLOCK_TRUSTED : CLOCK_NONE; }
static bool clockStep() {
  if (paused) return false;
  enum { IDLE = CLK_IDLE, CONNECTING = CLK_CONNECTING, WAIT_NTP = CLK_WAIT_NTP };
  uint32_t now = millis();
  switch (st) {
    case IDLE:
      if (stayedOn && WiFi.status() == WL_CONNECTED) {
        if (now - lastTry < wait) return false;
        lastTry = t0 = now;  // still connected: just ask for the time again
        configTzTime(TIME_ZONES[tzIdx].posix, "pool.ntp.org", "time.google.com");
        st = WAIT_NTP;
        return false;
      }
      // the network dropped (router restarted...): reconnects soon, without waiting for NTP
      if (!first && now - lastTry < (stayedOn ? WIFI_RECONNECT_MS : wait)) return false;
      first = false;
      stayedOn = false;
      lastTry = t0 = now;
      WiFi.mode(WIFI_STA);
      clockWifiHook();
      clockWifiTxApply();
      knownLoad();
      if (!knownN) {  // what an older firmware saved: the first network it remembers
        wifi_config_t cfg = {};
        esp_wifi_get_config(WIFI_IF_STA, &cfg);
        char s[33] = "", pw[65] = "";
        memcpy(s, cfg.sta.ssid, 32);
        memcpy(pw, cfg.sta.password, 64);
        if (s[0]) clockWifiRemember(s, pw);
        memset(pw, 0, sizeof(pw));
        memset(&cfg, 0, sizeof(cfg));
      }
      if (knownN > 1) {  // more than one: first hear which are around (the scan runs on its own, a second or two)
        Serial.printf("[%lu] wifi: listening for the %d networks it knows\n", (unsigned long)millis(), knownN);
        WiFi.scanNetworks(true);
        st = CLK_SCANNING;
        return false;
      }
      joinKnown(knownN ? 0 : -1);
      st = CONNECTING;
      return false;
    case CLK_SCANNING: {
      int n = WiFi.scanComplete();
      if (n == WIFI_SCAN_RUNNING && now - t0 < 10000) return false;
      static char names[32][33];
      static const char *heard[32];
      static int rssi[32];
      int h = 0;
      for (int i = 0; i < n && h < 32; i++) {
        strlcpy(names[h], WiFi.SSID(i).c_str(), sizeof(names[h]));
        heard[h] = names[h];
        rssi[h++] = WiFi.RSSI(i);
      }
      WiFi.scanDelete();
      int k = wifiKnownPick(known, knownN, heard, rssi, h, lastFailed[0] ? lastFailed : nullptr);
      Serial.printf("[%lu] wifi: heard %d networks\n", (unsigned long)millis(), n < 0 ? 0 : n);
      joinKnown(k);
      t0 = now;  // (the try's 30 s start now)
      st = CONNECTING;
      return false;
    }
    case CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        failed = 0;
        lastFailed[0] = 0;
        Serial.printf("wifi ok, ip=%s\n", WiFi.localIP().toString().c_str());
        int k = wifiKnownFind(known, knownN, savedSsid);
        if (k > 0) {  // another place's network: the most recent now (saved only when it changes)
          knownN = wifiKnownAdd(known, knownN, known[k].ssid, known[k].pass);
          knownSave();
        }
        configTzTime(TIME_ZONES[tzIdx].posix, "pool.ntp.org", "time.google.com");
        t0 = now;
        st = WAIT_NTP;
      } else if (now - t0 > WIFI_TIMEOUT_MS) {
        wifi_config_t cfg = {};
        esp_wifi_get_config(WIFI_IF_STA, &cfg);
        Serial.printf("wifi: no connection (reason %u, state %d, saved ssid '%s', password of %u characters), continuing with the internal clock\n",
                      lastReason, (int)WiFi.status(), (const char *)cfg.sta.ssid, (unsigned)strlen((const char *)cfg.sta.password));
        WiFi.mode(WIFI_OFF);
        strlcpy(lastFailed, savedSsid, sizeof(lastFailed));
        if (failed < 255) failed++;
        wait = failed <= WIFI_FAILED_QUICK ? WIFI_FAILED_RETRY_MS * failed : NTP_RETRY_MS;
        Serial.printf("wifi: trying again in %lu s\n", (unsigned long)(wait / 1000));
        wifiStatus = 2;
        st = IDLE;
      }
      return false;
    case WAIT_NTP: {
      bool synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED || time(nullptr) > 1700000000;
      if (!synced && now - t0 < WIFI_TIMEOUT_MS) return false;
      struct tm tmv;
      time_t tt = time(nullptr);
      bool ok = synced && localtime_r(&tt, &tmv);
      if (ok) {
        wasSeed = rtcEpoch() < CLOCK_REAL_MIN;
        baseUtc = (uint32_t)tt;
        baseMs = millis();
        fromNet = true;
#ifdef BOARD_WS21
        hwRtcWrite(baseUtc);
#endif
        Serial.printf("NTP ok, local time %02d:%02d (%s)\n", tmv.tm_hour, tmv.tm_min, TIME_ZONES[tzIdx].city);
      } else Serial.println("NTP: no response");
      stayedOn = WiFi.status() == WL_CONNECTED;
      if (stayedOn) WiFi.setSleep(false);  // with power saving, network-wide messages are lost
      else WiFi.mode(WIFI_OFF);
      wait = ok ? NTP_RESYNC_MS : NTP_RETRY_MS;
      wifiStatus = ok ? 1 : 2;
      st = IDLE;
      return ok;
    }
  }
  return false;
}

#ifdef BOARD_WS21
// The Waveshare 2.1 has no PMU or fuel gauge: the cell's voltage comes through a divider into an ADC pin
// (pin_config.h), and the percentage from the LiPo curve (batcurve.h).
// Nothing on the board says whether USB is in. Charging is told from the jump in the cell's voltage when the
// charger starts or stops (BatPlugDetect, batcurve.h), for the battery's icon and its percentage. Everything else
// still counts the board as always on USB: no light sleep and no low-battery shutdown (a protected cell cuts off by
// itself).
#include "batcurve.h"
static uint32_t batT = 0, batPoll = 2000;
static int batMv = 0, batSmooth = 0;
static BatPlugDetect batPlug;
static void batLogStart();
// This board's correction (batcurve.h): from a full cell resting, the charger's 4.2 V or BATCAL, with which one it
// was ("src"); kept apart from the save
static void batCalLoad() {
  Preferences p;
  p.begin("bat", false);  // (read-write: read-only, a namespace not made yet logs an error at each boot)
  bool kept = p.isKey("cal");
  uint16_t c = p.getUShort("cal", BAT_CAL_ONE);
  uint8_t src = p.getUChar("src", BAT_CAL_CHARGER);
  p.end();
  if (kept && c >= BAT_CAL_MIN && c <= BAT_CAL_MAX && src >= BAT_CAL_REST && src <= BAT_CAL_METER) {
    batPlug.cal = batPlug.calSaved = c;
    batPlug.calSrc = src;
  }
}
static void batCalSave() {
  Preferences p;
  p.begin("bat", false);
  if (batPlug.calSrc == BAT_CAL_NONE) {
    if (p.isKey("cal")) p.remove("cal");
    if (p.isKey("src")) p.remove("src");
  } else {
    p.putUShort("cal", batPlug.cal);
    p.putUChar("src", batPlug.calSrc);
  }
  p.end();
  batPlug.calSaved = batPlug.cal;
}
bool batBegin() {
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);
  batCalLoad();
  batLogStart();
  return true;
}
void pmuEnablePanel() {}  // (the panel's setup is ws21_hal.h's)
void batSetPollMs(uint32_t ms) { batPoll = ms; }
static void batRead() {
  uint32_t now = millis();
  if (batT && now - batT < batPoll) return;
  batT = now ? now : 1;
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(BAT_ADC_PIN);
  batMv = (int)(sum / 8 * BAT_ADC_RATIO);
  if (batMv < 2500) batMv = batSmooth = 0;  // no cell
  else batSmooth = batSmooth ? batSmooth + (batMv - batSmooth) / 4 : batMv;
}
int batPercent() { batRead(); return batSmooth ? batPlug.percent(batSmooth, millis()) : -1; }
bool batCharging() { return batPlug.charging; }
int batMillivolts() { batRead(); return batMv ? batPlug.calMv(batMv) : 0; }
bool batShouldShutdown() { return false; }
void batPowerOff() {}
bool usbPresent() { return true; }
bool usbPresentNow() { return true; }
// The cell twice a second: for the charging guess, and kept for the last 2 minutes for the console (BAT, BATLOG).
// The log is in RTC memory, so it lasts through a restart that isn't a power cut (a brown-out, a crash): BATLOG then
// shows what came before, with a 0 where it restarted.
#include <esp_system.h>
#define BAT_LOG_N 240
#define BAT_LOG_MAGIC 0xBA7106u
RTC_NOINIT_ATTR static int16_t batLogMv[BAT_LOG_N];
RTC_NOINIT_ATTR static uint8_t batLogChg[BAT_LOG_N];
RTC_NOINIT_ATTR static uint32_t batLogN, batLogMagic;
static uint32_t batLogT = 0;
static void batLogStart() {
  bool kept = batLogMagic == BAT_LOG_MAGIC && batLogN < 0x40000000u;
  if (!kept) {
    batLogN = 0;
    batLogMagic = BAT_LOG_MAGIC;
  } else {  // the restart, marked
    batLogMv[batLogN % BAT_LOG_N] = 0;
    batLogChg[batLogN % BAT_LOG_N] = 0;
    batLogN++;
  }
  Serial.printf("bat: start, reset reason %d, log %s\n", (int)esp_reset_reason(), kept ? "kept" : "new");
}
static int batRawMv() {
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(BAT_ADC_PIN);
  return (int)(sum / 8 * BAT_ADC_RATIO);
}
void batTick() {
  uint32_t now = millis();
  if (batLogT && now - batLogT < 500) return;
  batLogT = now ? now : 1;
  int mv = batRawMv();
  bool was = batPlug.charging;
  batPlug.sample(mv, now);
  if (batPlug.charging != was) {
    batSmooth = mv;  // the step: the smoothing starts again from it, not sliding across it
    Serial.printf("bat: %s (%d mV, lift %d)%s\n", batPlug.charging ? "charging" : "not charging", batPlug.calMv(mv),
                  batPlug.lift, batPlug.full ? ", full" : "");
  }
  if (batPlug.calNew) {  // it found the charger's 4.2 V, or a full cell resting
    batPlug.calNew = false;
    batCalSave();
    if (batPlug.calSrc == BAT_CAL_CHARGER)
      Serial.printf("bat: the charger's 4.2 V reads %d mV here: readings now x%d/%d\n", batPlug.cvMv, batPlug.cal,
                    BAT_CAL_ONE);
    else
      Serial.printf("bat: a full cell resting at %d mV here: a first correction, x%d/%d\n", batPlug.stillMv,
                    batPlug.cal, BAT_CAL_ONE);
  }
  batLogMv[batLogN % BAT_LOG_N] = (int16_t)mv;
  batLogChg[batLogN % BAT_LOG_N] = batPlug.charging;
  batLogN++;
}
void batDiagPrint(bool all) {
  int raw = batRawMv();
  static const char *const SRC[] = { "none", "rest", "charger", "meter" };
  Serial.printf("bat mv=%d raw=%d smooth=%d pct=%d chg=%d full=%d lift=%d cal=%u/%s cv=%d top=%d still=%d+%u rst=%d "
                "up=%lus\n", batPlug.calMv(raw), raw, batSmooth, batSmooth ? batPlug.percent(batSmooth, millis()) : -1,
                batPlug.charging ? 1 : 0, batPlug.full ? 1 : 0, batPlug.lift, batPlug.cal,
                SRC[batPlug.calSrc <= BAT_CAL_METER ? batPlug.calSrc : 0], batPlug.cvMv, batPlug.chgTop, batPlug.stillMv,
                batPlug.stillMin, (int)esp_reset_reason(), (unsigned long)(millis() / 1000));
  if (!all) return;
  uint32_t n = batLogN < BAT_LOG_N ? batLogN : BAT_LOG_N;
  for (uint32_t i = batLogN - n; i < batLogN; i++)
    Serial.printf("%u %d %u\n", (unsigned)i, batLogMv[i % BAT_LOG_N], batLogChg[i % BAT_LOG_N]);
}
// BATCAL: the cell's voltage now by a multimeter (on USB, where the cell carries no load), so this board reads
// right, and the charger's 4.2 V doesn't replace it; 0 forgets it (the board then learns its own again)
void batCalibrate(int trueMv) {
  if (trueMv <= 0) {
    batPlug.cal = BAT_CAL_ONE;
    batPlug.calSrc = BAT_CAL_NONE;
    batCalSave();
    batPlug.shown = -1;  // the number starts again from the corrected reading (it only goes one way)
    Serial.println("bat: correction forgotten");
    return;
  }
  int32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += batRawMv();
  int raw = (int)(sum / 8);
  int c = raw >= 2500 ? (int)(((int64_t)trueMv * BAT_CAL_ONE + raw / 2) / raw) : 0;
  if (c < BAT_CAL_MIN || c > BAT_CAL_MAX) {
    Serial.printf("bat: %d mV against a reading of %d mV is more than 4%% apart: not kept\n", trueMv, raw);
    return;
  }
  batPlug.cal = (uint16_t)c;
  batPlug.calSrc = BAT_CAL_METER;
  batCalSave();
  batPlug.shown = -1;
  Serial.printf("bat: %d mV read as %d: readings now x%d/%d\n", trueMv, raw, c, BAT_CAL_ONE);
}
#else
bool batBegin() { return false; }
void pmuEnablePanel() {}
void batSetPollMs(uint32_t) {}
int batPercent() { return -1; }
bool batCharging() { return false; }
int batMillivolts() { return 0; }
bool batShouldShutdown() { return false; }
void batPowerOff() {}
bool usbPresent() { return true; }
bool usbPresentNow() { return true; }
#endif
void pwrSetup() {}
bool pwrShortPressed() { return false; }

#else

#include "batcurve.h"
#include <Wire.h>
#include <time.h>
#include <SensorPCF85063.hpp>
#include <XPowersLib.h>

static SensorPCF85063 rtc;
static XPowersPMU pmu;
static bool rtcOk = false;
static bool pmuOk = false;

bool rtcBegin() {
  rtcOk = rtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (!rtcOk) Serial.println("PCF85063 not detected");
  return rtcOk;
}

uint32_t rtcEpoch() {
  if (!rtcOk) return 0;
  RTC_DateTime t = rtc.getDateTime();
  if (t.getYear() < 2025 || t.getYear() > 2120) return 0;  // no valid time
  struct tm tmv = {};
  tmv.tm_year = t.getYear() - 1900;
  tmv.tm_mon = t.getMonth() - 1;
  tmv.tm_mday = t.getDay();
  tmv.tm_hour = t.getHour();
  tmv.tm_min = t.getMinute();
  tmv.tm_sec = t.getSecond();
  time_t e = mktime(&tmv);  // default TZ = UTC, consistent with gmtime_r
  return e > 0 ? (uint32_t)e : 0;
}

void rtcSetEpoch(uint32_t e) {
  if (!rtcOk) return;
  time_t tt = e;
  struct tm tmv;
  gmtime_r(&tt, &tmv);
  rtc.setDateTime(RTC_DateTime(tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                               tmv.tm_hour, tmv.tm_min, tmv.tm_sec));
}

bool clockFromNetwork() { return false; }  // no Wi-Fi time on this board: the battery-backed RTC, set by hand

bool batBegin() {
  pmuOk = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (!pmuOk) { Serial.println("AXP2101 not detected"); return false; }
  pmu.enableBattVoltageMeasure();
  pmu.setSysPowerDownVoltage(BAT_HW_CUTOFF_MV);  // backup: the PMU cuts off on its own if the firmware doesn't make it in time
  return true;
}

// Powers the AMOLED supply. On the Waveshare 1.75 the panel (OLED VDD)
// hangs off the AXP2101's 3.3V BLDO1 rail. The firmware assumed it was
// on; if the PMU resets (total drain), BLDO1 stays OFF and the screen
// looks black even though everything else works. Must be called BEFORE gfx->begin().
void pmuEnablePanel() {
  if (!pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL)) {
    Serial.println("AXP2101 not detected (pmuEnablePanel)");
    return;
  }
  pmu.setBLDO1Voltage(3300);   // OLED VDD
  pmu.enableBLDO1();
}

// power status (I2C) is cached ~2 s: reading it every loop frame
// added useless I2C traffic and could oscillate (brightness flicker)
static uint32_t powerCacheT = 0;
static int cachedPct = -1;
static bool cachedCharging = false, cachedUsb = true;

static BatMonitor mon;
static bool monDischarging = false;
static uint32_t pollMs = 2000;
void batSetPollMs(uint32_t ms) { pollMs = ms; }

static void refreshPower() {
  uint32_t now = millis();
  if (powerCacheT && now - powerCacheT < pollMs) return;
  powerCacheT = now ? now : 1;
  if (!pmuOk) { cachedPct = -1; cachedCharging = false; cachedUsb = true; return; }
  bool conn = pmu.isBatteryConnect();
  cachedCharging = pmu.isCharging();
  cachedUsb = pmu.isVbusIn();
  // In discharge the percentage comes from a single-cell LiPo curve (batcurve.h); with USB or charging
  // the voltage rises from the charge and is no good, so the PMU's is used.
  bool discharging = conn && !cachedUsb && !cachedCharging;
  if (discharging != monDischarging) {
    mon.reset();
    mon.seed(cachedPct);  // on unplugging the percentage doesn't rise (the voltage is still inflated by the charge)
    monDischarging = discharging;
  }
  if (discharging) cachedPct = mon.sample((int)pmu.getBattVoltage(), now);
  else cachedPct = conn ? pmu.getBatteryPercent() : -1;
  if (cachedPct < 0 && conn) cachedPct = pmu.getBatteryPercent();  // no voltage reading
}

int batPercent() { refreshPower(); return cachedPct; }
bool batCharging() { refreshPower(); return cachedCharging; }
bool batShouldShutdown() { refreshPower(); return monDischarging && mon.shutdownNeeded(millis()); }
void batPowerOff() {
  if (pmuOk) pmu.shutdown();
  mon.reset();  // if it is still alive (e.g. USB was just plugged in) everything must hold again for the whole time
}
int batMillivolts() { return pmuOk ? (int)pmu.getBattVoltage() : 0; }
bool usbPresent() { refreshPower(); return cachedUsb; }
bool usbPresentNow() { return pmuOk ? pmu.isVbusIn() : true; }

void pwrSetup() {
  if (!pmuOk) return;
  pmu.setPowerKeyPressOffTime(XPOWERS_POWEROFF_4S);
  pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
  pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);
  pmu.clearIrqStatus();
}

bool pwrShortPressed() {
  if (!pmuOk) return false;
  pmu.getIrqStatus();
  bool hit = pmu.isPekeyShortPressIrq();
  if (hit) pmu.clearIrqStatus();
  return hit;
}

#endif  // BOARD_KNOMI_V2
