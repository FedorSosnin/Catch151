// The save code's screens (cloud.h has the rules, relay/SAVES.md the server). scene_v2.h includes this after the menus.
//
// - Settings has a page of its own before About, SAVE CODE: this game's code big (three words), what it does, when it
//   was last saved, LOAD A GAME and NEW CODE.
// - LOAD A GAME (there, or under the four starters on the first screen) opens the code keyboard (menus_v2.h), which
//   checks each word as it's finished. On a device with a game it asks first: that game is replaced here, and its own
//   code still loads it anywhere.
// - After a load the game starts again on it and says so, with its new code; a game loaded on another device goes back
//   to the four starters here, and says where it went.
// Every screen is the Wi-Fi page's frame: the room dimmed, a board, the white panel, two buttons where its two are.
#pragma once
#include "savecode_words.h"

#define CL_X0 99
#define CL_X1 367
#define CL_A_Y 232  // the first button (the Wi-Fi page's update button's place)...
#define CL_B_Y 288  // ...and the second
#define CL_BTN_H 44
#define CL_TEXT_W 282  // the panel's inside, less a margin
#define CL_STATUS_Y 342  // the Save Code page's last line, under its buttons
// LOAD A GAME under the four starters (not while one's question is up: its panel slides up there)
#define CL_START_X0 113
#define CL_START_X1 353
#define CL_START_Y 340
static const uint16_t CL_GREEN = C565(0x58, 0xb8, 0x68), CL_BLUE = C565(0x4f, 0x93, 0xc4), CL_RED = C565(0xe8, 0x50, 0x3a),
                      CL_GREY = C565(0x8e, 0x8c, 0x96), CL_OK_INK = C565(0x3c, 0x8a, 0x4c);

bool v2CodeKbOpen();  // the keyboard for a code (menus_v2.h)

// a screen of the save code's that covers everything (the keyboard is the keyboard's: kbOpen)
static bool v2CloudScreenUp() {
  CloudView v = cloudView();
  return v != CV_NONE && v != CV_ENTER;
}

// this device's Pokemon with its level: "SPARKY Lv.34" (its nickname, or its species' name)
static const char *clMyMon(char *buf, int n) {
  char name[24];
  if (pet.nick[0]) strlcpy(name, pet.nick, sizeof(name));
  else if (!pet.isEgg()) v2Caps(dexName(pet.speciesId), name, sizeof(name));
  else strlcpy(name, T(S_SC_YOUR_MON), sizeof(name));
  if (pet.isEgg()) return strlcpy(buf, name, n), buf;
  char l[16];
  snprintf(l, sizeof(l), T(S_LVL_FMT), (unsigned)pet.level());
  snprintf(buf, n, "%s %s", name, l);
  return buf;
}
// a device's name kept on one line ("Mac 1A2B" never splits): the font's no-break space for the space
static const char *clLabel(const char *l) {
  static char b[CLOUD_LABEL_MAX + 1];
  strlcpy(b, l, sizeof(b));
  if (!gCjkFont)
    for (char *p = b; *p; p++)
      if (*p == ' ') *p = (char)0xFF;
  return b;
}
// "Saved 3 min ago"
static void clAgo(uint32_t s, char *b, int n) {
  if (s < 60) strlcpy(b, T(S_SC_SAVED_NOW), n);
  else if (s < 3600) snprintf(b, n, T(S_SC_SAVED_MIN_FMT), (unsigned)(s / 60));
  else if (s < 172800) snprintf(b, n, T(S_SC_SAVED_H_FMT), (unsigned)(s / 3600));
  else snprintf(b, n, T(S_SC_SAVED_D_FMT), (unsigned)(s / 86400));
}

static void clFrame(const char *title) {
  v2MenuBackdrop();
  v2Sign(title);
  v2Panel(80, 84, 386, 372, 10);
}
// a text in the panel, centred and wrapped, from y down: where the next one goes
static int clText(const char *s, int y, uint16_t col, int lines = 3) {
  gfx->setTextColor(col);
  return y + 20 * v2Wrapped(s, y, CL_TEXT_W, 20, lines);
}
static void clButton(int y, const char *lab, uint16_t col) {
  char b[40];
  v2LabelButton(CL_X0, y, CL_X1, y + CL_BTN_H, v2Caps(lab, b, sizeof(b)), col);
}
// 1: the first button, 2: the second, 0: neither
static int clButtonAt(int16_t x, int16_t y, bool a = true, bool b = true) {
  if (x < CL_X0 - 3 || x > CL_X1 + 3) return 0;
  if (a && y >= CL_A_Y - 3 && y <= CL_A_Y + CL_BTN_H + 3) return 1;
  if (b && y >= CL_B_Y - 3 && y <= CL_B_Y + CL_BTN_H + 3) return 2;
  return 0;
}
// big letters in the game's own font, even on the Japanese and Korean pages
static void clBig(const char *s, int size, int y, uint16_t col = UI_INK) {
  bool cjk = classicFontBegin();
  gfx->setTextColor(col);
  setSize(size);
  setCur(centerX(s, size), y);
  printT(s);
  classicFontEnd(cjk);
}
// a code big, on two lines (three words at size 4 are wider than the panel; size 4 keeps the Knomi's pixels whole):
// "LAKE MOON", then "FISH". Where the next thing goes
static int clCode(const char *code, int y) {
  char a[16];
  const char *third = strrchr(code, ' ');
  snprintf(a, sizeof(a), "%.*s", third ? (int)(third - code) : (int)strlen(code), code);
  clBig(a, 4, y);
  if (third) clBig(third + 1, 4, y + 36);
  return y + 76;
}

// ----- Settings' page -----
static void v2CloudPage() {
  clFrame(T(S_SC_TITLE));
  char b[64];
  if (!cloudAvailable()) {
    clText(T(S_SC_NOT_HERE), 150, V2_INK_MUTED);
  } else {
    const char *code = cloudCode();
    if (code[0]) {
      int y = clCode(code, 100);
      clText(T(S_SC_WHAT), y + 4, UI_INK, 2);
      clButton(CL_A_Y, T(S_SC_NEW_CODE), CL_GREY);
    } else {
      clText(cloudHasGame() ? T(S_SC_NO_CODE) : T(S_SC_NO_GAME), 120, UI_INK, 4);
    }
    clButton(CL_B_Y, T(S_SC_LOAD), CL_BLUE);
    if (cloudOffline()) {
      gfx->setTextColor(UI_BAR_BAD);
      v2Wrapped(T(S_SC_NO_NET), CL_STATUS_Y, CL_TEXT_W, 20, 1);
    } else if (code[0]) {
      if (cloudSaved()) clAgo(cloudSavedAgoS(), b, sizeof(b));
      else strlcpy(b, T(S_SC_NOT_SAVED), sizeof(b));
      gfx->setTextColor(V2_INK_MUTED);
      v2Wrapped(b, CL_STATUS_Y, CL_TEXT_W, 20, 1);
    }
  }
  drawPageArrows(V2_CLOUD_PAGE, V2_CLOCK_PAGES, V2_PAGE_ARROW_Y);
  v2PageOf(V2_CLOCK_PAGES, V2_CLOUD_PAGE);
  v2CloseX();
}
static void v2CloudLoadTapped() {
  cloudLoadGame();
  if (cloudView() == CV_ENTER) v2CodeKbOpen();
}
static void v2CloudPageTap(int16_t x, int16_t y) {
  if (!cloudAvailable()) return;
  int b = clButtonAt(x, y, cloudCode()[0] != 0, true);
  if (!b) return;
  sfxPlay(SFX_TAP);
  if (b == 1) cloudNewCode();
  else v2CloudLoadTapped();
}

// ----- the screens over everything: the question, waiting, a message -----
static void v2CloudScreen() {
  char b[128], mon[40];
  bool x = true;
  switch (cloudView()) {
    case CV_BUSY:
      clFrame(T(S_SC_TITLE));
      clText(cloudWaiting() ? T(S_SC_ASKING) : cloudLoading() ? T(S_SC_LOADING) : T(S_SC_GETTING), 180, UI_INK, 4);  // (NEW CODE: its own words)
      x = false;  // (it waits for its answer)
      break;
    case CV_REPLACE: {
      clFrame(T(S_SC_LOAD));
      int y = clText(T(S_SC_REPLACE_Q), 98, UI_INK, 2) + 4;
      clMyMon(mon, sizeof(mon));
      if (cloudCode()[0]) snprintf(b, sizeof(b), T(S_SC_REPLACE_FMT), mon, cloudCode());
      else snprintf(b, sizeof(b), T(S_SC_REPLACE_LOST_FMT), mon);
      clText(b, y, cloudCode()[0] ? V2_INK_MUTED : UI_BAR_BAD, 4);
      clButton(CL_A_Y, T(S_SC_LOAD_BTN), CL_BLUE);
      clButton(CL_B_Y, T(S_CANCEL), CL_GREY);
      break;
    }
    case CV_MESSAGE: {
      clFrame(T(S_SC_TITLE));
      CloudMsg m = cloudMessage();
      if (m == CM_LOADED) {
        clMyMon(mon, sizeof(mon));
        snprintf(b, sizeof(b), T(S_SC_HERE_FMT), mon);
        int y = clText(b, 100, CL_OK_INK, 2);
        if (cloudCode()[0]) {
          y = clText(T(S_SC_ITS_CODE), y + 4, V2_INK_MUTED, 1);
          clCode(cloudCode(), y + 6);
        } else {
          clText(cloudOffline() ? T(S_SC_NO_NET) : T(S_SC_GETTING), y + 24, V2_INK_MUTED, 2);
        }
      } else if (m == CM_MOVED) {
        const char *to = cloudMovedTo();
        const char *name = cloudMovedName()[0] ? cloudMovedName() : T(S_SC_YOUR_MON);
        if (to[0]) snprintf(b, sizeof(b), T(S_SC_MOVED_FMT), name, clLabel(to));
        else snprintf(b, sizeof(b), T(S_SC_MOVED_ELSEWHERE_FMT), name);
        int y = clText(b, 110, UI_INK, 3);
        clText(T(S_SC_MOVED_NEXT), y + 8, V2_INK_MUTED, 3);
      } else {
        static const StrId MSG[] = { S_SC_FAILED, S_SC_FAILED, S_SC_FAILED, S_SC_BAD_CODE, S_SC_ALREADY, S_SC_TOO_MANY,
                                     S_SC_OFFLINE, S_SC_UPDATE, S_SC_FAILED };
        clText(T(MSG[m < sizeof(MSG) / sizeof(MSG[0]) ? m : 0]), 150, UI_BAR_BAD, 4);
      }
      clButton(CL_B_Y, T(S_SC_OK), CL_GREEN);
      break;
    }
    default:
      return;
  }
  if (x) v2CloseX();
}
static void v2CloudScreenTap(int16_t x, int16_t y) {
  CloudView v = cloudView();
  if (v == CV_BUSY) return;
  bool close = closeHit(x, y);
  int b = clButtonAt(x, y, v == CV_REPLACE, true);
  if (!close && !b) return;
  sfxPlay(SFX_TAP);
  if (v == CV_REPLACE && b == 1) {  // LOAD: the keyboard
    cloudReplaceYes();
    v2CodeKbOpen();
    return;
  }
  cloudClose();  // the X, CANCEL, OK
}

// ----- LOAD A GAME under the four starters (starter_v2.h draws them) -----
static bool v2CloudStartBtnUp() { return cloudAvailable() && v2StarterSel < 0; }
static void v2CloudStartBtn() {
  if (!v2CloudStartBtnUp()) return;
  char b[40];
  v2LabelButton(CL_START_X0, CL_START_Y, CL_START_X1, CL_START_Y + CL_BTN_H, v2Caps(T(S_SC_LOAD), b, sizeof(b)), CL_BLUE);
}
static bool v2CloudStartBtnAt(int16_t x, int16_t y) {
  return v2CloudStartBtnUp() && x >= CL_START_X0 - 3 && x <= CL_START_X1 + 3 && y >= CL_START_Y - 3 && y <= CL_START_Y + CL_BTN_H + 3;
}

// the press previews: the buttons' rings and labels (pressTargetAt())
static bool v2CloudPressButtons(int16_t x, int16_t y, PressTarget &t, const char *a, const char *b) {
  int w = CL_X1 - CL_X0, n = clButtonAt(x, y, a != nullptr, b != nullptr);
  if (n == 1) return v2PressSet(t, CL_X0, CL_A_Y, w, CL_BTN_H, a);
  if (n == 2) return v2PressSet(t, CL_X0, CL_B_Y, w, CL_BTN_H, b);
  return false;
}
static bool v2CloudPagePress(int16_t x, int16_t y, PressTarget &t) {
  if (!cloudAvailable()) return false;
  return v2CloudPressButtons(x, y, t, cloudCode()[0] ? T(S_SC_NEW_CODE) : nullptr, T(S_SC_LOAD));
}
static bool v2CloudScreenPress(int16_t x, int16_t y, PressTarget &t) {
  switch (cloudView()) {
    case CV_REPLACE: return v2CloudPressButtons(x, y, t, T(S_SC_LOAD_BTN), T(S_CANCEL));
    case CV_MESSAGE: return v2CloudPressButtons(x, y, t, nullptr, T(S_SC_OK));
    default: return false;
  }
}
static bool v2CloudStartPress(int16_t x, int16_t y, PressTarget &t) {
  if (!v2CloudStartBtnAt(x, y)) return false;
  return v2PressSet(t, CL_START_X0, CL_START_Y, CL_START_X1 - CL_START_X0, CL_BTN_H, T(S_SC_LOAD));
}

// what the save code's screens show, for redrawing them only when it changes (screenKey())
static uint32_t v2CloudKey() {
  uint32_t h = cloudView() * 131u + cloudMessage() * 7u + (cloudOffline() ? 4u : 0u) + (cloudBusy() ? 8u : 0u) +
               (cloudWaiting() ? 16u : 0u) + (cloudSaved() ? 32u : 0u) + (cloudHasGame() ? 64u : 0u);
  h = h * 31 + cloudSavedAgoS() / 60;
  for (const char *p = cloudCode(); *p; p++) h = h * 31 + (uint8_t)*p;
  return h;
}
