// PokeKnomiGochi - a pixel-art Pokemon tamagotchi inspired by gen 1, for the BTT Knomi V2 (and the
// Waveshare ESP32-S3-Touch-AMOLED-1.75)
//
// Libraries (Library Manager or Waveshare repo):
//   - "GFX Library for Arduino" (moononournation), with CO5300 QSPI support
//   - "SensorLib" (Lewis He), CST9217 touch driver
//
// Placa: ESP32S3 Dev Module | Flash 16MB | PSRAM: OPI PSRAM | USB CDC On Boot: Enabled
//
// Sprites and the species table are generated with tools/sprites.py (emit).

#include <Arduino.h>
#include <Wire.h>
#include "Arduino_GFX_Library.h"
#ifdef BOARD_HOST  // Mac and others: built as a Knomi with different hardware underneath (see host/README.md)
#include "host/host_hal.h"
#elif defined(BOARD_WS21)  // Waveshare ESP32-S3-Touch-LCD-2.1: also a Knomi with other hardware underneath (docs/WAVESHARE_21.md)
#include "src/ws21_hal.h"
#elif defined(BOARD_KNOMI_V2)
#include "src/knomi_hal.h"
#else
#include "TouchDrvCSTXXX.hpp"
#endif
#include <U8g2lib.h>  // CJK fonts (Japanese); see applyLangFont()
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "src/pin_config.h"
#include "src/species.h"
#include "src/dex.h"
#include "src/pet.h"
#include "src/sdmon.h"
#include "src/rtcbat.h"
#include "src/timezones.h"
#include "src/i18n.h"
#include "src/audio.h"
#include "src/blit.h"
#include "src/power.h"
#include "src/battle.h"
#include "src/dexfacts.h"
#include "src/textwrap.h"
#include "src/wifi_setup.h"
#include "src/kblayout.h"
#include "src/minigames.h"
#include "src/pokerun.h"
#include "src/surf.h"
#include "src/fishing.h"
#include "src/pinball.h"   // Pinball: its rules and physics (drawn by pinball_v2.h)
#include "src/berrymatch.h"  // BerryMatch: its rules (drawn by berrymatch_v2.h)
#include "src/picsnap.h"  // Pic Snap: its rules (drawn by picsnap_v2.h)
#include "src/rushdefend.h"  // Rush Defend: its rules (drawn by rushdefend_v2.h)
// each game's events by their own names: in 2.2.15..17 Pic Snap's #define PE_END (64) turned Pinball's PE_END into
// its PE_ORBIT here, so an orbit ended the game and the real end went unseen
static_assert(PE_END == (1u << 21) && PSE_END == 64u, "a game's event name taken by another's");
#include "src/leaderboard.h"  // the leaderboard on the devices: its pages' rules (drawn by leaderboard_v2.h)
#include "src/dungeon.h"
#include "src/zones.h"
#include "src/zones_art.h"
#include "src/autorot.h"
#include "src/press.h"
#include "src/volley.h"
#include "src/ota.h"
#include "src/ota_update.h"
#include "src/tls_mem.h"
#include "src/buddy_net.h"
#include "src/cloud.h"  // save codes: every game's code, its cloud save and its way to another device (cloud_v2.h)
static bool v2CloudScreenUp();                    // its screens, over everything (cloud_v2.h, further down)
static void v2CloudScreenTap(int16_t x, int16_t y);
bool v2CodeKbUp();                                // its keyboard, over the starters too (menus_v2.h)

#include "src/layout_v2.h"
#include "src/palettes_v2.h"
#include "src/sprites_v2.h"
#include "src/music.h"  // background music, on a computer and the web (HAS_MUSIC)

// Firmware version. Bump this number on every release (and manifest.json for
// the web installer). Shown on the settings screen and over serial at boot. (A test build can be given another with
// -DFW_VERSION=..., an older one to try a Wi-Fi update on a board)
#ifndef FW_VERSION
#define FW_VERSION "2.4.10"
#endif

// the settings page: Wi-Fi, then updates (check / install, and the auto-update switch under it)
#define SET_WIFI_BTN_Y 178  // change the Wi-Fi
#define UPD_BTN_Y 232       // check for an update, or install the one found
#define SET_BTN_H 44
#define AUTO_ROW_Y 288      // auto-update: its label and switch, all one tap
#define AUTO_ROW_H 36
bool otaChecking = false;  // it says "Searching..." while the check runs
// Auto-update (on unless turned off): a new version found by the daily check goes in by itself while
// nobody is using the device. The Knomi's switch is on its settings page; the Mac and Windows apps have a
// menu item, and the web page a button (host.h). Kept in its own little namespace, not with the pet
// (autoUpdateLoad / autoUpdateSet, by checkUpdate()).
bool autoUpdate = true;
// V2: the holidays' decorations (holiday_v2.h: the hats, the snow, the carol), on unless turned off (Fedor: "a toggle
// somewhere for holiday mode ... so that people can turn it off ... maybe it's distracting, or they don't celebrate"):
// the Settings page's Holidays switch, the Mac and Windows apps' menu, the web page's button. This device's own, kept
// with the auto-update switch (holidaysLoad / holidaysSet), not with the game
bool holidaysOn = true;
void holidaysSet(bool on);

#if defined(BOARD_WS21)
// ST7701S over 16-bit RGB; its setup commands go once over a 3-wire SPI whose CS and reset are on the TCA9554 IO
// expander (ws21_hal.h)
Ws21InitBus *bus = new Ws21InitBus();
Ws21Panel *panel = new Ws21Panel(bus);  // two frame buffers, swapped between refreshes
Ws21Canvas *gfx = new Ws21Canvas(panel);

KnomiTouch touch;
#elif defined(BOARD_KNOMI_V2)
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCLK, LCD_MOSI, GFX_NOT_DEFINED);
KnomiPanel *panel = new KnomiPanel(bus, LCD_RESET, 0 /*rotation*/, true /*IPS*/, PANEL_SIZE, PANEL_SIZE);
ScaledCanvas *gfx = new ScaledCanvas(panel);

KnomiTouch touch;
#else
Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(
  bus, LCD_RESET, 0 /*rotation*/, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
// Full framebuffer in PSRAM: we draw everything and then flush() (no flicker)
Arduino_Canvas *gfx = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, panel);

TouchDrvCST92xx touch;
#endif
// active CJK font: always false for now, loading will arrive with
// Japanese/Korean/Chinese support (see PR #13)
bool gCjkFont = false;
#if defined(BOARD_WS21)
#define TOUCH_ADDR TOUCH_I2C_ADDR  // CST820 (pin_config.h)
#elif defined(BOARD_KNOMI_V2)
#define TOUCH_ADDR 0x15  // CST816S
#else
#define TOUCH_ADDR 0x5A  // CST9217
#endif
Pet pet;

// animated sprite from the SD for the current species (if the file exists)
SdMon mon;          // B/W sprite (fallback and minigame if there is no PMD)
PmdMon pmd;         // multi-action PMD sprite (main screen)
PmdMon evoPmd;      // previous form, only during the evolution blink
int16_t monFor = -2;
bool monShinyFor = false;

// on-screen pet behavior
struct {
  uint8_t mode = 0;     // 0 idle, 1 walk, 2 one-shot gesture
  uint8_t act = PMD_IDLE;
  uint32_t t0 = 0;      // start of the current animation
  uint32_t until = 0;   // end of the current state
  float x = 233, targetX = 233;
} beh;
#define PET_GROUND 256  // V2: the home's scene is V2_SCENE_UP (32) higher, its Pokemon with it (layout_v2.h)
PmdMon galleryPmd;  // large sprite for the gallery detail view (PMD/TPK2, legal)
PmdMon galleryShinyPmd;  // the entry's shiny, next to the regular one when both are caught

// pokedex gallery
bool galleryOpen = false;
bool galleryDirty = false;
int galleryPage = 0;        // 17 pages of 9
int eggPickPage = 0;        // choosing the next Pokemon: grid with only what is registered
int16_t eggPickDetail = 0;
bool eggPickShiny = false;  // the chosen form is the shiny one
bool eggPickDirty = true;
int16_t galleryDetail = 0;  // dex in detail view, 0 = grid
#define DEXG_COLS 3
#define DEXG_PAGE 9
#define DEX_PAGES ((151 + DEXG_PAGE - 1) / DEXG_PAGE)  // 17
#define DEXG_SPRITE_S 2    // the largest scale in a square: 2, the grid's (a moving shiny asked for 3 was drawn at 4,
                           // past its square, while a still picture's 3 became 2: Fedor 2026-12-14 "large shiny")
#define DEXG_STARS_H 12    // room under the sprite for a 3-star entry's stars (they tuck under its feet)
#define DEXG_STAR_R 5
// V2: 3 squares of 92 in a panel under the board, "Page 1 of 17" under it, clear of the X (dex_grid())
#define DEXG_X 95
#define DEXG_Y 74
#define DEXG_CELL 92
#define DEXG_PAGE_Y 362
#define PAGE_ARROW_Y V2_PAGE_ARROW_Y  // the page buttons: at the sides half way down, on every grid
#define PAGE_ARROW_INSET 32  // the page arrows sit as far in from the round edge as the X does from the bottom (464 - 432)
PmdMon dexGridPmd[DEXG_PAGE];       // the page's shinies, animated
int16_t dexGridPmdDex[DEXG_PAGE];   // which one each holds (0: none)
bool galleryAnim = false;           // the Pokedex page has a shiny: redrawn every frame
int8_t dexPatSlot = -1;            // an entry's sprite that was patted (0 or 1: which form), -1 none
uint32_t dexPatT = 0;
int16_t dexArtBox[2][4];            // where its sprites were drawn, to tap them
uint8_t dexArtCount = 0;

bool screenOff = false;       // short press of the PWR button
bool cardOpen = false;        // pet card (vertical swipe)
bool kbOpen = false;          // keyboard for renaming the pet
int16_t v2KbZoomX = -1;       // V2: a keyboard zoomed in round this x of the whole one, or -1 (menus_v2.h)
void openKeyboard();          // (the console's KEYBOARD opens it)
bool homeNameAt(int16_t x, int16_t y, int *box);  // the home's name under a tap (box: x, y, w, h)
uint32_t v2KbScreenKey();     // what the open keyboard shows (menus_v2.h)
uint32_t v2GamesScreenKey();  // what the Games menu shows, but its power light (leaderboard_v2.h)
void openTagKeyboard(bool fromGames);  // the gamer tag's keyboard (menus_v2.h)
void scoreReport(uint8_t g);  // a game's best to the relay, for the leaderboard
BoardTop gBoard[LB_GAMES];    // V2: the leaderboard's best three of each game, from the relay (boardAsk())
bool gBoardHave = false;      // ...once any has come
uint32_t gBoardAskT = 0;      // ...when it was last asked for
void boardAsk(bool force);    // ...asks for it (and the console's BOARDTEST fakes it)
void boardTest();
char nameBuf[12] = "";
uint8_t nameLen = 0;
int cardNameBottom = 84;      // where the card's name (and the species under a nickname) ends: tapping above renames
uint8_t cardPage = 0;         // the card: 0 profile, 1 stats, 2 training, 3 progress; the achievements: their pages
#define CARD_PAGES 7  // V2: after Progress, a page for each item: the Ultra Ball (4), the Master Ball (5), the Repel (6)
bool cardAch = false;         // the same screen showing the achievements (swipe right to left from home)
int8_t achDetail = -1;        // a medal tapped there: its card, with how to earn it (-1: the medals)
int8_t achGroup = -1;  // V2: one of the trophy room's five groups on its shelf, under a medal's card too (-1: the room)
#define ACH_PAGES 6           // the pet's medals (2 pages), the trainer's (2), the zones' (1), level 100 (1): 6 at most a page
#define cardPageCount() (cardAch ? ACH_PAGES : CARD_PAGES)  // a macro: a function here would come before the sketch's prototypes
uint8_t clockPage = 0;        // 0 time, 1 settings (Knomi only)
uint8_t wifiListPage = 0, wifiKbLayer = 0;
int8_t wifiKbHover = -1;      // key under the finger: typed on release
int16_t wifiKbX = 0, wifiKbY = 0;
#define KB_COLS 6
#define KB_X 40
#define KB_Y 150
#define KB_W 64
#define KB_H 52
bool clockOpen = false;       // time-setting screen (swipe down)
bool soundOpen = false;       // V2, not the Knomi: with clockOpen, the Sound page instead (sound_v2.h)
int clockH = 12, clockM = 0;  // time being edited
bool clockEdited = false;      // set by hand: don't overwrite it with network time
bool tzPickOpen = false;      // the time zone picker, over the time page (the Knomi's)
int tzPickIdx = 0;            // the city on show (TIME_ZONES)
#ifdef BOARD_HOST
bool clockTzUi = false;       // the time page shows where the time comes from: the computer, no zones
#else
bool clockTzUi = true;        // ...Wi-Fi, and the time zone button
#endif
#define TZ_CITY_Y 200         // the picker: the city's name, then its UTC offset
#define TZ_ARROW_Y 214        // ...and the arrows either side

// bath scene: water drops showering down and soap bubbles foaming up over the pet, then it sparkles clean
uint32_t bathUntil = 0;
bool bathPending = false;
// even ones are drops, odd ones bubbles. x: from the pet's centre (the bath follows it if it walks);
// y: where a bubble starts and a sparkle shows at the end; v: a drop's fall speed (hundredths of a px
// per ms) or a bubble's size; ph: how far into its fall a drop starts, or a bubble's sway
struct { int16_t x, y; uint8_t v, ph; } bathDrops[14];
bool bathDuckLeft = true;   // the rubber duck on the ground, right beside the pet on the side toward the
                            // middle of the screen, looking at it (true: on its right, looking left)
#define BATH_DUCK_S 3       // the duck: its 14x14 map at 3x (42 px, still small beside the pet)...
#define BATH_DUCK_GAP 44    // ...its near edge this far from the pet's centre
uint32_t feedMenuUntil = 0;   // food picker open until this millis
uint32_t v2FeedOpenT = 0;     // V2: when the backpack's band last opened: it slides up out of the bag (scene_v2.h)

// Berry Drop (gameOpen): catch the falling berries
bool gameOpen = false;
bool gamesMenuOpen = false;
// a game's how-to-play card: a white disc that drops over the game as it opens, the game waiting dimmed
// under it; its button, or a swipe, sends it off and the game starts (introCard: that game, -1 none)
int8_t introCard = -1;
bool gTagKbOverGame = false;  // V2: the gamer tag's keyboard open over a game's card (its PLAYING AS line): drawn and
                              // touched before the game, back to the card when it closes (introTagOpen())
void introTagDone();          // ...it closed: the card drawn again
uint32_t introT = 0, introAwayT = 0;
int8_t introAwayDx = 0, introAwayDy = -1;
#ifdef BOARD_HOST
bool playKeysUi = true;   // the cards add the arrow keys (a computer, the web)...
#else
bool playKeysUi = false;  // ...or keep to tilting and touch (the Knomi)
#endif
enum ZoneScreen : uint8_t { ZS_NONE, ZS_PICK, ZS_ZONE, ZS_TOWER };  // ZS_TOWER: V2's Knomi Tower (tower_v2.h)
ZoneScreen zoneScreen = ZS_NONE;
uint8_t zoneCur = 0, zonePage = 0;
int8_t bZone = -1;                  // this battle is in a zone; -1 = random
bool bTower = false;       // V2: this battle is a Knomi Tower fight (tower_v2.h): no catch, RUN always works, its end
                           // goes back to the climb
void towerOpen();  // (tower_v2.h, included with the V2 screens further down)
void fishMockSet(uint8_t n);  // (fishing_v2.h: Reel Fishing's mockups)
// V2, the Lv 100 Club (champions_v2.h, with the V2 screens further down): the moments at home (caught into a Poke Ball,
// the new one out of one), the 3-day message, the hold's SEND, and the warning before evolving into a form that waits
bool lvMomentOn();
bool lvMomentTap();
void lvMomentStart(uint8_t kind, int16_t outDex, bool outShiny, uint16_t outLevel, const char *outName);
void lvMomentHold(int32_t t);
void lvMomentRender();
bool lvCardUp();
void lvCardCheck(bool homeFree);
void lvCardDraw();
void lvCardTap(int16_t x, int16_t y);
bool lvSend();
void lvSendDialog();
bool lvEvoWarnUp();
void lvEvoWarnOpen();
void lvEvoWarnDraw();
bool lvEvoWarnTap(int16_t x, int16_t y);
int lvDexPages();  // the Pokedex's pages and the club's after them
bool lvEntryAsking();
void lvEntryReset();
bool lvChampOpen();
void lvGalleryReset();  // the Pokedex opened: no card or question left over
uint8_t lvPickStars(int16_t dex, bool shiny);  // ...the pick's: a kept one's stars, tag, name, line and board
void lvPickTag(int16_t dex, bool shiny, int x, int y);
const char *lvPickName(int16_t dex, bool shiny);
const char *lvPickLine(int16_t dex, bool shiny, char *buf, size_t n);
bool lvPickBoard(int16_t dex, bool shiny);
void drawDexArtEx(PmdMon &a, uint8_t starsA, PmdMon *b, uint8_t starsB, int16_t dex, bool shinyA, bool buttons);
void pinEvents(uint32_t ev);  // (Pinball's, further on: the console's PINGRASS)
void rdEvents(uint32_t ev);   // (Rush Defend's, further on: the console's RDFULL)
static void rdSpritesFree();  // (rushdefend_v2.h: the console's RDNOSPRITES)
void towerJump(uint8_t step);
bool towerClimbing();
bool bFromIsland = false;  // V2: a Wild Encounter from Knomi Island: its end goes back there, as a zone's does (Fedor:
                           // "When hitting run, you should go back to the zone you were in right before you battled.
                           // Not back to home screen. Makes hunting shinys more tedious")
int16_t zoneDetail = 0;             // the entry opened from the zone's grid (0 = the grid)
uint16_t *zoneArt = nullptr;        // the 5 frames, painted the first time the menu opens
uint16_t *zoneBg = nullptr;         // the current battle's one, scaled up to the screen
// who's that pokemon
enum QuizPhase : uint8_t { QP_ASK, QP_REVEAL, QP_END };
bool quizOpen = false;
#define CELEB_HOLD_MS 500     // home not drawn for this long: a medal banner waits for it
uint32_t lastCelebDraw = 0;  // the last time the home screen, where the banner shows, was drawn
uint8_t gPmdForceScale = 0;  // if not 0, fixed scale for the next sprite
// The Knomi V2 shows the 466 canvas on a 240 panel, each panel pixel the average of a 2x2 block
// that starts on an even pixel (ScaledCanvas::flush). Pixel art and text that start on an even
// pixel land whole on the panel's pixels and stay sharp; one pixel off, every edge blurs.
#define SNAP2(v) ((v) & ~1)
#define CLOSE_Y 422  // the round X: its centre on most screens
#define CLOSE_R 24   // its radius (the page arrows are the same)
#define DN_TILE 64  // Dungeon Crawler's tiles (the games menu draws a room too)
QuizPhase quizPhase = QP_ASK;
uint32_t quizT = 0;
uint8_t quizRound = 0, quizScore = 0;
uint16_t quizPts = 0;     // V2 (2.3.2): this game's points, for speed (minigames.h quizPoints())
uint8_t quizGot = 0;      // ...the last silhouette's
bool quizNewHi = false;   // ...a record at its end
int16_t quizAnswer = 0, quizOpts[3] = {0, 0, 0}, quizTapped = 0;
PmdMon quizPmd;
// daily visit
enum VisitPhase : uint8_t { VP_NONE, VP_ANNOUNCE, VP_ENTER, VP_HANG, VP_LEAVE };
VisitPhase visitPhase = VP_NONE;
uint32_t visitT = 0, visitCheckT = 0;
int16_t visitDex = 0;
PmdMon visitPmd;
// tilt
float tiltBase = 0, tiltSmooth = 0, tiltOverride = 0;
bool tiltForced = false, tiltAim = false;
bool tiltBySensor = false;  // playerTilt()'s last steer was the device's tilt (the Knomi's, the XL's, a phone's): not a
                            // finger or the keys. Berry Defend, Berry Drop, Volley Ball and PikaSurf snap a gentle
                            // one (tiltsnap.h)
#ifdef BOARD_KNOMI_V2
KnomiAccel accel;
#endif
uint32_t gameOverUntil = 0;
// pokerun
bool runOpen = false, runJump = false, runNewHi = false, runBot = false;
// PikaSurf (surf.h): yours on a board, rocks coming up the rushing water, Pikachu alongside
bool surfOpen = false, surfNewHi = false, surfBot = false;
SurfState surf;
PmdMon surfPika;  // Pikachu on his board (in a duel, the buddy's Pokemon on it)
uint32_t surfLast = 0, surfOverT = 0;
uint8_t surfScale = 3;
float surfAcc = 0;  // time not yet stepped: the game moves in fixed steps (SURF_FIXED_DT)
// Reel Fishing (fishing.h): five casts off the Beach's pier, each fish weighed and let go (fishing_v2.h draws it)
bool fishOpen = false, fishNewHi = false;
bool fishBigNew = false;  // the fish on the scale is the heaviest yet (its weigh-in says so)
FishState fish;
uint32_t fishLast = 0, fishOverT = 0;
uint32_t fishTapT = 0, fishBiteT = 0, fishSoonT = 0, fishStrainT = 0;  // when each last happened (the screen's flashes)
int16_t fishTapX = -1, fishTapY = -1;  // where the finger last went down (its ring)
bool fishBot = false;                  // FISHBOT on the console: it plays by itself, by eye (testing, screenshots)
// Pinball (pinball.h, drawn by pinball_v2.h)
PinState pin;
bool pinOpen = false, pinNewHi = false;
uint32_t pinLast = 0, pinOverT = 0;
bool pinBot = false;                   // PINBOT on the console: it plays by itself (testing, screenshots)
float pinBotHeld[2] = { 0, 0 };
bool pinBtnHeld = false;               // the Knomi's button (Space on a computer) held: both flippers up
// BerryMatch (berrymatch.h, drawn by berrymatch_v2.h)
BmState bm;
bool bmOpen = false, bmNewHi = false;
uint32_t bmLast = 0, bmOverT = 0;
bool bmBot = false;                    // BMBOT on the console: it plays by itself (testing, screenshots)
uint32_t bmBotT = 0;
int8_t bmPetForce = -1;                // BMPETAT n: yours sitting at that corner now (berrymatch_v2.h; testing, pictures)
// Pic Snap (picsnap.h, drawn by picsnap_v2.h)
PsState ps;
bool psOpen = false, psNewHi = false;
uint32_t psLast = 0, psOverT = 0;
bool psBot = false;                    // PSBOT on the console: it snaps by itself (testing, screenshots)
bool psCapture = false;                // a photo was just taken: the next frame keeps the picture
int8_t psFreeze = 0;                   // PSHOLD: the lens and the camera held still (testing, pictures)
// Rush Defend (rushdefend.h, drawn by rushdefend_v2.h)
RdState rd;
bool rdOpen = false, rdNewHi = false;
uint32_t rdLast = 0, rdOverT = 0;
bool rdBot = false;                    // RDBOT on the console: it plays by itself (testing, screenshots)
RdBot rdBotState;
uint32_t rdBotRnd = 1;
uint8_t rdTypesMode = RD_TYPES;        // RDTYPES n on the console: the matchups off (0), full (1), the good side (2)
uint8_t rdSpMove = 0;                  // yours' special (MOVE_TBL): rushSpecialMove()
uint32_t rdSayT = 0, rdSayMs = 1300;   // the word over the field (rushSay())
char rdSayBuf[64] = "";
struct RdWord { char text[64]; uint8_t col, rank; uint32_t ms; };
RdWord rdWords[3];                     // ...the ones waiting their turn (rushSay())
uint8_t rdWordsN = 0;
uint8_t rdSayCol = 0, rdSayRank = 0;
bool rdUseShown = false;               // the special's first time ready this game: how to let it go, not just READY
StrId rdReadySub = S_RD_READY;         // ...the words under its move's name as it drops in (rdReadyFx())
uint8_t rdBtnAt = 2;                   // the special's button: over the lake (2: Fedor's pick, the berry pile clear of it),
                                       // under yours (0), on the hill (1): RDBTN n
bool rdBtnTouch = false;               // this finger came down on the special's button: it doesn't steer
uint32_t fishBotT = 0;
uint32_t gBacklightFlashUntil = 0;     // the Knomi's backlight to full until then (the bite; too tight)
int16_t gBacklightNow = -1;            // the brightness the backlight was last set to (updateBrightness()); -1: set it again
// a PikaSurf duel with a buddy (BK_SURF): both on the same course (the session id is the seed), each
// sending where it is and its time; the buddy rides alongside in Pikachu's place. Whoever lasts longer
// wins; the first to crash waits for the other, then both go back to Play together
bool surfDuel = false, surfTheirDone = false;
uint32_t surfDuelT = 0, surfSendT = 0, surfTheirMsgT = 0, surfTheirCrashT = 0, surfDuelDoneT = 0;
float surfTheirX = 0, surfTheirShownX = 0;
uint16_t surfTheir10 = 0;  // their time in tenths of a second, as they last said: surfing, or final
#define SURF_DUEL_READY_MS 1800UL  // "get ready", as the other games with a buddy
#define SURF_DUEL_SEND_MS 200UL    // where you are, this often (each one says it all: a lost one doesn't matter)
#define SURF_DUEL_GONE_MS 10000UL  // nothing from them this long: they've gone
// dnHeld: the finger down now walked while held where it touched (no swipe up out of the game on its lift);
// dnTouchWalked: it walked at all, the step as it touched too (its lift does nothing more)
bool dungeonOpen = false, dnBot = false, dnNewHi = false, dnHeld = false, dnTouchWalked = false;
DnState dn;
// the finds (dungeon_v2.h): the bag open, its slot picked with the keys or the button (-1 none); the last one used and
// when (its rings, its line); the last one picked up and when (its panel); a line of its own (the bag full, one used)
// and when; after the first find of a game, when "Tap your Pokemon!" comes
bool dnBagOpen = false, dnTaught = false;
int8_t dnBagSel = -1, dnUsedKind = -1, dnGotKind = -1;
uint32_t dnUseT = 0, dnGotT = 0, dnMsgT = 0, dnHintT = 0;
char dnMsg[48];

// buddy: another PokeKnomiGochi on the same wifi
enum BuddySession : uint8_t { BS_IDLE, BS_INVITING, BS_INVITED, BS_SYNC, BS_BATTLE, BS_TRADE, BS_PLAY };
enum TradePhase : uint8_t { TR_PICK, TR_WAIT, TR_REVIEW, TR_WAITC, TR_DONE };
BuddyPeer bPeers[BUDDY_MAX];  // everyone around (buddy.h)
uint8_t bCur = 0;            // the one in the buddy menu, and in any battle or trade
bool buddyFake = false;  // FAKEBUDDY (test mode): a buddy without a network, for screenshots
PmdMon buddyPmd[BUDDY_MAX];  // each buddy's sprite, by slot
int16_t buddyPmdDex[BUDDY_MAX] = {};
BuddySession bsState = BS_IDLE;
uint8_t bsKind = 0;
uint32_t bsId = 0, bsT = 0, bsResendT = 0, buddyHelloT = 0;
bool buddyMenuOpen = false;
bool partyOpen = false;  // the Party Boost screen: who is around and what it gives
// V2: after "keep form", how to evolve it later (pet.evoHintUntil) (the goodbye's "stay together" had one too, before
// the Lv 100 Club: no one says goodbye now)
#define FAR_HINT_ON timeLeft(pet.evoHintUntil)
#define FAR_HINT1 S_EVO_HINT1
bool partyVisitor = false;  // ...showing the visitor's stats
bool partyVisitorOnly = false;  // ...opened by tapping the visitor at home: closing goes home, not to the list
uint8_t buddyPage = 1;      // the buddy view: 0 its stats, 1 Battle/Trade/Play
bool buddyFromParty = false;  // opened from Party Boost: closing goes back there
// With a buddy or the visitor around, ATK, DEF and SPD in wild battles: the same however many are
// around, so extra browsers or devices don't stack it (energy also drains a quarter slower: pet.cpp)
#define PARTY_STAT_BONUS 2
bool playMenuOpen = false;  // "Play together": the games to play with the buddy of the menu
// Who's That? Showdown: the quiz against a buddy, best of SD_ROUNDS (buddy.h)
enum SdPhase : uint8_t { SD_READY, SD_ASK, SD_REVEAL, SD_DONE };
bool sdOpen = false, sdHost = false, sdRewarded = false;
SdPhase sdPhase = SD_READY;
uint8_t sdRound = 0, sdWho = 0, sdHostScore = 0, sdGuestScore = 0;  // sdWho: SD_NOBODY/SD_HOST/SD_GUEST
int16_t sdAnswer = 0, sdOpts[3] = {};
int8_t sdMyPick = -1, sdTheirPick = -1;
uint16_t sdMyMs = 0, sdTheirMs = 0;
bool sdTheirIn = false;
uint32_t sdT = 0, sdAskT = 0, sdFirstRightT = 0, sdSendT = 0;
// Volley Ball (volley.h): the ball is on one board at a time; over the net it goes to the other
enum VbPhase : uint8_t { VB_READY, VB_PLAY, VB_AWAY, VB_SERVE, VB_POINTED, VB_DONE };
bool vbOpen = false, vbHost = false, vbRewarded = false, vbMineLast = false;
VbPhase vbPhase = VB_READY;
VbBall vbBall;
float vbPadX = 233, vbSpeed0 = VB_SPEED0;
float vbPadVX = 0;  // the paddle's speed, px/s, smoothed: it runs that way, or faces you when still
uint8_t vbMine = 0, vbTheirs = 0, vbSeqOut = 0, vbSeqIn = 0xFF;
bool vbOutPending = false, vbMissPending = false;  // a crossing / a point not acknowledged yet
VbBall vbOut;                                      // the crossing being sent
uint32_t vbT = 0, vbStepT = 0, vbSendT = 0;
bool vbBot = false;  // test mode: the paddle chases the ball, at a limited speed (VBBOT)
char buddyNote[44] = "";
uint32_t buddyNoteUntil = 0;
bool bPvp = false, bPvpGone = false;   // this battle is against the buddy
bool bRunFailed = false;               // tried to run and couldn't: no running for the rest of this fight
uint32_t bRng = 0;
uint8_t bPvpTurn = 0, bPvpMine = 0, bPvpMinePrev = 0;
int16_t bPvpFoeTurn = -1;              // buddy's turn and move, when they arrive
uint8_t bPvpFoeMove = 0;
bool tradeOpen = false;
TradePhase trPhase = TR_PICK;
int16_t trMine = 0, trTheirs = 0;
bool trMineShiny = false, trTheirsShiny = false;  // which form of each is traded
uint8_t trTheirsStars = 0;  // their form's stars, sent in the offer's level (0: an older version, rolled on arrival)
// 2.3.3: a raised one in the trade, with its level. Yours: what you picked is one that waits in your Pokedex. Theirs:
// its record (pet.cpp keptPack()), its level, and whether it can't come in (one of its form raised here already)
bool trMineRaised = false, trTheirsRaised = false, trTheirsBlocked = false;
uint8_t trTheirsRec[KEPT_REC];
uint16_t trTheirsLevel = 0;
int trPage = 0;
bool trTheirConfirm = false;
uint32_t trT = 0;
uint32_t dnOverT = 0, dnStepT = 0, dnHoldT = 0, dnHurtT = 0, dnHitT = 0;
uint16_t dnHoldWait = 0;              // a held finger's next step: this long after its last (dungeonHold())
int8_t dnHoldDx = 0, dnHoldDy = 0;    // ...and the way it was walking
float dnCamX = 0, dnCamY = 0;
uint8_t dnScale = 2;
RunState run;
uint32_t runLast = 0, runOverT = 0, runFrames = 0;
uint8_t runScale = 2;
float ballX, ballY, ballVX, ballVY, gamePetX, gamePetVX = 0;
uint8_t ballKind = 0;         // which berry falls: Razz, Oran or Pinap
int8_t ballSpin = 1;          // which way it turns as it falls
uint32_t ballSpawnT = 0;
#define TC_SPIN_DEG_MS 0.09f  // a slow turn: about a quarter of a turn a second
uint32_t gameStartT = 0;
uint32_t lastGameStep = 0;  // last call to stepGame(): physics by real time, not per frame
uint8_t gameScore, gameMisses;
float hitX, hitY;             // last hit (impact ring)
uint32_t hitTime = 0;
bool gameNewHi = false;

// battle against a wild foe (trains strength and fills the pokedex)
enum BattlePhase : uint8_t { BP_TIRED, BP_INTRO, BP_LEARNED, BP_CHOOSE, BP_WAIT, BP_ATTACK, BP_HIT, BP_EFFECT, BP_RAN, BP_FOE_RAN, BP_END,
                            BP_AIM, BP_THROW, BP_MISS, BP_SHAKE, BP_BROKE, BP_CAUGHT, BP_RESULT, BP_FLED };
bool battleOpen = false;
BattlePhase bPhase = BP_INTRO;
uint32_t bPhaseT = 0;
BtlFighter bMe, bFoe;
PmdMon wildPmd;
float bShownMe = 0, bShownFoe = 0;  // on-screen HP: drops gradually down to the real value
struct { bool mine; uint8_t move; } bTurn[2];
uint8_t bStep = 0, bLastEff = 2;
uint8_t bGain = 0;
bool bWon = false;
BtlMoves bMeMoves, bFoeMoves;
uint8_t bLearned = 0;  // the move announced by BP_LEARNED
float bBallX = 233, bFoeX = 233;  // capture: position of the throw and of the foe
uint8_t bBalls = 0;
bool bFoeShiny = false;     // a shiny wild one: catching it registers the shiny form
bool bNextShiny = false;    // WILD <dex> S (testing): the next wild one is shiny
uint32_t bBallT = 0;

// the 9 species with their own sprite in flash (fallback without SD): dex -> index
int flashIdxForDex(int16_t dex) {
  static const int8_t IDX[10] = { -1, 3, 4, 5, 0, 1, 2, 6, 7, 8 };
  return (dex >= 1 && dex <= 9) ? IDX[dex] : -1;
}

#define CX 233  // center of the round screen
#define CY 233
#define PET_CY 202  // vertical center of the sprite

static const uint16_t INK_K = 0x18C4;  // spriteColor('k')

// icon buttons following the bottom arc of the round screen
// (the outer ones sit higher so they don't leave the circle)
struct Btn {
  int16_t cx, cy;
  const char *const *icon;
};
// on an arc of radius 260 around (233, 150), spaced by each icon's body (rows 6-15: the handheld is
// narrower than the bag; the moon's zZ left out), so the gaps look the same, 10-13 px. The drop is the
// narrowest, so the row ends a little further in on the right. Moving them, keep both: the arc, and
// equal gaps between the bodies (not the centres).
#define BTN_COUNT 5
#define HOME_PANEL_Y 296  // the bottom panel: the bars, then the icons
// V2: on a circle round the screen's own centre (layout_v2.h), so each is as far from the edge; the moon's
// zZ are orange
Btn buttons[BTN_COUNT] = {  // (what each does is still by its number: 0 the bag, 1 the games, 2 the map...)
  { V2_BTN[2][0], V2_BTN[2][1], SPR_HOME_BAG },    // in the middle (layout_v2.h)
  { V2_BTN[0][0], V2_BTN[0][1], SPR_V2_HOME_GB },  // a Game Boy, its own colours (sprites_v2.h), on the left
  { V2_BTN[1][0], V2_BTN[1][1], SPR_HOME_MAP },
  { V2_BTN[3][0], V2_BTN[3][1], SPR_HOME_MOON_V2 },
  { V2_BTN[4][0], V2_BTN[4][1], SPR_HOME_DROP },
};
#define BTN_LIGHT 3  // the one that still works while it sleeps
#define BTN_HALF V2_ICON_HALF  // V2: the 72x72 icon (HOME_ICON_N at 4x)
#define BTN_HIT 44             // ...and a touch that much bigger

// the icon under a touch: the closest one within BTN_HIT (-1: none)
int buttonAt(int16_t x, int16_t y) {
  int best = -1, bestD = BTN_HIT * BTN_HIT + 1;
  for (int i = 0; i < BTN_COUNT; i++) {
    int dx = x - buttons[i].cx, dy = y - buttons[i].cy, d = dx * dx + dy * dy;
    if (d < bestD) { best = i; bestD = d; }
  }
  return best;
}

// night mode stars
static const uint16_t STARS[][2] = { {120,140},{330,120},{370,210},{95,230},{280,90},{160,95} };

bool wasPressed = false;
// V2: the evolve and goodbye buttons under the pet, over the icons (v2b-evolve.png)
#define EVO_BTN_W 200
#define EVO_BTN_H 52
#define EVO_BTN_X (CX - EVO_BTN_W / 2)
#define EVO_BTN_Y 262  // (under the feet, which are 32 higher: 292 and 290 before)
// ...and under it NOT NOW, in grey (Fedor: "the initial evolve button ... should be accompanied with a "not now"
// button in gray"): it keeps the form, as KEEP FORM does. Off both, a tap does nothing: a slip doesn't decide
#define EVO_NO_W 200
#define EVO_NO_H 44
#define EVO_NO_X (CX - EVO_NO_W / 2)
#define EVO_NO_Y 328
#define EVO_DECLINE_IF if (x >= EVO_NO_X - 6 && x <= EVO_NO_X + EVO_NO_W + 6 && y >= EVO_NO_Y - 6 && y <= EVO_NO_Y + EVO_NO_H + 6)
#define FAR_BTN_W 380
#define FAR_BTN_H 56
#define FAR_BTN_X (CX - FAR_BTN_W / 2)
#define FAR_BTN_Y 260
// the CST9217 signals on the INT pin when there is touch data; we use it to avoid
// reading the I2C bus while the chip is asleep (that read hung for ~1s)
volatile bool gTouchIrq = false;
void IRAM_ATTR touchIsr() {
  gTouchIrq = true;
#ifdef BOARD_WS21
  if (!gWs21TouchEdge) gWs21TouchEdgeMs = millis();
  gWs21TouchEdge = true;  // (its touch task reads the chip: ws21_hal.h)
#endif
}
uint32_t lastRender = 0;
uint32_t sdEpoch = 0;  // +1 every time the SD is reloaded (thumbnails change)
// AMOLED protection: dimmed on inactivity
uint32_t lastInteract = 0;
uint32_t v2PlayInputAt = 0;  // V2: the last touch, tilt or key held (only time played earns a Repel: repel_v2.h)
uint8_t dimStage = 0;        // 0 awake, 1 dimmed (90s), 2 nearly off (5min)
bool swallowGesture = false; // the touch that wakes it does nothing
extern bool gTapOnDown;       // controls act on the touch or click, not its lift (handleTouch())
uint32_t confirmUntil = 0;  // "release?" dialog active until this millis
#ifdef BOARD_KNOMI_V2
uint32_t gBtnSimUntil = 0;  // simulated press of the physical button (serial console)
#endif
bool v2RadialOpen = false;    // V2: the radial menu, a hold on the Pokemon (radial_v2.h)
int8_t v2RadialHover = -1;   // its section under the finger
static void v2RadialStart();
#ifdef BOARD_HOST
void v2HoverUpdate();   // V2 on a computer and the web: the control under the mouse, lifted (hover_v2.h)
void v2KbTyped();       // ...and the keys typed on it, while a keyboard is open (menus_v2.h)
void v2HoverOverlay();
#endif
static int v2RadialAt(int16_t x, int16_t y);
void v2GamesToCarts();  // (menus_v2.h: from a game's page back to the cartridges)
void v2GamesToBoard(int g);  // (menus_v2.h: to game g's leaderboard page)
#if HAS_MUSIC
static void v2SoundPage();  // (sound_v2.h)
static void v2SoundTap(int16_t x, int16_t y);
static bool v2SoundPress(int16_t x, int16_t y, PressTarget &t);
#endif
static void v2RadialLift(int16_t x, int16_t y);
bool v2ResetSure = false;    // V2: ERASE EVERYTHING was tapped once; the question now asks "Are you sure?"
uint32_t v2ResetSureT = 0;
uint8_t choiceKind = 0;     // decision dialog: 0 none, 1 evolution, 2 farewell, 3 delete save, 4 runaway
uint32_t choiceUntil = 0;   // closes by itself at this millis
int16_t tX0, tY0, tXl, tYl; // gesture in progress (start and last position)
uint32_t tStart = 0;
bool holdFired = false;

#ifdef BOARD_WS21
#include <driver/i2c_master.h>
#include <esp_memory_utils.h>
// The I2C driver asks for its memory (the bus with the lock its interrupt takes, each chip's handle) as "any memory",
// and with PSRAM in the heap that's PSRAM, in among the frames and the DMA. The touch task crashed on it three times:
// a LoadProhibited (2026-11-23, the bus overwritten with dark pixels), an I2C interrupt panic (11-24) and
// "spinlock_release ... lock->count < 0x100" (11-26, in front of a group: "it was crashing on me"), each time with the
// bus at 0x3c202edc, just before the first frame. So at boot all of PSRAM is held for a moment while the bus starts and
// each chip on it gets its handle (a one-byte read makes one, answered or not): they land in internal RAM, out of
// reach of anything drawn or copied into PSRAM. Before anything else uses the bus.
static void ws21WireBegin() {
  void *hold[48];
  int n = 0;
  while (n < 48) {
    const size_t big = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    void *p = big ? heap_caps_malloc(big, MALLOC_CAP_SPIRAM) : nullptr;
    if (!p) break;
    hold[n++] = p;
  }
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setTimeOut(50);
  // the touch (CST820), the expander (TCA9554), the IMU (QMI8658), the codec (ES8311, audio.cpp), the clock (PCF85063,
  // rtcbat.cpp)
  static const uint8_t chips[] = { TOUCH_I2C_ADDR, EXIO_ADDR, IMU_I2C_ADDR, 0x18, 0x51 };
  for (uint8_t a : chips) Wire.requestFrom(a, (uint8_t)1);
  for (int i = 0; i < n; i++) heap_caps_free(hold[i]);
  i2c_master_bus_handle_t bus = nullptr;
  i2c_master_get_bus_handle(I2C_NUM_0, &bus);
  Serial.printf("i2c: bus at %p, %s (PSRAM held in %d pieces)\n", bus, esp_ptr_external_ram(bus) ? "IN PSRAM" : "internal RAM", n);
}
#endif

// The screen again after the board turned (or a console setting for it changed), nothing drawn: on the XL the
// picture last shown, turned the new way (ws21_hal.h reshow(): a flush there could show a frame from three back);
// elsewhere the canvas, which always holds it
void screenReshow() {
#if defined(BOARD_WS21) || defined(BOARD_HOST)  // (the computers: a flush, but in the host test's XL frames, host_hal.h)
  gfx->reshow();
#else
  gfx->flush();
#endif
}

int16_t gPmdCeil = -1;       // how high a Pokemon may reach where it is drawn now; a taller one stands lower (drawPmdActM)
bool gPmdCeilMid = false;    // ...by its usual frame height, not its tallest (the wild one in a battle)
int partyOthers();           // (the balloons' count, menus_v2.h)
int partyAtHome();           // (who stands at home with yours, starter_v2.h)
int8_t homeWho = -2;         // the friend beside yours at home: a buddy's slot, -1 the visitor, -2 nobody (homeTick)
uint8_t homePhase = 0;       // HOME_STAY, HOME_OUT (walking off for the next), HOME_IN (walking in)
uint32_t homeT = 0;          // when it took the spot, or started walking
int homeX(uint32_t now, int *dir);
int homeMineX();             // where yours stands with a friend at home, and the friend: never over yours (homePlace)
int homeGuestX();
int homeGuestScale();
int homeBalloonsX();
int partyFriends(int8_t *who);  // (the yard's order)
bool visitorHere();
#define HOME_TURN_MS (3UL * 60 * 1000)  // each friend's turn beside yours, with two or more around
#define HOME_WALK_MS 2500UL             // walking off, then the next walking in (as the visitor comes: VISIT_ENTER_MS)
enum { HOME_STAY, HOME_OUT, HOME_IN };
#include "src/gridsnap.h"  // the pixel grid: boxes and discs in 2 px cells (here, past the first function: the
                           // Arduino builder puts its prototypes before the first function it meets)
#include "src/startup_v2.h"  // V2: the start-up: the logo drops in, pings and gleams, a circle opens onto the game

void setup() {
  Serial.setRxBufferSize(8192);  // the SD transfer arrives in 2 KB blocks
  Serial.begin(115200);
  // CRITICAL: without this, Serial.print BLOCKS the game when no
  // serial monitor is open on the host (the USB CDC TX buffer fills up
  // and nobody drains it) -> with timeout 0 messages are dropped
#ifndef BOARD_KNOMI_V2  // the Knomi sends serial through a CH340 (UART0): it never blocks (the Waveshare 2.1 a CH343)
  Serial.setTxTimeoutMs(0);
#endif
  Serial.printf("Catch 151 fw v%s\n", FW_VERSION);
  tlsMemBegin();  // mbedTLS's memory in PSRAM, before any HTTPS (tls_mem.cpp: 2.3.0's Knomis never connected)
  saveMigrate();  // V2: a save from before the rename is carried over first (savename.h)
  loadLang();  // saved language (ES by default)
  holidaysLoad();  // V2: the Holidays switch
#ifdef BOARD_KNOMI_V2
  autoUpdateLoad();  // (Wi-Fi updates are the Knomi's)
  otaBoot(FW_VERSION);  // (the last one installed started? else it's put in by hand only: ota.h)
#endif
#ifdef BOARD_WS21
  ws21WireBegin();  // (the I2C driver's memory in internal RAM)
#else
  Wire.begin(IIC_SDA, IIC_SCL);
#endif
  // CST9217 (touch), AXP2101 (PMU) y PCF85063 (RTC) share this I2C bus.
  // Safety net for PMU/RTC (SensorLib does NOT honor this timeout on the
  // touch; the sleeping-touch hang is solved by gating on INT, see
  // handleTouch).
  Wire.setTimeOut(50);

  // CRITICAL: power on the panel supply (BLDO1=OLED VDD 3.3V) BEFORE
  // initializing the display. If the PMU was reset (total drain), this rail
  // stays OFF and the screen looks black even though the rest of the board works.
  pmuEnablePanel();

  // QSPI at 80MHz (default 40): the framebuffer flush is the fps
  // bottleneck (~56ms at 40MHz). If the panel shows garbage, drop back to 40M.
  if (!gfx->begin(80000000)) Serial.println("gfx->begin() failed");
#ifdef BOARD_WS21
  gpio_hold_dis((gpio_num_t)LCD_BL);  // (a hold left by a test build of 2026-12-12 would keep the backlight off)
#endif
  panel->setBrightness(180);
  applyLangFont();  // font for the saved language (classic except CJK)

  touch.setPins(TP_RESET, TP_INT);
  bool touchOk = false;
  for (int i = 0; i < 3 && !touchOk; i++) {  // sometimes fails on the first attempt
    touchOk = touch.begin(Wire, TOUCH_ADDR, IIC_SDA, IIC_SCL);
    if (!touchOk) delay(150);
  }
  if (!touchOk) Serial.println("CST9217 not detected");
  // begin() leaves the chip in command mode (it reads the identity and stays there);
  // a hardware reset is needed for it to report touches again
  touch.reset();
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);  // the panel is mounted rotated 180 degrees
  // INT active-low: fires when there is data. Gates I2C reads (see loop)
  pinMode(TP_INT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TP_INT), touchIsr, FALLING);

#ifdef BOARD_KNOMI_V2
  pinMode(KNOMI_BTN_PIN, INPUT_PULLUP);
  if (!accel.begin(Wire)) Serial.println("LIS2DW12 not detected");
#endif
  pet.begin();
  cloudBegin(pet, cloudPlatform(), buddyNetId());  // save codes: this game's code, if it has one
  sdBegin();
  thumbs.load();

  // real clock: applies the time it was off
  rtcBegin();
  batBegin();
  pwrSetup();
  uint32_t e = rtcEpoch();
  if (e == 0) {
    // Without a backup battery, the PCF85063 loses the time when power is
    // cut. Always seeding the fixed date would make game time GO BACKWARDS
    // relative to what was already saved, and that breaks the streak, the age and the
    // scene time. It is seeded with the last time seen, if later, so
    // that time never goes backwards. The minutes spent off are lost
    // anyway (without an RTC there is no way to know them), but nothing gets out of sync.
    uint32_t seed = 1767225600UL;             // truly blank RTC
    uint32_t seen = pet.savedEpoch();         // uses the NVS that pet already has open
    if (seen > seed) seed = seen;
    rtcSetSeed(seed);
    e = rtcEpoch();
    Serial.printf("RTC has no time: seeded to %u%s\n", seed,
                  seen > 1767225600UL ? " (from the last saved time)" : "");
  }
#ifdef BOARD_HOST
  pet.noteTime(e);  // the computer's clock can be set by anyone: time away waits for the time server
#else
  pet.syncClock(e);
#endif

  audioBegin();  // ES8311 + I2S + amplificador
  v2StartupBegin();  // V2: the start-up plays from the first frame: the logo drops in and pings (startup_v2.h)

  lastInteract = millis();
}

// load/unload the SD sprite when the species changes
void ensureMon() {
  if (pet.speciesId == monFor && monShinyFor == pet.shiny && !sdDirty) return;
  // freshly received files may include a new thumbs.bin, which was
  // only loaded in setup(): without this it didn't show in the gallery until reboot
  if (sdDirty) { thumbs.unload(); thumbs.load(); sdEpoch++; }
  sdDirty = false;
  monFor = pet.speciesId;
  monShinyFor = pet.shiny;
  mon.unload();
  pmd.unload();
  beh.x = beh.targetX = 233;
  beh.mode = 0;
  beh.until = 0;
  if (pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT) {
    pmd.load(pet.speciesId, pet.shiny);          // main: PMD
    if (!pmd.loaded) mon.load(pet.speciesId, pet.shiny);  // fallback: B/W
  }
}

static bool v2Sliding();  // V2: a menu's page sliding (slide_v2.h, with the scene)
// loop timing, for lag reports: the slowest pass since the last HEALTH line, and its parts
static uint32_t loopNetMs = 0, loopDrawMs = 0, loopMaxMs = 0, loopSlowCount = 0;
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
static uint32_t gProfRenders = 0, gProfRenderMs = 0, gProfRenderMax = 0, gProfFrom = 0;  // the console's FPS (both boards)
static uint32_t gProfSnowUs = 0, gProfHatUs = 0;  // ...and the holidays' share of it: the snow's, the hats' (us)
static uint32_t gProfHatLearnUs = 0;               // ...of the hats', working out where they go on new frames (us)
#endif

void loopTiming(uint32_t start) {
  uint32_t total = millis() - start;
  if (total > loopMaxMs) loopMaxMs = total;
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
  if (total > 150) {  // a hitch you can feel
    loopSlowCount++;
    Serial.printf("SLOW loop=%lu net=%lu draw=%lu heap=%u\n", (unsigned long)total, (unsigned long)loopNetMs,
                  (unsigned long)loopDrawMs, ESP.getFreeHeap());
  }
#endif
}

static void v2RepelTick(uint32_t now);  // V2: minigame time earns Repels (repel_v2.h, included with the scene)
static void v2HolidaySet(int v);        // V2: the holidays by the date (-1), off (0) or on (1) (holiday_v2.h)
#ifdef BOARD_HOST
static void v2HatDump();                // V2 host: every hat's place, a line a frame (holiday_v2.h)
#endif
static bool v2AboutQrOpen();            // V2: a link's QR code is over the About page (about_v2.h)
#if HAS_MUSIC
static uint8_t v2MusicPick(uint32_t now);  // V2: the music this screen wants (music_v2.h, included with the scene)
static void v2MusicForce(int track);       // ...or one track whatever the screen (the console's MUSIC)
static void v2SayPet();                    // ...and a Pokemon's cry: petted, after a win, in the Pokedex
static void v2SayWin();
static void v2SayDex();
#endif
#ifdef BOARD_WS21
// the screen now, in a few words, for the log (ws21GuardCheck())
static const char *ws21ScreenNow() {
  static char b[96];
  snprintf(b, sizeof(b), "%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s(zone %d)", battleOpen ? "battle " : "", pinOpen ? "pinball " : "",
           psOpen ? "picsnap " : rdOpen ? "rushdefend " : "", bmOpen ? "berrymatch " : "", fishOpen ? "fishing " : "", surfOpen ? "surf " : "",
           runOpen ? "run " : "", dungeonOpen ? "dungeon " : "", quizOpen ? "quiz " : "", gameOpen ? "tiltcatch " : "",
           vbOpen ? "volley " : "", sdOpen ? "showdown " : "", gamesMenuOpen ? "gamesmenu " : "", galleryOpen ? "pokedex " : "",
           cardOpen ? "card " : "", v2RadialOpen ? "radial " : "", introCard >= 0 ? "howto " : "", v2Sliding() ? "sliding " : "",
           (int)zoneScreen);
  return b;
}
#endif
void loop() {
  uint32_t now = millis();
  uint32_t loopStart = now;
  loopNetMs = loopDrawMs = 0;
  pet.resting = partyOpen && !partyVisitor;  // the yard: rest, as asleep, without the dim screen (Pet::tick)
  pet.update(now);
#ifdef BOARD_WS21
  batTick();  // the cell, twice a second: whether it charges
  static uint32_t guardT = 0;
  if (now - guardT >= 1000) {  // anything drawn past a picture's edge (ws21_hal.h), and in which screen
    guardT = now;
    if (gfx) ws21GuardCheck(ws21ScreenNow());
  }
#endif

  // the amplifier follows the sleep state (the call returns early if unchanged).
  // This covers every path: the light button, night sleep and the one that arrives
  // applied from offline progression.
  audioSetSleeping(pet.sleeping);

  // plays a sound when the pet becomes ready to evolve
  // (includes the case of qualifying on waking). canEvolveNow is false while asleep.
  static bool wasEvoReady = false;
  bool evoReady = pet.wantEvolveButton();
  if (evoReady && !wasEvoReady) sfxPlay(SFX_MEDAL);
  wasEvoReady = evoReady;
  // grim warning when the pet is about to run away from neglect
  static bool wasRunReady = false;
  bool runReady = pet.canRunawayNow();
  if (runReady && !wasRunReady) sfxPlay(SFX_DENY);
  wasRunReady = runReady;

  handleTouch();
#if defined(BOARD_HOST)
  v2HoverUpdate();  // V2 on a computer and the web: what's under the mouse (hover_v2.h)
  v2KbTyped();      // ...and what's typed on its keyboard, while one of the game's keyboards is open (menus_v2.h)
#endif
  v2RepelTick(now);  // V2: every second of a minigame played counts toward a Repel
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
  autoRotateTick(now);
#endif
  visitTick(now);
  uint32_t netT = millis();
  buddyTick(now);
  // the save code's next request, if one is due (cloud.cpp). A board's pauses the relay a few seconds: only with nothing
  // being played that would notice (the screen dimmed, the home, Settings, its own screens, the starters)
  cloudNetMayRun(screenOff || dimStage >= 1 || onMainScreen() || clockOpen || cloudView() != CV_NONE || pet.awaitingStarter());
  cloudLoop(now);
  loopNetMs = millis() - netT;
  handleSerial();
  ensureMon();

  // short PWR press: screen on/off
  static uint32_t lastPwr = 0;
  if (now - lastPwr > 250) {
    lastPwr = now;
    if (pwrShortPressed()) {
      screenOff = !screenOff;
      if (!screenOff) wakeUI();
      else cloudPause();  // put away: its last minutes to the server, if they changed
    }
  }
#ifdef BOARD_KNOMI_V2
  handleKnomiButton(now);
  wifiSetupPoll();
  if (wifiSetupState() != WS_OFF) lastInteract = now;  // don't let it switch off while being configured
#endif

  updateBrightness(now);

  // battery at the safe limit (no USB): the game is saved and the PMU is powered off before the
  // cell drops further; the RTC keeps the time
  if (batShouldShutdown() && !usbPresent()) {
    pet.flushSave();
    panel->setBrightness(0);
    batPowerOff();
  }

  // flushes the periodic autosave ONLY with the screen dimmed/off or
  // asleep: the NVS write freezes both cores for ~1s (flash cache off),
  // and here there is no animation to cut off nor finger waiting for a response. After 90s
  // of inactivity the screen already dims, so it flushes right away; active use
  // persists anyway through each action's saves (eat/play/...).
  if (pet.savePending() && (screenOff || dimStage >= 1 || pet.sleeping)) {
    pet.flushSave();
  }

#ifdef BOARD_KNOMI_V2
  uint8_t clk = clockPoll();
  if (clk == CLOCK_TRUSTED) {  // network time: applies the time spent off, as it measures it
    pet.trustedTime(clockUtc(), rtcEpoch(), !clockWasSeed());  // a made-up seed measures nothing
    if (clockOpen && !clockEdited) clockLoadNow();  // the open time screen also picks it up
  } else if (clk == CLOCK_GAP) {  // the host slept: its monotonic clock knows for how long
    pet.awayMinutes(clockGapMin());
  }
  pet.clockTrusted = clockFromNetwork();

  // Wi-Fi updates: this firmware is confirmed once it has run 30 s (a broken update rolls
  // back), and a new one is looked for once a day (V2: every hour), only with the screen dimmed: the
  // check holds the loop for a second or two
  static bool bootConfirmed = false;
  if (!bootConfirmed && now > 30000) {
    bootConfirmed = true;
    otaConfirmBoot();
  }
  static uint32_t lastOtaCheck = 0;
  uint32_t otaDue = !lastOtaCheck ? OTA_FIRST_CHECK_MS : otaState() == OTA_FAILED ? 3600000UL : OTA_CHECK_V2_MS;
  if ((screenOff || dimStage >= 1) && buddyNetUp() && !pet.ceremony && now - lastOtaCheck >= otaDue) {
    lastOtaCheck = now ? now : 1;
    otaCheck(FW_VERSION);
  }
  // auto-update: the version found (by that check, or by hand) goes in while nobody's using the Knomi:
  // the screen dimmed, the home screen showing, nothing being decided or played with a buddy. Only by
  // day, with the pet awake: the restart lights the screen, and not in a dark bedroom. One try an hour:
  // a failed one (no Wi-Fi) doesn't hold it in a loop. The pet's save is never touched by it.
  static uint32_t autoTriedT = 0;
  // V2: from any screen a restart loses nothing on (Fedor: "the knomi finds the update but never auto install it":
  // menus stay open when left alone, and only the light wakes the pet), and asleep in the middle of the day (otaAutoNow())
  bool otaBusy = pet.ceremony || choiceKind || confirmUntil || bsState != BS_IDLE || gameOpen || runOpen || surfOpen || fishOpen || pinOpen ||
                 bmOpen || psOpen || rdOpen || dungeonOpen || battleOpen || quizOpen || vbOpen || sdOpen || tradeOpen || kbOpen ||
                 wifiSetupState() != WS_OFF || towerClimbing();
#define OTA_AUTO_WHEN otaAutoNow(screenOff || dimStage >= 1, otaBusy, pet.sleeping, sceneHour())
  if (autoUpdate && otaState() == OTA_AVAILABLE && otaAutoOk() && OTA_AUTO_WHEN &&
      (!autoTriedT || now - autoTriedT > 3600000UL)) {
    autoTriedT = now ? now : 1;
    Serial.printf("ota: auto-update to %s\n", otaNewVersion());
    startUpdate(true);
  }
#endif

  // records the real time every 30 s (persisted on each game save)
  static uint32_t lastClock = 0;
  if (now - lastClock > 30000) {
    lastClock = now;
    pet.noteTime(rtcEpoch());  // and moves the day on at midnight (Pet::advanceDay)
  }

  // health heartbeat every 5 min (for the soak test; dropped if there is no monitor)
  static uint32_t lastHealth = 0;
  if (now - lastHealth > 300000) {
    lastHealth = now;
    Serial.printf("HEALTH up=%lus heap=%u min=%u bat=%d%% mv=%d chg=%d usb=%d dim=%u off=%d slowest=%lums slow=%lu\n",
                  (unsigned long)(now / 1000), ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                  batPercent(), batMillivolts(), batCharging() ? 1 : 0,
                  usbPresent() ? 1 : 0, dimStage, screenOff ? 1 : 0, (unsigned long)loopMaxMs,
                  (unsigned long)loopSlowCount);
    loopMaxMs = loopSlowCount = 0;
  }

  // Draw rate (power.h): 10 fps while the pet is in use, lower the longer it goes untouched,
  // 85 ms in game/arcade (safe margin so the redraw doesn't overlap the DMA send of the previous
  // frame: at 40-65 ms it overlapped and caused black flashes).
  // With the screen off nothing is drawn: at brightness 0 nothing is visible, but the redraw and the
  // DMA flush of the canvas framebuffer kept running at 10 fps, and measured that is 70 ms of
  // work per 100 (46 of them just the flush). Each render repaints the whole scene,
  // so nothing is left half-done; and since lastRender stays frozen, the first
  // frame after waking goes out immediately.
  PowerCtx pc = powerCtx(millis());
  audioSetIdle(!amplifierWanted(pc));  // the amplifier draws power at idle
#if HAS_MUSIC
  musicWant(v2MusicPick(now));  // V2: the music follows the screen
#endif
  batSetPollMs(powerCacheMs(pc));
  uint32_t interval = frameIntervalMs(pc);
#ifdef BOARD_HOST
  if (interval > 150) interval = 150;  // no battery to protect, the pet stays alive at idle
#endif
  if (interval && v2Sliding()) interval = V2_SLIDE_FRAME_MS;  // V2: a page sliding (slide_v2.h)
  if (interval && v2StartupOn()) interval = SU_FRAME_MS;  // V2: the start-up (startup_v2.h)
  bool drewFrame = false;
  // a medal or streak earned away from home (in a battle, a game...) slides down once you're back
  if (now - lastCelebDraw > CELEB_HOLD_MS) pet.holdCelebration();
  if (interval && now - lastRender >= interval) {
    lastRender = now;
    uint32_t drawT = millis();
    drewFrame = render();
    loopDrawMs = millis() - drawT;
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
    gProfRenders++;
    gProfRenderMs += loopDrawMs;
    if (loopDrawMs > gProfRenderMax) gProfRenderMax = loopDrawMs;
#endif
  }
  loopTiming(loopStart);
  // yields the CPU on passes that don't draw: without this the loop spins at full speed
  // between frames; 1 ms is unnoticeable on touch (read every 20 ms) and the frame isn't delayed
  if (!drewFrame) idleWait(pc);
}

// current power state (see power.h)
PowerCtx powerCtx(uint32_t now) {
  PowerCtx c;
  c.idleMs = idleSince(now, lastInteract);
  c.screenOff = screenOff;
  c.sleeping = pet.sleeping;
  // V2: asleep, only the home is dim; a menu opened over it (the radial menu too) is in full colour (Fedor). Left
  // alone it still dims, as any screen does
  if (v2RadialOpen || !onMainScreen()) c.sleeping = false;
#if defined(BOARD_HOST) || defined(BOARD_WS21)
  // a desktop window has no panel to protect: only the pet's sleep dims it. The Waveshare 2.1 likewise (Fedor: "We
  // should turn that on ONLY when we put our pokemon to sleep"); the Knomi still dims when left alone
  if (!c.sleeping) c.idleMs = 0;
#endif
  // a battle waits for you (it no longer ends by itself): left alone long enough to dim, it is
  // drawn at the slower rates like any other screen
  bool battleIdle = battleOpen && c.idleMs > POWER_DIM1_MS;
  c.gameOpen = gameOpen || (battleOpen && !battleIdle) || quizOpen || runOpen || surfOpen || dungeonOpen || sdOpen || vbOpen ||
               fishOpen || pinOpen || bmOpen || psOpen || rdOpen;
  c.arcadeOpen = runOpen || surfOpen || dungeonOpen || vbOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen;  // (Pic Snap: the drift and the focus smooth)  // (BerryMatch: the falls smooth)  // (Pinball: the ball smooth)  // (Reel Fishing: 25 fps, its beat smooth)
  c.usb = usbPresent();
  c.charging = batCharging();
  c.batPct = batPercent();
  return c;
}

// the user has interacted: normal draw rate returns (without waiting for the next
// frame of a slow rate) and the amplifier turns on before anything plays
void wakeUI() {
  uint32_t now = millis();
  uint32_t iv = frameIntervalMs(powerCtx(now));
  bool slow = !iv || iv > 100;  // screen off or slow rate: draw now, without waiting for the frame
  lastInteract = now;
  // the forced frame respects the 85 ms between redraws (otherwise it overlaps the previous DMA)
  if (slow) lastRender = (now - lastRender >= 85) ? 0 : lastRender - 15;
  audioSetIdle(false);
}

// brightness by sleep + inactivity (AMOLED protection) and battery
void updateBrightness(uint32_t now) {
  // visible events wake the screen by themselves
  if (!screenOff && (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart())) {
    if (dimStageFor(idleSince(now, lastInteract)) != DIM_AWAKE) wakeUI();
    else lastInteract = now;
  }
  PowerCtx c = powerCtx(now);
  dimStage = dimStageFor(c.idleMs);
  uint8_t target = brightnessFor(c);
  if (target && (int32_t)(gBacklightFlashUntil - now) > 0) target = 255;  // Reel Fishing's bite: a flash
  if (target != gBacklightNow) {
    gBacklightNow = target;
    panel->setBrightness(target);
  }
}

// Pause for a loop pass that did not draw. With the screen off, or on but nearly
// off (5 min untouched), and without USB the CPU sleeps (light sleep) until the next frame or
// 200 ms: it wakes on the timer or on a touch (the touch INT goes low). Not with USB, so as
// not to lose the serial port of the SD card: checked uncached, in case it was just plugged in.
void idleWait(PowerCtx c) {
  // don't sleep right after drawing (the frame's DMA flush is still running) nor while an alert is playing
  if (lightSleepAllowed(c) && millis() - lastRender >= 100 && !audioBusy()) {
    c.usb = usbPresentNow();
    if (!lightSleepAllowed(c)) { delay(idleDelayMs(c)); return; }
    if (digitalRead(TP_INT) == LOW) { gTouchIrq = true; delay(1); return; }  // touch pending: don't sleep
    uint32_t ms = POWER_SLEEP_MS;
    uint32_t iv = frameIntervalMs(c);
    if (iv) {  // screen on: until the next frame
      uint32_t due = lastRender + iv - millis();
      if ((int32_t)due < (int32_t)ms) ms = (int32_t)due > 1 ? due : 1;
    }
    esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000);
    gpio_wakeup_enable((gpio_num_t)TP_INT, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
#ifdef BOARD_KNOMI_V2
    gpio_hold_en((gpio_num_t)LCD_BL);  // the backlight's line stays as it is while asleep: low a moment, the chip would turn off and back on at full
#endif
    esp_light_sleep_start();
#ifdef BOARD_KNOMI_V2
    gpio_hold_dis((gpio_num_t)LCD_BL);
#endif
    // the touch interrupt goes back to edge-triggered (as attachInterrupt left it); a touch
    // that has already pulled the line low is registered by hand
    gpio_wakeup_disable((gpio_num_t)TP_INT);
    gpio_set_intr_type((gpio_num_t)TP_INT, GPIO_INTR_NEGEDGE);
    if (digitalRead(TP_INT) == LOW) gTouchIrq = true;
    return;
  }
  delay(idleDelayMs(c));
}

// ---------- serial console (SD provisioning + debugging) ----------

void openClock();  // prototype

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
  if (sdSerialCommand(line)) return;

#ifdef BOARD_KNOMI_V2
  if (line == "SHOT") {  // panel capture: "SHOT 240 240 rotation\n" + RGB565 little endian
    Serial.printf("SHOT %d %d %u\n", PANEL_SIZE, PANEL_SIZE, gPanelRot);
#ifdef BOARD_WS21
    gfx->shotWrite(Serial);  // the panel's rows as the refill makes them (ws21_hal.h)
#else
    Serial.write((uint8_t *)gfx->panelBuffer(), PANEL_SIZE * PANEL_SIZE * 2);
#endif
    Serial.println("DONE");
    return;
  } else if (line.startsWith("TAP ")) {  // simulated touch in logical coordinates (466): "TAP x y [ms]"
    int a = line.indexOf(' '), b = line.indexOf(' ', a + 1), c = line.indexOf(' ', b + 1);
    touch.inject(line.substring(a + 1, b).toInt(), line.substring(b + 1, c).toInt(), c > 0 ? line.substring(c + 1).toInt() : 120);
    gTouchIrq = true;
    Serial.println("DONE");
    return;
  } else if (line.startsWith("SWIPE ")) {  // simulated gesture: "SWIPE x0 y0 x1 y1"
    int x0, y0, x1, y1;
    if (sscanf(line.c_str(), "SWIPE %d %d %d %d", &x0, &y0, &x1, &y1) == 4) {
      touch.swipe(x0, y0, x1, y1, 240);
      gTouchIrq = true;
    }
    Serial.println("DONE");
    return;
  } else if (line == "WIFISETUP") {  // opens the setup without going through gestures
    openClock();
    clockPage = V2_WIFI_PAGE < V2_CLOCK_PAGES ? V2_WIFI_PAGE : 0;  // (a computer has no such page)
    wifiSetupStart();
    Serial.println("DONE");
    return;
  } else if (line == "WIFIEND") {
    wifiSetupStop();
    clockOpen = false;
    Serial.println("DONE");
    return;
  } else if (line.startsWith("ROT ")) {  // manual rotation (testing): until the sensor says otherwise
    gPanelRot = line.substring(4).toInt() & 3;
    screenReshow();
    Serial.println("DONE");
    return;
  } else if (line == "ACC") {  // gravity per axis, to choose the tilt axis and sign
    float g[3] = {0, 0, 0};
    bool ok = accel.read(g);
    Serial.printf("acc ok=%d x=%.2f y=%.2f z=%.2f\n", ok, g[0], g[1], g[2]);
#ifdef BOARD_WS21
    accel.readRaw(g);  // the sensor's own axes, before WS21_ACC_MAP and the turn (to set WS21_ACC_MAP)
    Serial.printf("acc raw x=%.2f y=%.2f z=%.2f\n", g[0], g[1], g[2]);
#endif
    Serial.println("DONE");
    return;
  } else if (line == "OTACHECK") {
    otaCheck(FW_VERSION);
    Serial.printf("ota: state=%u new=%s\n", otaState(), otaNewVersion());
    Serial.println("DONE");
#ifdef BOARD_WS21
  } else if (line == "OTAWIPETEST") {  // the XL: an update's screen while it writes the flash, without an update
    // (ota_update.cpp otaWipeTest(): the running app copied over the other slot; the slot that boots stays as it is)
    Serial.println(otaWipeTest(drawUpdateProgress) ? "wipetest=ok" : "wipetest=failed");
    ws21PlainScreen(false);  // (the game's own screen back, turned as it was)
    gBacklightNow = -1;      // (and its backlight, off while it wrote)
    extern bool screenKeyValid;
    screenKeyValid = false;
    Serial.println("DONE");
#endif
  } else if (line == "OTASIGTEST") {  // the boards: the update signature check against a signed message (ota_update.cpp)
    Serial.printf("OTASIGTEST %s\n", otaSignatureSelfTest() ? "ok" : "FAILED");
    Serial.println("DONE");
  } else if (line == "OTAGO") {
    startUpdate(false);
    Serial.println("DONE");
  } else if (line == "WIFISCAN") {  // every network it hears, each access point on its own line (Wi-Fi trouble)
    clockWifiScanLog();
    Serial.println("DONE");
    return;
  } else if (line.startsWith("TAPDOWN ")) {  // controls act on the touch (1, the default) or on the lift (0)
    gTapOnDown = line.substring(8).toInt() != 0;
    Serial.printf("tap on down: %d\n", gTapOnDown);
    Serial.println("DONE");
    return;
  } else if (line.startsWith("TXPOWER ")) {  // the radio's transmit power in quarter dBm (34 = 8.5 dBm), 0 = default; saved
    clockWifiSetTxPower(line.substring(8).toInt());
    Serial.printf("wifi: tx power %d\n", clockWifiTxPower());
    Serial.println("DONE");
    return;
  } else if (line == "WIFINOW") {  // tries the saved network now
    clockPollPause(false);
    Serial.println("DONE");
    return;
  } else if (line == "WIFIINFO") {
    Serial.printf("wifi: network '%s' state=%u setup=%u tx=%d reason=%u\n", clockWifiSsid(), clockWifiStatus(), wifiSetupState(),
                  clockWifiTxPower(), clockWifiLastReason());
    Serial.println("DONE");
    return;
  } else if (line.startsWith("WIFITRY ")) {  // test of the failure path, with a made-up password
    wifiSetupTry(line.substring(8).c_str(), "not-the-password");
    Serial.println("DONE");
    return;
  } else if (line.startsWith("BTN ")) {  // simulated press of the physical button: "BTN ms"
    gBtnSimUntil = millis() + line.substring(4).toInt();
    Serial.println("DONE");
    return;
#ifdef BOARD_WS21
  } else if (line.startsWith("PCLK ")) {  // the panel's pixel clock in MHz (testing): until the next start
    float mhz = line.substring(5).toFloat();
    bool ok = mhz >= 4 && mhz <= 24 && panel->setPclk((uint32_t)(mhz * 1e6f));
    Serial.printf("pclk %.1f MHz %s\n", mhz, ok ? "ok" : "refused");
    Serial.println("DONE");
    return;
  } else if (line.startsWith("ROTDEG ")) {  // the picture's turn on the panel, clockwise degrees (testing)
    ws21SetRotation(line.substring(7).toInt());
    screenReshow();
    Serial.println("DONE");
    return;
  } else if (line.startsWith("SMOOTH ")) {  // turned: 1 blends between pixels, 2 only across the 2 px grid, 0 nearest
    gWs21Smooth = (uint8_t)constrain(line.substring(7).toInt(), 0, 2);
    screenReshow();
    Serial.println("DONE");
    return;
  } else if (line.startsWith("PCLKEDGE ")) {  // 1: data out on PCLK's falling edge (bring-up: streaks along the rows)
    panel->setPclkEdge(line.substring(9).toInt() != 0);
    Serial.println("DONE");
    return;
  } else if (line == "BAT" || line == "BATLOG") {  // the battery now; BATLOG also the last 2 minutes, twice a second
    batDiagPrint(line == "BATLOG");
    Serial.println("DONE");
    return;
  } else if (line.startsWith("BATCAL ")) {  // "BATCAL 4185": the cell now by a multimeter, in mV, on USB; 0 forgets it
    batCalibrate(line.substring(7).toInt());
    Serial.println("DONE");
    return;
  } else if (line == "LCD") {  // the refills since the last LCD: frames, longest gap between two (us), gaps over 50 ms
    uint32_t n, gap, late;
    panel->timing(&n, &gap, &late);
    uint32_t miss, odd;
    bool found;
    panel->eofStats(&miss, &odd, &found);
    Serial.printf("lcd frames=%u maxgap=%u late=%u eofmiss=%u eofodd=%u fix=%s fill n=%u avg=%u max=%u us dma=%s "
                  "read-ahead %u, cpu %u, dma late %u\n",
                  (unsigned)n, (unsigned)gap, (unsigned)late, (unsigned)miss, (unsigned)odd,
                  !found ? "none" : panel->eofFix ? "on" : "off", (unsigned)gWs21Show.fillN,
                  (unsigned)(gWs21Show.fillN ? gWs21Show.fillUs / gWs21Show.fillN : 0), (unsigned)gWs21Show.fillMax,
                  gWs21Pre.stage ? "on" : "off", (unsigned)gWs21Pre.hits, (unsigned)gWs21Pre.misses,
                  (unsigned)gWs21Pre.late);
    gWs21Show.fillUs = gWs21Show.fillN = gWs21Show.fillMax = 0;
    gWs21Pre.hits = gWs21Pre.misses = gWs21Pre.late = 0;
    Serial.println("DONE");
    return;
  } else if (line.startsWith("EOFFIX ")) {  // 0: the driver's lost-refill-signal fault left as it is (testing)
    panel->eofFix = line.substring(7).toInt() != 0;
    Serial.println("DONE");
    return;
  } else if (line.startsWith("STALL ")) {  // "STALL us n": n hold-ups of the interrupts, as a flash write does (testing)
    int sp = line.indexOf(' ', 6);
    uint32_t us = line.substring(6, sp).toInt(), n = sp > 0 ? line.substring(sp + 1).toInt() : 1;
    for (uint32_t i = 0; i < n; i++) {
      portDISABLE_INTERRUPTS();
      esp_rom_delay_us(us);
      portENABLE_INTERRUPTS();
      delay(37 + (esp_random() & 15));  // (not in step with the refresh)
    }
    Serial.println("DONE");
    return;
  } else if (line.startsWith("NVSTEST ")) {  // "NVSTEST n": n flash writes to a scratch area, not the save (testing)
    Preferences t;
    if (t.begin("ws21t", false)) {
      uint32_t n = line.substring(8).toInt(), t0 = millis();
      for (uint32_t i = 0; i < n; i++) t.putUInt("n", i);
      t.clear();
      t.end();
      Serial.printf("nvstest %u writes in %u ms\n", (unsigned)n, (unsigned)(millis() - t0));
    }
    Serial.println("DONE");
    return;
  } else if (line.startsWith("HOLD ")) {  // the game stops for n seconds: only the panel's refill runs (bring-up)
    uint32_t until = millis() + (uint32_t)line.substring(5).toInt() * 1000;
    while ((int32_t)(until - millis()) > 0) delay(20);
    Serial.println("DONE");
    return;
  } else if (line.startsWith("DIRECT ")) {  // 0: drawn on the canvas and copied out, as before (comparing)
    gWs21DirectOk = line.substring(7).toInt() != 0;
    Serial.println("DONE");
    return;
  } else if (line == "PROF") {  // the marks in a game's frame (Pinball's), ms per frame each, since the last PROF
    float n = gWs21ProfN ? gWs21ProfN : 1, sum = 0;
    Serial.printf("prof n=%u", (unsigned)gWs21ProfN);
    for (int k = 0; k < 12; k++) {
      if (gWs21ProfUs[k]) Serial.printf(" %d=%.1f", k, gWs21ProfUs[k] / 1000.f / n);
      sum += gWs21ProfUs[k] / 1000.f / n;
      gWs21ProfUs[k] = 0;
    }
    Serial.printf(" sum=%.1f psram free=%u largest=%u\n", sum, (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    gWs21ProfN = 0;
    Serial.println("DONE");
    return;
  } else if (line == "GUARDTEST") {  // a row written just above the picture being drawn: the guard must catch it
    uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
    for (int x = 0; x < LCD_WIDTH; x++) fb[x - LCD_WIDTH] = 0x0884;
    Serial.printf("guard test: %s\n", ws21GuardCheck("GUARDTEST") ? "caught" : "NOT caught");
    Serial.println("DONE");
    return;
  } else if (line == "FPS") {  // frames drawn since the last FPS, and their time; flush()'s share of it
    uint32_t now = millis(), span = now - gProfFrom;
    Serial.printf("fps=%.1f render=%.1f ms (slowest %lu) snow=%.2f hats=%.2f (learning %.2f) ms over %lu ms\n",
                  gProfRenders * 1000.f / (span ? span : 1), gProfRenders ? (float)gProfRenderMs / gProfRenders : 0.f,
                  (unsigned long)gProfRenderMax, gProfRenders ? gProfSnowUs / 1000.f / gProfRenders : 0.f,
                  gProfRenders ? gProfHatUs / 1000.f / gProfRenders : 0.f,
                  gProfRenders ? gProfHatLearnUs / 1000.f / gProfRenders : 0.f, (unsigned long)span);
    gfx->profPrint();
    gProfRenders = gProfRenderMs = gProfRenderMax = gProfSnowUs = gProfHatUs = gProfHatLearnUs = 0;
    gProfFrom = now;
    Serial.println("DONE");
    return;
#ifdef WS21_AUDIO_PDM
  } else if (line == "PDMCHECK") {  // the sound pin read back: a running 1-bit stream flips all the time (bring-up)
    PIN_INPUT_ENABLE(GPIO_PIN_MUX_REG[PDM_DO_IO]);
    int hi = 0, flips = 0, last = -1;
    for (int i = 0; i < 4000; i++) {
      int b = (REG_READ(GPIO_IN_REG) >> PDM_DO_IO) & 1;
      hi += b;
      if (last >= 0 && b != last) flips++;
      last = b;
    }
    Serial.printf("pdm: %d of 4000 reads high, %d flips; amplifier SD %d\n", hi, flips, digitalRead(PA));
    Serial.println("DONE");
    return;
#endif
#if HAS_MUSIC && defined(BOARD_WS21)
  } else if (line == "AUDIO") {  // the amplifier's mixing: its load on core 0, dropouts, what plays (bring-up)
    audioReport();
    Serial.println("DONE");
    return;
  } else if (line.startsWith("AUDIOBENCH ")) {  // 2 s of music track n mixed and timed, nothing played (bring-up)
    audioBench((uint8_t)line.substring(11).toInt());
    Serial.println("DONE");
    return;
  } else if (line.startsWith("PDMMODE ")) {  // the sound stream's shape: 1 DAC (made for an amplifier), 0 codec (the
    audioPdm(line.substring(8).toInt(), -1);  // first build): compared by ear for the static (Fedor, 2026-11-22)
    Serial.println("DONE");
    return;
  } else if (line.startsWith("PDMGAIN ")) {  // the mix's level on its way out, in tenths (20 = x2): louder sound over
    audioPdm(-1, line.substring(8).toInt());  // the same static, so the trimmer can come down
    Serial.println("DONE");
    return;
#endif
  } else if (line.startsWith("TOUCHLOG ")) {  // 1: each press and lift logged, with its delays (testing)
    touch.log = line.substring(9).toInt() != 0;
    Serial.println("DONE");
    return;
  } else if (line == "TOUCHSTAT") {  // the touch's glitches taken out since the start (src/touch_filter.h)
    uint32_t fails, gaps, jumps;
    touch.stats(&fails, &gaps, &jumps);
    Serial.printf("touch: %lu reads failed or made no sense, %lu gaps with no finger bridged, %lu far points dropped\n",
                  (unsigned long)fails, (unsigned long)gaps, (unsigned long)jumps);
    Serial.println("DONE");
    return;
  } else if (line.startsWith("SPLIT ")) {  // 1: the other core makes half of each frame (testing)
    gWs21Split = line.substring(6).toInt() != 0;
    Serial.println("DONE");
    return;
  } else if (line.startsWith("REFILLCORE ")) {  // the core the panel's refill runs on, 0 or 1: from the next start
    Preferences p;
    p.begin("ws21", false);
    p.putUChar("rc", line.substring(11).toInt() ? 1 : 0);
    p.end();
    Serial.printf("refill core %d from the next start (now %d)\n", line.substring(11).toInt() ? 1 : 0, panel->refillCore);
    Serial.println("DONE");
    return;
  } else if (line == "WIFIOFF") {  // Wi-Fi off until the next start (bring-up: does the radio upset the panel?)
    clockPollPause(true);  // (no reconnecting)
    clockWifiSignOff();
    Serial.println("DONE");
    return;
#endif
  } else if (line == "PERF") {  // cost of the flush to the panel
    uint32_t t0 = micros();
    for (int i = 0; i < 10; i++) gfx->flush();
    Serial.printf("flush=%lu us\n", (unsigned long)((micros() - t0) / 10));
    Serial.println("DONE");
    return;
  } else if (line == "I2C") {
    for (uint8_t a = 1; a < 127; a++) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) Serial.printf("i2c 0x%02X\n", a);
    }
    Serial.println("DONE");
    return;
  }
#endif
  if (line == "STARTUP") {  // V2: the start-up again (startup_v2.h); on a computer, also where the tests left it off
    gStartupWanted = true;
    v2StartupBegin();
    Serial.println("startup=1");
    Serial.println("DONE");
  } else if (line == "NOSAVE") {  // on-board testing: nothing reaches the NVS until reboot
    pet.noSave = true;
    Serial.println("nosave=1");
    Serial.println("DONE");
  } else if (line == "AWAKE" && pet.noSave) {  // test mode only
    pet.sleeping = false;
    pet.energy = 100;
    Serial.println("DONE");
  } else if (line == "RUNFAIL" && pet.noSave && battleOpen) {  // as if a run had just failed (screenshots)
    bRunFailed = true;
    Serial.println("DONE");
  } else if (line == "BTLWIN" && pet.noSave && battleOpen) {
    bFoe.hp = 0;
    battleFinish(true);
    Serial.println("DONE");
  } else if (line == "BTLLOSE" && pet.noSave && battleOpen && !bPvp && !bTower) {  // ...or yours faints (testing)
    bMe.hp = 0;
    battleFinish(false);
    Serial.println("DONE");
  } else if (line.startsWith("TILT ")) {  // simulated tilt, -1..1; "aim" aims by itself; "off" returns to the sensor
    String v = line.substring(5);
    tiltForced = v != "off";
    tiltAim = v == "aim";
    tiltOverride = v.toFloat();
    Serial.println("DONE");
  } else if (line == "RUN") {
    startRun();
    Serial.println("DONE");
  } else if (line == "BUDDY") {
    Serial.printf("buddy: up=%d id=%08lx here=%d current=%u state=%u\n", buddyNetUp(), (unsigned long)buddyNetId(),
                  buddyCount(bPeers), bCur, bsState);
    for (int i = 0; i < BUDDY_MAX; i++)
      if (bPeers[i].on)
        Serial.printf("  %d: %08lx #%d Lv.%u\n", i, (unsigned long)bPeers[i].id, bPeers[i].dex, bPeers[i].level);
    Serial.println("DONE");
  } else if (line.startsWith("NEEDS ") && pet.noSave) {  // V2: "NEEDS food joy energy hygiene", 0-100 (screenshots)
    int f = 0, j = 0, e = 0, h = 0;
    sscanf(line.c_str() + 6, "%d %d %d %d", &f, &j, &e, &h);
    pet.fullness = f, pet.joy = j, pet.energy = e, pet.hygiene = h;
    Serial.println("DONE");
  } else if (line.startsWith("FAKEBUDDY ") && pet.noSave) {  // "FAKEBUDDY dex level [nick]": screenshots without a second board
    char nick[12] = "";
    int dex = 0, lv = 0;
    sscanf(line.c_str() + 10, "%d %d %11s", &dex, &lv, nick);
    int slot = -1;
    for (int i = 0; i < BUDDY_MAX && slot < 0; i++)
      if (!bPeers[i].on) slot = i;
    if (dex >= 1 && dex <= DEX_COUNT && slot >= 0) {
      BuddyPeer &p = bPeers[slot];
      p.on = true;
      p.id = 0xFA41 + 2 * slot;
      p.dex = dex;
      p.level = lv > 0 ? lv : 5;
      BtlFighter f = btlMakeWild(dex, p.level, btlWildGene(dex));  // stats, as a real buddy's greetings carry
      p.hp = f.maxHp;
      p.atk = f.atk;
      p.def = f.def;
      p.spe = f.spe;
      for (int d = 1; d <= 151 && d <= 2 * p.level; d++) p.reg[(d - 1) >> 3] |= 1 << ((d - 1) & 7);  // a Pokedex to show
      strlcpy(p.nick, nick, sizeof(p.nick));
      p.seen = millis();
      p.feat = BUDDY_FEAT_RAISED;  // (as this version: it trades raised ones)
      buddyFake = true;
    }
    Serial.println("DONE");
  } else if (line == "TRADETEST" && pet.noSave) {  // the trade with the first fake buddy, at its picking (testing)
    buddySelect(0);
    bsKind = BK_TRADE;
    buddyStartSession();
    Serial.println("DONE");
  } else if (line.startsWith("TRADEOFFER ") && pet.noSave) {  // "TRADEOFFER dex level": the buddy offers one it raised (testing)
    int dex = 0, lv = 1;
    sscanf(line.c_str() + 11, "%d %d", &dex, &lv);
    KeptMon k;
    k.dex = dex;
    k.ageMinutes = (uint32_t)(lv > 1 ? lv - 1 : 0) * MINUTES_PER_LEVEL;
    k.geneAtk = k.geneDef = k.geneSpe = 104;
    strcpy(k.nick, "SPARKY");
    uint8_t rec[KEPT_REC];
    keptPack(k, rec);
    BuddyMsg m;
    buddyInit(m, BM_OFFER, bPeers[bCur].id, buddyNetId(), bsId);
    m.dex = dex, m.level = k.stars(), m.ack = 1;
    buddyOfferPut(m, rec);
    buddyHandle(m, millis());
    Serial.println("DONE");
  } else if (line == "VBBOT" && pet.noSave) {  // Volley Ball plays by itself (testing)
    vbBot = !vbBot;
    Serial.println("DONE");
  } else if (line.startsWith("STARS ") && pet.noSave) {  // "STARS dex [S] n": a form's stars, 1-3 (testing)
    int sp = line.lastIndexOf(' ');
    pet.dbgSetStars(line.substring(6).toInt(), line.indexOf(" S ") > 0, line.substring(sp + 1).toInt());
    Serial.println("ok");
  } else if (line.startsWith("CATCH ") && pet.noSave) {  // "CATCH dex [S]": into the Pokedex (testing)
    pet.catchWild(line.substring(6).toInt(), line.indexOf(" S") > 0);
    Serial.println("DONE");
  } else if (line.startsWith("SDTEST") && pet.noSave && buddyFake) {  // "SDTEST [session]": a Showdown against the stand-in buddy, for screenshots
    bsId = line.length() > 7 ? (uint32_t)line.substring(7).toInt() | 1 : esp_random() | 1;
    bsKind = BK_SHOWDOWN;
    bsState = BS_PLAY;
    sdStart(true);
    Serial.println("DONE");
  } else if (line == "DUNGEON") {
    startDungeon();
    Serial.println("DONE");
  } else if (line == "DNBOT" && pet.noSave) {  // descends by itself, to see deep floors
    startDungeon();
    dnBot = true;
    Serial.println("DONE");
  } else if (line.startsWith("DNSET ") && dungeonOpen && pet.noSave) {  // the dungeon's finds, set up for a look:
    // "DNSET BAG k [k k]" fills the bag; "DNSET PUT k dx dy" lays one dx, dy from you; "DNSET MON dex dx dy" a rival
    // there (0 dex: off them all); "DNSET CLEAR" the finds lying and the rivals gone; "DNSET HP n" your HP;
    // "DNSET STAIRS dx dy" the stairs there; "DNSET AT x y" you there; "DNSET ROOM w h" floor round you;
    // "DNSET REPEL n", "DNSET POWER n", "DNSET WAY 0|1", "DNSET FAST 0|1"
    int a[4] = { -1, -1, -1, -1 };
    char w[12] = "";
    sscanf(line.c_str() + 6, "%11s %d %d %d %d", w, &a[0], &a[1], &a[2], &a[3]);
    String what = w;
    auto inside = [](int x, int y) { return x > 0 && y > 0 && x < DN_W - 1 && y < DN_H - 1; };
    auto dig = [&](int x, int y) { if (inside(x, y) && dn.map[y][x] == DN_WALL) dn.map[y][x] = DN_FLOOR; };
    if (what == "BAG") {
      dn.bagN = 0;
      for (int i = 0; i < 3 && a[i] >= 0 && a[i] < DN_KINDS; i++) dn.bag[dn.bagN++] = a[i];
    } else if (what == "PUT" && a[0] >= 0 && a[0] < DN_KINDS && inside(dn.x + a[1], dn.y + a[2])) {
      for (auto &f : dn.find)
        if (!f.on) {
          f = { (int8_t)(dn.x + a[1]), (int8_t)(dn.y + a[2]), true, (uint8_t)a[0] };
          dig(f.x, f.y);
          break;
        }
    } else if (what == "MON" && (a[0] <= 0 || (a[0] <= DEX_COUNT && inside(dn.x + a[1], dn.y + a[2])))) {
      if (a[0] <= 0) for (auto &m : dn.mon) m.on = false;
      else
        for (auto &m : dn.mon)
          if (!m.on) {
            m.f = btlMakeWild(a[0], dnFoeLevel(dn.me.level, dn.floor), btlWildGene(3));
            m.x = dn.x + a[1];
            m.y = dn.y + a[2];
            m.on = true;
            dig(m.x, m.y);
            break;
          }
    } else if (what == "CLEAR") {
      for (auto &f : dn.find) f.on = false;
      for (auto &m : dn.mon) m.on = false;
    } else if (what == "HP" && a[0] > 0) {
      dn.me.hp = a[0] > dn.me.maxHp ? dn.me.maxHp : a[0];
    } else if (what == "STAIRS" && inside(dn.x + a[0], dn.y + a[1]) && (a[0] || a[1])) {
      dn.map[dn.stairsY][dn.stairsX] = DN_FLOOR;
      dn.stairsX = dn.x + a[0];
      dn.stairsY = dn.y + a[1];
      dn.map[dn.stairsY][dn.stairsX] = DN_STAIRS;
    } else if (what == "AT" && a[0] > 0 && a[1] > 0 && a[0] < DN_W - 1 && a[1] < DN_H - 1) {  // you, at x y
      dn.x = a[0];
      dn.y = a[1];
      dig(dn.x, dn.y);
    } else if (what == "ROOM" && a[0] >= 0 && a[1] >= 0) {  // floor a[0] either side of you and a[1] above and below
      for (int y = dn.y - a[1]; y <= dn.y + a[1]; y++)
        for (int x = dn.x - a[0]; x <= dn.x + a[0]; x++) dig(x, y);
    } else if (what == "REPEL") dn.repel = a[0] < 0 ? 0 : a[0];
    else if (what == "POWER") dn.power = a[0] < 0 ? 0 : a[0];
    else if (what == "WAY") dn.way = a[0] > 0;
    else if (what == "FAST") dn.fast = a[0] > 0;
    wakeUI();
    Serial.println("DONE");
  } else if (line == "TOPSCORE" && pet.noSave) {  // V2: as if the relay said a best of yours is the first (testing)
    if (pet.topScore()) wakeUI();
    Serial.println("DONE");
  } else if (line == "GAMERTAG") {  // V2: the gamer tag's keyboard, as the Games menu's label opens it (testing)
    openTagKeyboard(false);
    Serial.println("DONE");
  } else if (line == "KEYBOARD") {  // V2: the name's keyboard, as a tap on the card's name opens it (testing)
    openKeyboard();
    Serial.println("DONE");
  } else if (line == "PINBALL") {  // Pinball, under its card (testing)
    gamesMenuOpen = false;
    cardStillEarly(6);
    startPinball();
    if (pinOpen) introOpen(6);  // (GAME_PINBALL, further on)
    Serial.println("DONE");
  } else if (line == "BERRYMATCH") {  // BerryMatch, under its card (testing)
    gamesMenuOpen = false;
    cardStillEarly(7);
    startMatch();
    if (bmOpen) introOpen(7);  // (GAME_MATCH, further on)
    Serial.println("DONE");
  } else if (line == "BMBOT" && pet.noSave) {  // BerryMatch plays by itself (testing, screenshots)
    bmBot = !bmBot;
    Serial.println("DONE");
  } else if (line.startsWith("BMMOVES ") && pet.noSave) {  // BerryMatch: the moves left (testing: its end sooner)
    long n = line.substring(8).toInt();
    if (bmOpen && bm.phase != BMP_END) bm.moves = (uint8_t)(n < 1 ? 1 : n > 99 ? 99 : n);
    Serial.println("DONE");
  } else if (line.startsWith("BMSET ") && pet.noSave) {  // BerryMatch: a square's piece, BMSET x y p (p as berrymatch.h
    int x, y, p;                                           // numbers them: 1..5 kinds, 8 Great, 9 Ultra, 10 Master; testing)
    if (bmOpen && sscanf(line.c_str() + 6, "%d %d %d", &x, &y, &p) == 3 && bmOn(x, y) && (bmIsKind(p) || bmIsBall(p)) && p <= BM_MASTER)
      bm.b[y][x] = (uint8_t)p;
    Serial.println("DONE");
  } else if (line.startsWith("BMPETAT ") && pet.noSave) {  // BerryMatch: yours at corner n (0..3) now, watching (testing)
    bmPetForce = (int8_t)line.substring(8).toInt();
    Serial.println("DONE");
  } else if (line == "BMSTUCK" && pet.noSave) {  // BerryMatch: a board with no swap left, so it shuffles (testing)
    if (bmOpen && bm.phase == BMP_PLAY) {
      for (int y = 0; y < BM_N; y++)
        for (int x = 0; x < BM_N; x++)
          if (bmOn(x, y)) bm.b[y][x] = (uint8_t)(1 + (x + 2 * y) % BM_KINDS);
      bm.phase = BMP_FALL;
      bm.chain = 1;
      bm.t = bm.fallEnd = 0;
      memset(bm.drop, 0, sizeof(bm.drop));
    }
    Serial.println("DONE");
  } else if (line.startsWith("BMTAP ") && pet.noSave) {  // BerryMatch: a square tapped, BMTAP x y (testing)
    int x, y;
    if (bmOpen && sscanf(line.c_str() + 6, "%d %d", &x, &y) == 2) bmEvents(bmTap(bm, x, y));
    Serial.println("DONE");
  } else if (line == "PICSNAP") {  // Pic Snap, under its card (testing)
    gamesMenuOpen = false;
    cardStillEarly(8);
    startSnap();
    if (psOpen) introOpen(8);  // (GAME_SNAP, further on)
    Serial.println("DONE");
  } else if (line == "RUSHDEFEND") {  // Rush Defend, under its card (testing)
    gamesMenuOpen = false;
    cardStillEarly(9);
    startRush();
    if (rdOpen) introOpen(9);
    Serial.println("DONE");
  } else if (line == "RDBOT" && pet.noSave) {  // Rush Defend plays by itself (testing, screenshots)
    rdBot = !rdBot;
    Serial.println("DONE");
  } else if (line.startsWith("RDTYPES ") && pet.noSave) {  // Rush Defend's matchups from the next game: 0 off, 1 full,
    int n = atoi(line.c_str() + 8);                         // 2 only the good side (testing: Fedor, "test with and without")
    if (n >= 0 && n <= 2) rdTypesMode = (uint8_t)n;
    Serial.println("DONE");
  } else if (line.startsWith("RDBTN ") && pet.noSave) {  // Rush Defend: the special's button under yours (0), on the
    int n = atoi(line.c_str() + 6);                        // hill (1) or over the lake (2) (Fedor: "the left and right
    if (n >= 0 && n <= 2) rdBtnAt = (uint8_t)n;           // areas to try")
    Serial.println("DONE");
  } else if (line == "RDNOSPRITES" && pet.noSave) {  // Rush Defend: no sprite loads, as with no room: thumbnails
    extern bool rdNoSprites;
    rdNoSprites = !rdNoSprites;
    if (rdNoSprites) rdSpritesFree();
    Serial.printf("rdnosprites=%d\n", rdNoSprites ? 1 : 0);
    Serial.println("DONE");
  } else if (line == "RDFULL" && pet.noSave) {  // Rush Defend: one more special kept now (testing, pictures)
    if (rdOpen) rdEvents(rdFill(rd));
    Serial.println("DONE");
  } else if (line.startsWith("RDWAVE ") && pet.noSave) {  // Rush Defend: wave n comes next, now (testing, pictures)
    int n = atoi(line.c_str() + 7);
    if (rdOpen && rd.phase == RDP_PLAY && n >= 1 && n < 200) {
      rd.wave = (uint8_t)(n - 1);
      rd.nextWaveT = rd.t;
    }
    Serial.println("DONE");
  } else if (line.startsWith("PLAY ") && pet.noSave) {  // "PLAY g": game g (0..9) under its card, as from the Games
    int g = atoi(line.c_str() + 5);                      // menu (testing: timing each game)
    gamesMenuOpen = false;
    if (g >= 0 && g <= 9) cardStillEarly(g);
    if (g == 0) startGame();
    else if (g == 1) startQuiz();
    else if (g == 2) startRun();
    else if (g == 3) startDungeon();
    else if (g == 4) startSurf();
    else if (g == 5) startFish();
    else if (g == 6) startPinball();
    else if (g == 7) startMatch();
    else if (g == 8) startSnap();
    else if (g == 9) startRush();
    if (gameOpen || quizOpen || runOpen || dungeonOpen || surfOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen) introOpen(g);
    Serial.println("DONE");
  } else if ((line == "QUIZRIGHT" || line == "QUIZWRONG") && pet.noSave && quizOpen) {  // Who's That?: the right name
    // tapped now, or a wrong one (testing, pictures: the silhouettes are random)
    quizTapTest(line == "QUIZRIGHT");
    Serial.println("DONE");
    return;
  } else if (line == "QUIT" && pet.noSave) {  // out of any game, no reward (the swipe up; testing)
    quitGame();
    Serial.println("DONE");
  } else if (line == "PSBOT" && pet.noSave) {  // Pic Snap snaps by itself (testing, screenshots)
    psBot = !psBot;
    Serial.println("DONE");
  } else if (line.startsWith("PSKEEP ") && pet.noSave) {  // Pic Snap: the internal RAM its blur leaves free, PSKEEP kb
    extern uint32_t psKeepFast;                            // (from the next time it opens; timing, testing)
    psKeepFast = (uint32_t)atoi(line.c_str() + 7) * 1024;
    Serial.println("DONE");
  } else if (line.startsWith("PSPLACE ") && pet.noSave) {  // Pic Snap: this place now, PSPLACE n [dex] (testing, pictures)
    int n = -1, dex = 0;
    if (psOpen && sscanf(line.c_str() + 8, "%d %d", &n, &dex) >= 1 && n >= 0 && n < PS_SCENES) snapPlace((uint8_t)n, (int16_t)dex);
    Serial.println("DONE");
  } else if (line.startsWith("PSHOLD ") && pet.noSave) {  // Pic Snap: the lens at f and the camera's drift held, PSHOLD f wx wy
    float f = 0, wx = 0, wy = 0;                            // (f 0..1, the drift in px; PSHOLD -1 lets them go on; pictures)
    int n = sscanf(line.c_str() + 7, "%f %f %f", &f, &wx, &wy);
    if (psOpen && n >= 1) {
      psFreeze = f >= 0;
      if (psFreeze) ps.f = ps.fa = ps.fb = f, ps.wx = wx, ps.wy = wy;
    }
    Serial.println("DONE");
  } else if (line == "PSSNAP" && pet.noSave) {  // Pic Snap: a photo now (testing)
    if (psOpen) snapEvents(psSnap(ps));
    Serial.println("DONE");
  } else if (line == "PINBOT" && pet.noSave) {  // Pinball plays by itself (testing)
    pinBot = !pinBot;
    Serial.println("DONE");
  } else if (line == "PINGRASS" && pet.noSave) {  // Pinball: the ball into the grass, for a battle (testing)
    if (pinOpen && pin.phase == PIN_PLAY && !pin.btlOn) pinEvents(pinIntoGrass(pin));
    Serial.println("DONE");
  } else if ((line == "PINDIG" || line == "PINDUG") && pet.noSave) {  // Pinball: Diglett up now; DUG: two beaten
    if (pinOpen && pin.phase == PIN_PLAY && !pin.digUp) {             // already, so it evolves into Dugtrio (testing)
      if (line == "PINDUG") pin.digBeat = PB_DIG_EVOLVE, pin.dug = false;
      pinEvents(pinDigUp(pin));
    }
    Serial.println("DONE");
  } else if (line == "FISHBOT" && pet.noSave) {  // Reel Fishing plays by itself, as a careful player (testing)
    fishBot = !fishBot;
    Serial.println("DONE");
  } else if (line == "RUNBOT" && pet.noSave) {  // plays by itself, to see high speeds
    runBot = !runBot;
    Serial.println("DONE");
  } else if (line == "WALK" && pet.noSave) {  // V2: a walk toward you starts now (testing)
    beh.mode = 1;
    beh.t0 = millis();
    beh.until = millis() + 20000;
    Serial.println("DONE");
#if HAS_MUSIC
  } else if (line.startsWith("MUSIC")) {  // V2: "MUSIC n" plays track n (music.h) whatever the screen; "MUSIC" alone, the screens'
    v2MusicForce(line.length() > 6 ? line.substring(6).toInt() : -1);
#ifdef BOARD_WS21
    audioForceMusic(line.length() > 6);  // (on the board it plays even while the pet sleeps: testing)
#endif
    Serial.println("DONE");
#endif
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_WS21) && !defined(BOARD_HOST)
  } else if (line == "FPS") {  // the Knomi's: frames drawn since the last FPS, their average and slowest time
    uint32_t now = millis(), span = now - gProfFrom;
    Serial.printf("fps=%.1f render=%.1f ms (slowest %lu) snow=%.2f hats=%.2f (learning %.2f) ms over %lu ms heap=%u\n",
                  gProfRenders * 1000.f / (span ? span : 1), gProfRenders ? (float)gProfRenderMs / gProfRenders : 0.f,
                  (unsigned long)gProfRenderMax, gProfRenders ? gProfSnowUs / 1000.f / gProfRenders : 0.f,
                  gProfRenders ? gProfHatUs / 1000.f / gProfRenders : 0.f,
                  gProfRenders ? gProfHatLearnUs / 1000.f / gProfRenders : 0.f, (unsigned long)span,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    gProfRenders = gProfRenderMs = gProfRenderMax = gProfSnowUs = gProfHatUs = gProfHatLearnUs = 0;
    gProfFrom = now;
    Serial.println("DONE");
#endif
  } else if (line.startsWith("POSE ")) {  // V2: "POSE n" holds your Pokemon in action n a minute (sdmon.h: the hats' sheets)
    beh.mode = 2;
    beh.act = (uint8_t)line.substring(5).toInt();
    beh.t0 = millis();
    beh.until = millis() + 60000;
    Serial.println("DONE");
  } else if (line.startsWith("HOLIDAY")) {  // V2: "HOLIDAY 1" hats and snow whatever the date, "HOLIDAY 0" none, "HOLIDAY AUTO" by the date, "HOLIDAY HATS" the hats without the snow
    String a = line.length() > 8 ? line.substring(8) : String("AUTO");
    v2HolidaySet(a == "1" ? 1 : a == "0" ? 0 : a == "HATS" ? 2 : -1);  // (HATS: the hats alone, no snow: their sheets)
    Serial.println("DONE");
#ifdef BOARD_HOST
  } else if (line == "HATDUMP") {  // V2 host: every Pokemon's hat, every pose and frame (a change must keep them)
    v2HatDump();
    Serial.println("DONE");
#endif
  } else if (line == "CLOUD") {  // the Save Code page in Settings (testing)
    openClock();
    clockPage = V2_CLOUD_PAGE;
    Serial.println("DONE");
  } else if (line == "GAMES") {
    v2GamesToCarts();  // (opened, it shows the cartridges)
    openGamesMenu();
    Serial.println("DONE");
  } else if (line.startsWith("LANG ") && pet.noSave) {  // V2: the language, 0..7 as i18n.h numbers them (testing)
    setLang((Lang)(atoi(line.c_str() + 5) % LANG_COUNT));
    applyLangFont();
    Serial.println("DONE");
#ifdef BOARD_HOST
  } else if (line == "HOMESPOTS") {  // every one of the 151 beside every other at home: how close they come (testing)
    int c[14] = { -1 };  // (-1: each one's reach printed too)
    homeSpotsCheck(c);
    Serial.printf("HOMESPOTS loaded %d gap %d (#%d #%d) edge %d (#%d #%d) right %d moved %d half %d cut %d in the yard %d "
                  "balloons' gap %d, x at most %d\n", c[0], c[1], c[7], c[8], c[2], c[9], c[10], c[3], c[4], c[5], c[6], c[11],
                  c[12], c[13]);
#endif
  } else if (line == "HOMETURN") {  // the friend at home hands over to the next now (testing; else every 3 minutes)
    homeT = millis() - HOME_TURN_MS;
    Serial.println("DONE");
  } else if (line.startsWith("LBPAGE ")) {  // V2: the Games menu at game n's leaderboard page (testing)
    v2GamesToBoard(atoi(line.c_str() + 7));
    openGamesMenu();
    Serial.println("DONE");
  } else if (line == "BOARDTEST") {  // V2: the leaderboard as the relay sent it on 2026-11-19, through the same messages (testing)
    boardTest();
    Serial.println("DONE");
  } else if (line == "PARTY") {  // the Party Boost screen (testing)
    partyOpen = true;
    Serial.println("DONE");
  } else if (line.startsWith("VISIT")) {
    startVisitWith(line.length() > 6 ? line.substring(6).toInt() : 0, false);
    Serial.println("DONE");
  } else if (line == "BATTLE") {
    startBattle();
    Serial.println("DONE");
  } else if (line == "ZONES") {
    openZones();
    Serial.println("DONE");
  } else if (line.startsWith("FISHMOCK ")) {  // V2: Reel Fishing's mockups, 1..19 (0: off)
    openZones();
    fishMockSet((uint8_t)atoi(line.c_str() + 9));
    Serial.println("DONE");
  } else if (line == "TOWER") {  // V2: Knomi Tower's screen (testing)
    openZones();
    towerOpen();
    Serial.println("DONE");
  } else if (line.startsWith("TOWERPET ") && pet.noSave) {  // V2: "TOWERPET dex lvl atk def spe": ready to climb (testing)
    int d = 6, l = 50, a = 50, df = 5, sp = 50;
    sscanf(line.c_str() + 9, "%d %d %d %d %d", &d, &l, &a, &df, &sp);
    if (pet.awaitingStarter()) pet.chooseStarter(4);
    if (d >= 1 && d <= DEX_COUNT) pet.speciesId = d;
    pet.ageMinutes = (uint32_t)l * MINUTES_PER_LEVEL;
    pet.trAtk = a, pet.trDef = df, pet.trSpe = sp;
    pet.energy = 100;
    pet.sleeping = false;
    pmd.load(pet.speciesId, pet.shiny);
    Serial.println("DONE");
  } else if (line.startsWith("TOWERBEST ") && pet.noSave) {  // V2: "TOWERBEST n": floors already won (testing)
    pet.towerBest = (uint8_t)line.substring(10).toInt();
    Serial.println("DONE");
  } else if (line.startsWith("TOWERCHEER ") && pet.noSave) {  // V2: "TOWERCHEER n": climbs lost in a row (testing)
    pet.towerCheer = (uint8_t)line.substring(11).toInt();
    Serial.println("DONE");
  } else if (line.startsWith("TOWERCHAL ") && pet.noSave) {  // V2: "TOWERCHAL bits": challenges done (testing)
    pet.towerChal = (uint8_t)line.substring(10).toInt() & 7;  // (TOWER_CH_ALL)
    Serial.println("DONE");
  } else if (line.startsWith("REPELS ") && pet.noSave) {  // "REPELS n": n Repels held (testing, pictures: a badge's tens)
    int n = line.substring(7).toInt();
    pet.repelHeld = (uint8_t)(n < 0 ? 0 : n > REPEL_MAX ? REPEL_MAX : n);
    Serial.println("DONE");
  } else if (line.startsWith("CARD ")) {  // "CARD p": the card at page p (6: the Repel's; testing)
    cardOpen = true;
    cardAch = false;
    int p = line.substring(5).toInt();
    cardPage = p < 0 ? 0 : (p > cardPageCount() - 1 ? cardPageCount() - 1 : p);
    Serial.println("DONE");
  } else if (line == "TROPHIES") {  // V2: the trophy room (testing)
    zoneScreen = ZS_NONE;
    cardOpen = cardAch = true;
    cardPage = 0;
    achDetail = -1;
    achGroup = -1;
    Serial.println("DONE");
  } else if (line == "TOWERWIN" && pet.noSave) {  // V2: the tower fight under way is won (testing)
    if (battleOpen && bTower && bPhase < BP_END) { bFoe.hp = 0; battleFinish(true); }
    Serial.println("DONE");
  } else if (line == "TOWERLOSE" && pet.noSave) {  // V2: ...or lost, its guardian a third down (testing)
    if (battleOpen && bTower && bPhase < BP_END) { bFoe.hp -= bFoe.hp / 3; bMe.hp = 0; battleFinish(false); }
    Serial.println("DONE");
  } else if (line.startsWith("TOWERSTEP ") && pet.noSave) {  // V2: "TOWERSTEP n": a climb under way jumps to step n (testing)
    towerJump((uint8_t)line.substring(10).toInt());
    Serial.println("DONE");
  } else if (line.startsWith("WILD ")) {  // specific foe (testing); "WILD 25 S": a shiny one
    bNextShiny = line.indexOf(" S") > 0 && pet.noSave;
    startBattleWith(line.substring(5).toInt());
    Serial.println("DONE");
  } else if (line == "HATCH") {
    pet.eggTap(); pet.eggTap(); pet.eggTap();
    Serial.println("DONE");
  } else if (line.startsWith("SPEC ")) {
    int n = line.substring(5).toInt();
    if (n >= 1 && n <= DEX_COUNT) {
      pet.prevSpeciesId = pet.speciesId;
      pet.speciesId = n;
      Serial.printf("species #%d %s\n", n, DEX_TBL[n].name);
    }
    Serial.println("DONE");
  } else if (line.startsWith("LVL ")) {
    pet.ageMinutes = (uint32_t)line.substring(4).toInt() * MINUTES_PER_LEVEL;
    Serial.println("DONE");
  } else if (line.startsWith("TIME ")) {
    uint32_t e = (uint32_t)line.substring(5).toInt();
    rtcSetEpoch(e);
    pet.setClock(e);
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line.startsWith("RTCSET ")) {  // RTC only (simulate power-offs in testing)
    rtcSetEpoch((uint32_t)line.substring(7).toInt());
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line == "TIME") {  // the clock, network time (0: none), the game's day and minutes lived
    Serial.printf("rtc=%u utc=%u net=%d day=%u life=%u age=%u\n", rtcEpoch(), clockUtcNow(), clockFromNetwork(),
                  pet.dayNumber(), pet.lifeMin, pet.ageMinutes);
    Serial.println("DONE");
  } else if (line == "GAL") {
    galleryOpen = !galleryOpen;
    galleryDetail = 0;
    lvGalleryReset();
    galleryDirty = true;
    if (!galleryOpen) galleryUnload();
    Serial.println("DONE");
  } else if (line == "SHINY") {  // toggles shiny on the current one (testing)
    pet.shiny = !pet.shiny;
    Serial.printf("shiny=%d\n", pet.shiny);
    Serial.println("DONE");
  } else if (line.startsWith("NICK ")) {
    pet.rename(line.substring(5).c_str());
    Serial.printf("nick=%s\n", pet.nick);
    Serial.println("DONE");
  } else if (line == "CAREDAY") {  // simulates a new cared-for day (testing): a day lived, too
    pet.lifeMin += 1440;
    pet.setClock(pet.lastSeenEpoch + 86400);
    pet.caress();
    Serial.printf("streak=%u bond=%u medals=0x%X\n", pet.streak, pet.bond, pet.medals);
    Serial.println("DONE");
  } else if (line == "SEND") {  // V2, the Lv 100 Club: the hold's SEND (the first 3 days)
    Serial.printf("send=%d\n", lvSend());
    Serial.println("DONE");
  } else if (line.startsWith("SWAP ") || line.startsWith("RAISE ")) {  // ...the Pokedex's SWAP or RAISE: "SWAP dex [shiny]"
    int d = 0, sh = 0;
    bool swap = line.startsWith("SWAP ");
    sscanf(line.c_str() + (swap ? 5 : 6), "%d %d", &d, &sh);
    int16_t outDex = pet.speciesId;
    bool outShiny = pet.shiny;
    uint16_t outLevel = pet.level();
    char outName[16];
    snprintf(outName, sizeof(outName), "%s", pet.nick[0] ? pet.nick : dexName(outDex));
    bool ok = swap ? pet.swapTo(d, sh) : pet.raiseNew(d, sh);
    if (ok) lvMomentStart(swap ? 2 : 3, outDex, outShiny, outLevel, outName);
    Serial.printf("%s=%d\n", swap ? "swap" : "raise", ok);
    Serial.println("DONE");
  } else if (line == "LVOPEN") {  // ...as if one of yours got to 3 days old (testing): the buttons, and the message
    pet.dbgOpen();
    pet.lvMsg = true;
    Serial.println("DONE");
  } else if (line == "KEPT") {  // ...the ones that wait
    Serial.printf("kept %u open=%d msg=%d club=%u:", pet.keptCount(), pet.lvOpen, pet.lvMsg, pet.clubCount());
    for (int i = 0; i < pet.keptCount(); i++) {
      const KeptMon *k = pet.keptAt(i);
      Serial.printf(" %d%s/%u", k->dex, k->shiny ? "*" : "", k->level());
    }
    Serial.println();
    Serial.println("DONE");
#ifdef BOARD_HOST
  } else if (line.startsWith("LVMT ")) {  // ...the moment at home held at t ms (-1: running), for a test copy's stills
    lvMomentHold(line.substring(5).toInt());
    Serial.println("DONE");
  } else if (line.startsWith("KEPT ")) {  // ...one that waits, made up (a computer's test copy): "KEPT dex shiny level [nick]"
    int d = 0, sh = 0, lv = 1;
    char nk[16] = "";
    sscanf(line.c_str() + 5, "%d %d %d %15s", &d, &sh, &lv, nk);
    KeptMon k;
    k.dex = d;
    k.shiny = sh;
    k.ageMinutes = (uint32_t)(lv > 0 ? lv - 1 : 0) * MINUTES_PER_LEVEL;
    k.geneAtk = k.geneDef = k.geneSpe = (uint8_t)(90 + random(21));
    k.trAtk = random(101);
    k.trDef = random(101);
    k.trSpe = random(101);
    strncpy(k.nick, nk, sizeof(k.nick) - 1);
    if (d >= 1 && d <= 151 && !pet.withYou(d, sh)) pet.dbgKeep(k);
    Serial.println("DONE");
#endif
  } else if (line == "RUN") {
    pet.startRunaway();
    Serial.println("DONE");
  } else if (line == "BEEP") {
    sfxPlay(SFX_HATCH);  // audio test
    Serial.println("DONE");
  } else if (line == "ABANDON") {
    pet.dbgRunawayReady();  // forces the "ready to run away" state (button test)
    Serial.println("DONE");
  } else if (line == "WIPE") {
    pet.factoryReset();     // wipes NVS and reboots -> new game (starter choice)
    Serial.println("DONE");
    clockWifiSignOff();
    delay(100);
    boardBeforeRestart();
    ESP.restart();
  } else if (line == "REG") {
    Serial.printf("pokedex %u/151:", pet.registeredCount());
    for (int i = 1; i <= 151; i++)
      if (pet.isRegistered(i)) Serial.printf(" %d", i);
    Serial.println();
    Serial.println("DONE");
  } else if (line == "HEALTH") {
    Serial.printf("up=%lus heap=%u min=%u sd=%d mon=%d slowest=%lums slow=%lu\n",
                  (unsigned long)(millis() / 1000), ESP.getFreeHeap(),
                  ESP.getMinFreeHeap(), sdReady, pmd.loaded || mon.loaded, (unsigned long)loopMaxMs,
                  (unsigned long)loopSlowCount);
    Serial.println("DONE");
  } else if (line == "STATS") {
    Serial.printf("spec=%d lv=%u food=%u joy=%u energy=%u hyg=%u mistakes=%u sd=%d mon=%d bat=%d usb=%d rtc=%u\n",
                  pet.speciesId, pet.level(), pet.fullness, pet.joy, pet.energy,
                  pet.hygiene, pet.careMistakes, sdReady, mon.loaded,
                  batPercent(), usbPresent(), rtcEpoch());
    Serial.printf("weight=%u atk=%u def=%u spe=%u genes=%u/%u/%u tr=%u/%u/%u berry=%d\n",
                  pet.weight, pet.atkStat(), pet.defStat(), pet.speStat(),
                  pet.geneAtk, pet.geneDef, pet.geneSpe,
                  pet.trAtk, pet.trDef, pet.trSpe, pet.berryKnown);
    Serial.printf("shiny=%d streak=%u/%u bond=%u medals=0x%X(%u) nick=%s\n",
                  pet.shiny, pet.streak, pet.bestStreak, pet.bond, pet.medals,
                  pet.totalMedals, pet.nick);
    Serial.println("DONE");
  }
}

// ---------- touch input ----------

bool inPetZone(int16_t x, int16_t y) {
  int n = partyAtHome();
  if (n)  // with others around, yours stands in the middle
    return abs(x - homeMineX()) < (n <= 2 ? 72 : 56) && y > PET_GROUND - (n <= 2 ? 150 : 115) && y < HOME_PANEL_Y;
  return x > 110 && x < 356 && y > 95 && y < PET_GROUND + 12;  // V2: down to its feet (it stands higher)
}

// press preview (press.h): the control under the finger, drawn by pressOverlay() on each flush
PressTarget pressT;
bool pressOn = false;
bool pressSoftGone = false;  // this touch moved off a soft target (a buddy): a swipe, no preview till lift
bool pressTargetAt(int16_t x, int16_t y, PressTarget &t);  // prototypes (defined at the end)
void v2DexEntryPos(int16_t dex, int &pos, int &n);          // V2: an entry's side buttons (menus_v2.h)
void v2DexEntryStep(int d);
bool v2DexEntryArrowTap(int16_t x, int16_t y);
bool v2PressNav(int16_t x, int16_t y, PressTarget &t, int page, int pages, int arrowY, bool hasX, int cy = CLOSE_Y);
bool v2PressDexEntry(int16_t x, int16_t y, PressTarget &t);  // the side buttons' and the X's press previews,
bool v2PressTrophies(int16_t x, int16_t y, PressTarget &t);  // the trophy room's (menus_v2.h)
static bool v2GamesTurn(int d);  // the Games menu's pages (menus_v2.h)
void gameTap(int16_t x, int16_t y);

// screens that only repaint on a change must repaint when the highlight moves
extern bool screenKeyValid;
void pressRepaint() {
  screenKeyValid = false;
  galleryDirty = true;
  eggPickDirty = true;
}

void pressUpdate(int16_t x, int16_t y) {
  PressTarget t;
  bool on = !swallowGesture && !pressSoftGone && pressTargetAt(x, y, t);
  if (on && t.soft) {  // a buddy: only for a finger resting on it, so swipes over buddies stay swipes
    if (pressSoftMoved(x - tX0, y - tY0)) pressSoftGone = true;
    on = pressSoftShows(x - tX0, y - tY0, millis() - tStart);
  }
  // where left and right turn pages (buddies, time/settings, the card), a sideways drag is a swipe
  bool pagesSideways = buddyMenuOpen || cardOpen || (clockOpen && wifiSetupState() == WS_OFF);
  if (pagesSideways && abs(x - tX0) > 40 && abs(x - tX0) > abs(y - tY0)) on = false;
  // the preview only for a finger held still on the control a while (Fedor: "on HOLD. But not right away on
  // touch"): a swipe or a slide across controls shows nothing, and lifts on nothing. Once it shows, it follows the
  // finger to a neighbour at once, and the lift chooses
  static PressTarget holdT;
  static bool holdHave = false;
  static uint32_t holdSince = 0;
  static int16_t holdX = 0, holdY = 0;
  if (on) {
    bool same = holdHave && t.x == holdT.x && t.y == holdT.y && t.w == holdT.w && t.h == holdT.h &&
                !pressHoldMoved(x - holdX, y - holdY);
    if (!same) {
      holdT = t;
      holdHave = true;
      holdSince = millis();
      holdX = x;
      holdY = y;
    }
    if (!pressOn && millis() - holdSince < PRESS_HOLD_MS) on = false;
  } else {
    holdHave = false;
  }
  if (on == pressOn && (!on || (t.x == pressT.x && t.y == pressT.y && t.w == pressT.w && t.h == pressT.h))) return;
  pressOn = on;
  if (on) pressT = t;
  pressRepaint();
}

// finger lifted: true if it was on a control and the gesture wasn't a quick swipe
bool pressRelease() {
  bool picked = pressOn && !pressIsFlick(tXl - tX0, tYl - tY0, millis() - tStart);
  pressSoftGone = false;
  if (pressOn) {
    pressOn = false;
    pressRepaint();
  }
  return picked;
}

// A control acts the moment a finger touches it or a mouse button goes down, in every build (Fedor, 2026-11-18,
// after trying it on the Knomi: "this instant click feels way better"), with no press preview: that shows only
// for a finger held still on a control it didn't land on (pressUpdate()). A swipe that starts on a control presses
// it; one that starts off them turns the page. Swipes, holds, the pet and buddies act on the lift. The console's
// TAPDOWN 0/1 turns it off (back to acting on the lift).
bool gTapOnDown = true;
static bool tapDownNow() { return gTapOnDown; }
static bool tapDownDone = false;  // this touch already acted on its way down: the rest of it does nothing
static void tapDownTry(int16_t x, int16_t y, bool game) {
  if (!tapDownNow() || swallowGesture) return;
  PressTarget t;
  if (!pressTargetAt(x, y, t) || t.soft) return;
  tapDownDone = true;
  swallowGesture = true;  // the rest of this touch: no preview, nothing on the lift, whichever screen it lands on
  if (!game) onTap(x, y);
  else if (introUp()) introTouch(x, y, x, y, true);
  else gameTap(x, y);
}

// the touch is resolved on finger LIFT to tell a tap from a swipe
void handleTouch() {
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll < 20) return;  // 50 Hz is plenty for a finger
  lastPoll = millis();
  // we only touch the bus if the chip signaled via INT or the finger is still down (we
  // need to detect the lift). Reading the sleeping CST9217 hung for ~1s and
  // froze the whole loop; SensorLib does not honor the Wire timeout.
  if (!gTouchIrq && !wasPressed) return;
  gTouchIrq = false;
  // An address-only cycle before reading. Without it, getPoint() hung for
  // exactly 1000 ms (the I2C driver's default timeout, which SensorLib does not
  // bound) and froze the whole loop: that is what was perceived as "the minigame
  // freezes for 2-3 seconds when tapping the ball" (issue #16), because there the taps
  // are fast and back to back.
  //
  // Measured on the board, playing the same thing (~470 reads, score ~50):
  //   without this line: 5 stalls of 1000 ms in 60 s
  //   with it:        0
  // The reject counter came out 0 in both cases, so it does NOT work by
  // skipping reads when the chip doesn't answer: what it does is wake it up,
  // so the next read doesn't find the CST9217 asleep.
  //
  // Not on the XL: there the touch task reads the chip (getPoint() takes from its queue) and the chip never sleeps,
  // so this cycle was only a second user of the bus. And it crashed the XL (its crash record, 2026-11-24): an
  // address-only cycle is ESP-IDF 5.5.4's i2c_master_probe(), which keeps its steps on its own stack and doesn't
  // clear the bus's "a read is under way" mark. After a touch read that stopped partway, the probe's end ran the
  // I2C interrupt's read code with the old read's step number, past the probe's 2 steps: it wrote the received
  // byte through whatever lay past them on the stack (a crash in the interrupt, or a stray write somewhere).
#ifndef BOARD_WS21
  Wire.beginTransmission(TOUCH_ADDR);
  if (Wire.endTransmission() != 0) return;  // no response: retry in 20 ms
#endif
  int16_t x, y;
  bool pressed = touch.getPoint(&x, &y, 1) > 0;
  if (v2StartupTouch(pressed)) {  // V2: the start-up: a tap skips it, and nothing under it is pressed (startup_v2.h)
    if (pressed) wakeUI();
    wasPressed = pressed;
    return;
  }
  if (pressed) v2PlayInputAt = millis();  // V2: a finger on it
  if (pressed && !wasPressed) tapDownDone = false;

#ifdef BOARD_KNOMI_V2
  // wifi password: a finger presses the key it touches (tapDownNow()); otherwise the key lights up under it and is
  // pressed on release, so you can slide to the right one
  if (clockOpen && clockPage == V2_WIFI_PAGE && wifiSetupState() == WS_PASS) {
    if (pressed) {
      wakeUI();
      if (!wasPressed && tapDownNow()) {
        tapDownDone = true;
        settingsTap(x, y);
      } else if (!tapDownDone) {
        wifiKbX = x;
        wifiKbY = y;
        wifiKbHover = wifiKeyAt(x, y);
      }
    } else if (wasPressed) {
      wifiKbHover = -1;
      if (!tapDownDone) settingsTap(wifiKbX, wifiKbY);  // (not a touch that opened the keyboard on its way down)
    }
    wasPressed = pressed;
    return;
  }
#endif

  // games: the touch is resolved on finger lift, so that swiping up exits
  // without pressing anything on the way. Only the Rock Hopper jump fires on touch-down: there every ms counts.
  if (!(kbOpen && gTagKbOverGame) &&  // (V2: the gamer tag's keyboard over a game's card: a menu's touch)
      (battleOpen || quizOpen || gamesMenuOpen || gameOpen || runOpen || surfOpen || dungeonOpen || zoneScreen || sdOpen || vbOpen ||
       fishOpen || pinOpen || bmOpen || psOpen || rdOpen)) {
    if (pressed) { tXl = x; tYl = y; }  // tXl: aim with the finger where there is no accelerometer
    if (pressed && !wasPressed) {
      tX0 = x;
      tY0 = y;
      tStart = millis();
      dnHeld = dnTouchWalked = false;
      // only wakes if nothing was visible: dimmed, the game in progress continues (in
      // Berry Drop tilting needs no touch, so it dims while playing)
      swallowGesture = dimStage >= DIM_OFF || screenOff;
      screenOff = false;
      wakeUI();
      if (runOpen && !introUp() && !swallowGesture) runJump = true;
      if (fishOpen && !introUp() && !swallowGesture) fishTouchDown(x, y);  // a cast, a strike, a reel: on the touch
      if (bmOpen && !introUp() && !swallowGesture) matchTouchDown(x, y);  // BerryMatch: a piece picked or swapped as it's touched
      if (psOpen && !introUp() && !swallowGesture) snapTouchDown();  // Pic Snap: the photo, as the finger goes down
      if (rdOpen && !introUp() && !swallowGesture) rushTouchDown(x, y);  // Rush Defend: the special, on its badge
      tapDownTry(x, y, true);
    }
    if (pressed && dungeonOpen) dungeonHold(!wasPressed);  // Dungeon Crawler: a finger walks, and on while it's held
    if (pressed) {
      pressUpdate(x, y);
    } else if (wasPressed) {
      wakeUI();
      bool picked = pressRelease();
      if (!swallowGesture) {
        if (introUp()) {  // a game's card is up: its button or a swipe sends it off, nothing else
          introTouch(tX0, tY0, tXl, tYl, picked);
        } else if (picked) {
          gameTap(tXl, tYl);  // the control under the finger when it lifted
        } else if (bmOpen && matchDrag(tX0, tY0, tXl, tYl)) {
          // BerryMatch: a drag on the board is a piece swiped, not a swipe out of the game
        } else if (swipeUpQuit(tX0, tY0, tXl, tYl, millis() - tStart) && !battleOpen &&  // V2: no swipe out of a battle
                   !(dungeonOpen && dnHeld)) {  // ...nor of Dungeon Crawler by a finger that walked (held still, then
                                                // slid up to turn: Fedor, 2026-12-01, the game closing by itself)
          if (zoneScreen) zoneBack();  // (Fedor: "you can swipe out of a battle. Which means you can cancel out a run")
          else quitGame();
        } else if (zoneScreen && abs(tXl - tX0) >= 40 && abs(tYl - tY0) < abs(tXl - tX0)) {
          zoneTurnPage(tXl > tX0 ? -1 : 1);  // left advances, as in the Pokedex
        } else if (gamesMenuOpen && abs(tXl - tX0) >= 40 && abs(tYl - tY0) < abs(tXl - tX0)) {
          if (v2GamesTurn(tXl > tX0 ? -1 : 1)) sfxPlay(SFX_TAP);  // V2: the Games menu's pages, left advancing
        } else if (abs(tXl - tX0) < 40 && abs(tYl - tY0) < 40) {
          if (!(dungeonOpen && dnTouchWalked)) gameTap(tX0, tY0);  // (a finger that walked: its steps were all)
        }
      }
    }
    wasPressed = pressed;
    return;
  }

  if (pressed && !wasPressed) {  // gesture starts
    tX0 = tXl = x;
    tY0 = tYl = y;
    tStart = millis();
    holdFired = false;
    swallowGesture = (dimStage > 0) || screenOff;  // if it was dark, it only wakes
    screenOff = false;
    wakeUI();
    tapDownTry(x, y, false);
  } else if (pressed) {  // still held down
    tXl = x;
    tYl = y;
    // V2: a hold on the pet opens the radial menu (Fedor); held on still in its middle, the release dialog below
    if (!v2RadialOpen && !holdFired && !swallowGesture && !galleryOpen && !cardOpen && !kbOpen && !clockOpen &&
        !buddyMenuOpen && !partyOpen && !tradeOpen && millis() - tStart > V2_RADIAL_HOLD_MS && abs(tXl - tX0) < 30 &&
        abs(tYl - tY0) < 30 && inPetZone(tX0, tY0) && !pet.isEgg() && !confirmUntil && !pet.ceremony && !homeModal() &&
        !feedMenuUntil && !choiceKind)
      v2RadialStart();
    if (v2RadialOpen) v2RadialHover = v2RadialAt(tXl, tYl);
    // long press without moving on the pet -> release dialog
    if (!holdFired && !swallowGesture && !galleryOpen && !cardOpen && !kbOpen && !clockOpen && !buddyMenuOpen && !partyOpen && !tradeOpen && millis() - tStart > 3000 &&
        abs(tXl - tX0) < 30 && abs(tYl - tY0) < 30 && inPetZone(tX0, tY0) &&
        !pet.isEgg() && !confirmUntil && !pet.ceremony && !homeModal() && !lvCardUp() && !lvEvoWarnUp()) {
      // V2, the Lv 100 Club: in the first 3 days it asks to send it to the Pokedex (lvSendDialog()); after them it
      // asks nothing (the Pokedex's SWAP and RAISE do it), but EVOLVE's box, while it can evolve
      if (pet.canSend() || pet.canEvolveNow()) confirmUntil = millis() + 10000;
      holdFired = true;
      v2RadialOpen = false;  // V2: (the radial menu gives way)
    }
  }
  if (pressed) {
    if (!holdFired && !v2RadialOpen) pressUpdate(x, y);
  } else if (wasPressed) {  // finger lifts: resolve gesture
    wakeUI();
    if (v2RadialOpen && !holdFired) {  // V2: the radial menu takes the lift
      pressRelease();
      if (!swallowGesture) v2RadialLift(tXl, tYl);
      wasPressed = pressed;
      return;
    }
    int dx = tXl - tX0, dy = tYl - tY0;
    uint32_t dt = millis() - tStart;
    bool picked = pressRelease();
    if (!holdFired && !swallowGesture) {
      if (picked) onTap(tXl, tYl);  // the control under the finger when it lifted
      else if (abs(dx) > 80 && abs(dy) < 70 && dt < 800) onSwipe(dx > 0 ? 1 : -1);
      else if (abs(dy) > 80 && abs(dx) < 70 && dt < 800) onSwipeV(dy > 0 ? 1 : -1);
      else if (dt < 1500 && abs(dx) < 40 && abs(dy) < 40) onTap(tX0, tY0);
    }
  }
  wasPressed = pressed;
}

// vertical swipe: opens/closes the pet card
void openClock();  // prototype

void onSwipeV(int dir) {
  if (playMenuOpen) {  // up: back to the buddy menu
    if (dir < 0) { playMenuOpen = false; buddyMenuOpen = true; }
    return;
  }
  if (partyOpen) {  // up: back home
    if (dir < 0) partyOpen = false;
    return;
  }
  if (pet.awaitingStarter() || pet.awaitingEggPick() || buddyMenuOpen || tradeOpen) return;  // blocked while choosing
  if (gameOpen || galleryOpen || kbOpen || battleOpen || quizOpen || gamesMenuOpen || pet.ceremony) return;
  if (clockOpen) {
    if (wifiSetupState() == WS_PASS) return;  // a shifted touch must not discard the typed password
    wifiSetupStop();
    clockOpen = false;
    return;
  }
  if (cardOpen) {
    if (achDetail >= 0) achGroup = v2TrophyGroup(achDetail);  // V2: a medal's card goes back to its group's shelf
    if (achDetail >= 0) achDetail = -1;  // a medal's card: back to the medals
    else if (cardAch && achGroup >= 0) achGroup = -1;  // V2: a shelf, back to the room
    else if (dir < 0 && !cardAch) cardOpen = false;  // up closes the card
    return;
  }
  return;  // V2: no swipes on home: hold your Pokemon for the ring that opens these (radial_v2.h), with room for more
}

// swipe: dir +1 = to the right
void onSwipe(int dir) {
  if (partyOpen) return;
  if (buddyMenuOpen) {  // its stats and Battle/Trade/Play: left advances, as on the card
    int p = (int)buddyPage + (dir > 0 ? -1 : 1);
    if (p >= 0 && p <= 1) buddyPage = p;
    return;
  }
  if (tradeOpen) {
    int pages = (pet.formCount() + 15) / 16;
    int np = trPage - dir;
    if (trPhase == TR_PICK && np >= 0 && np < pages) trPage = np;
    return;
  }
  if (pet.awaitingEggPick()) {
    int pages = (pet.pickCount() + DEXG_PAGE - 1) / DEXG_PAGE;  // V2: nine a page, as the Pokedex (the kept ones first)
    int np = eggPickPage - dir;  // swiping left advances a page
    if (!eggPickDetail && np >= 0 && np < pages) {
      eggPickPage = np;
      eggPickDirty = true;
    }
    return;
  }
  if (pet.awaitingStarter()) return;  // blocked during the starter choice
#ifdef BOARD_KNOMI_V2
  if (clockOpen && tzPickOpen && clockPage == 0) {  // the time zone picker: the next city, left advancing
    tzPickStep(dir > 0 ? -1 : 1);
    return;
  }
#endif
#if HAS_MUSIC
  if (clockOpen && soundOpen) return;  // V2: the Sound page is one page
#endif
  if (clockOpen && wifiSetupState() == WS_OFF) {  // V2: Settings, (the Knomi's Wi-Fi,) About; left advances
    int next = clockPage + (dir > 0 ? -1 : 1);
    if (next >= 0 && next < V2_CLOCK_PAGES) {
      if (next == 0 && clockPage != 0 && !clockEdited) clockLoadNow();  // may have synced in settings
      clockPage = next;
    }
    return;
  }
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)  // on the host, wifi is the system's business: there is no page
  if (clockOpen && wifiSetupState() == WS_OFF) {  // time <-> settings; left advances
    uint8_t next = dir > 0 ? 0 : 1;
    if (next == 0 && clockPage != 0 && !clockEdited) clockLoadNow();  // may have synced in settings
    clockPage = next;
    return;
  }
#endif
  if (gameOpen || kbOpen || clockOpen) return;
  if (cardOpen) {  // inside the card or the achievements: switch pages
    if (achDetail >= 0) {  // a medal's card: back to the medals
      int g = v2TrophyGroup(achDetail), p = v2TrophyPos(achDetail) + (dir > 0 ? -1 : 1);  // V2: a swipe steps
      if (p >= V2_TR_GROUP_FIRST[g] && p < V2_TR_GROUP_FIRST[g + 1]) achDetail = V2_TROPHY_ORDER[p];  // through its group
      return;
    }
    if (cardAch) {  // V2: the trophy room and its groups' shelves
      if (achGroup >= 0) {  // a shelf: on through the five, back past the first to the room
        int g = achGroup + (dir > 0 ? -1 : 1);
        if (g < V2_TR_GROUPS) achGroup = g < 0 ? -1 : g;
      } else if (dir < 0) {
        achGroup = 0;  // the room: left, on to the first shelf
      } else {
        cardOpen = cardAch = false;  // right: home
      }
      return;
    }
    int p = (int)cardPage + (dir > 0 ? -1 : 1);  // left advances
    if (p < 0 && cardAch) {  // back past the first: home, as the Pokedex does
      cardOpen = cardAch = false;
      return;
    }
    cardPage = p < 0 ? 0 : (p > cardPageCount() - 1 ? cardPageCount() - 1 : p);
    return;
  }
  if (!galleryOpen) return;  // V2: no swipes on home: hold your Pokemon for the ring (radial_v2.h)
  if (!galleryOpen && dir < 0) {  // right to left on home: the achievements, off to the right
    if (!pet.ceremony && !confirmUntil && !pet.isEgg()) {
      cardOpen = cardAch = true;
      cardPage = 0;
      achDetail = -1;
      achGroup = -1;  // V2: the room
    }
    return;
  }
  if (!galleryOpen) {  // left to right: the Pokedex, off to the left
    if (!pet.ceremony && !confirmUntil) {
      galleryOpen = true;
      galleryPage = 0;
      galleryDetail = 0;
      lvGalleryReset();
      galleryDirty = true;
    }
    return;
  }
  if (galleryDetail) {  // V2: an entry's swipe steps through the Pokedex, as its side buttons do
    if (lvEntryAsking()) return;  // (its SWAP or RAISE question is up: it waits for an answer)
    lvEntryReset();
    v2DexEntryStep(-dir);
    return;
  }
  if (lvChampOpen()) return;  // (a champion's card: its X, or a tap, goes back to the club's page)
  if (galleryDetail) {  // in detail: back to the grid
    galleryDetail = 0;
    galleryUnload();
    galleryDirty = true;
    return;
  }
  int np = galleryPage - dir;  // swiping left advances a page
  if (np < 0) {                // going back from the first = exit
    galleryOpen = false;
    galleryUnload();
    return;
  }
  if (np > lvDexPages() - 1) np = lvDexPages() - 1;  // (V2: the Lv 100 Club's pages after the 17)
  if (np != galleryPage) {
    galleryPage = np;
    galleryDirty = true;
  }
}

static void v2StarterTap(int16_t x, int16_t y);  // V2: the starter screen (starter_v2.h, included with the scene)
static void v2StarterScreen();
static bool v2RepelSeat();  // V2: the Repel in the backpack (repel_v2.h)
static void v2RepelUse();
static int v2FeedAt(int16_t x, int16_t y);  // V2: the backpack's seats (scene_v2.h)
static int v2FeedFoods();
static void v2FoodDropStart(int item);
void onTap(int16_t x, int16_t y) {
  // Serial.printf("TOUCH %d %d\n", x, y);  // diagnostic (silenced: floods the log)
  if (cloudView() == CV_NONE) cloudTouched();  // after a quiet minute: is this game still here? (save codes)
  if (v2CloudScreenUp()) {  // the save code's screens, over everything (cloud_v2.h)
    v2CloudScreenTap(x, y);
    return;
  }
  if (kbOpen && v2CodeKbUp()) {  // ...and its keyboard, over the starters too
    keyboardTap(x, y);
    return;
  }
  if (lvMomentTap()) return;  // V2, the Lv 100 Club: caught into a ball, the new one out of one (champions_v2.h)
  if (pet.awaitingStarter()) {  // first game: choose starter
    v2StarterTap(x, y);  // V2: tap one, then YES (starter_v2.h)
    return;
  }
  if (pet.awaitingEggPick()) {
    eggPickTap(x, y);
    return;
  }
  if (buddyMenuOpen) {
    buddyMenuTap(x, y);
    return;
  }
  if (partyOpen) {
    partyTap(x, y);
    return;
  }
  if (playMenuOpen) {
    playMenuTap(x, y);
    return;
  }
  if (tradeOpen) {
    tradeTap(x, y);
    return;
  }
  if (galleryOpen) {
    galleryTap(x, y);
    return;
  }
  if (kbOpen) {
    keyboardTap(x, y);
    return;
  }
  if (clockOpen) {
#if HAS_MUSIC
    if (soundOpen) {  // V2: the Sound page (sound_v2.h)
      v2SoundTap(x, y);
      return;
    }
#endif
#if defined(BOARD_KNOMI_V2)
    if (!tzPickOpen && clockPage == 0 && clockLocked() && x >= V2_RESET_X0 - 3 && x <= V2_RESET_X1 + 3 &&
        y >= V2_RESET_Y0 - 3 && y <= V2_RESET_Y1 + 3) {  // V2: START OVER asks first, on the home screen
      sfxPlay(SFX_TAP);
      knomiAskReset();
      return;
    }
#endif
    if (!tzPickOpen && wifiSetupState() == WS_OFF && !(clockPage == V2_ABOUT_PAGE && v2AboutQrOpen())) {  // V2: the side buttons turn the pages
      int a = pageArrowAt(x, y, clockPage, V2_CLOCK_PAGES, V2_PAGE_ARROW_Y);
      if (a) {
        sfxPlay(SFX_TAP);
        onSwipe(a < 0 ? 1 : -1);  // as a swipe would
        return;
      }
    }
    clockTap(x, y);
    return;
  }
  if (pet.ceremony) return;  // no buttons during the farewell
  if (cardOpen) {
    if (cardAch && achDetail >= 0) {  // a medal's card: the X goes back to the medals
      int g = v2TrophyGroup(achDetail), pos = v2TrophyPos(achDetail) - V2_TR_GROUP_FIRST[g];
      int a = pageArrowAt(x, y, pos, v2TrophyGroupSize(g), V2_PAGE_ARROW_Y);
      if (a) {  // V2: the side buttons step through its group
        sfxPlay(SFX_TAP);
        achDetail = V2_TROPHY_ORDER[V2_TR_GROUP_FIRST[g] + pos + a];
        return;
      }
      if (closeHit(x, y)) achGroup = g;  // V2: the X goes back to its group's shelf
      if (closeHit(x, y)) {
        sfxPlay(SFX_TAP);
        achDetail = -1;
      }
      return;
    }
    if (!cardAch) {  // V2: the side buttons turn the card's pages, as a swipe would
      int a = pageArrowAt(x, y, cardPage, cardPageCount(), V2_PAGE_ARROW_Y);
      if (a) {
        sfxPlay(SFX_TAP);
        onSwipe(a < 0 ? 1 : -1);
        return;
      }
    }
    if (cardAch) {  // V2: the trophy room: a tap opens the group it's on. A shelf: its side buttons step through the
      bool onX = closeHit(x, y);  // five, a tap on a thing opens its card, the X goes back to the room
      if (achGroup < 0) {
        int g = v2TrophyGroupAt(x, y);
        if (onX || g >= 0) sfxPlay(SFX_TAP);
        if (onX) cardOpen = cardAch = false;
        else if (g >= 0) achGroup = g;
        return;
      }
      int a = pageArrowAt(x, y, achGroup, V2_TR_GROUPS, V2_PAGE_ARROW_Y), m = v2ShelfAt(achGroup, x, y);
      if (a || onX || m >= 0) sfxPlay(SFX_TAP);
      if (a) achGroup += a;
      else if (onX) achGroup = -1;
      else if (m >= 0) achDetail = m;
      return;
    }
    if (!cardAch && cardPage == 0 && y < cardNameBottom + 12) openKeyboard();  // tap the name (or its pencil) = rename
#ifndef BOARD_KNOMI_V2  // on the Knomi, battle opens with the physical button
    else if (!cardAch && cardPage == 1 && y >= 300 && y <= 340 && x >= 96 && x <= 370) {
      cardOpen = false;            // battle button
      startBattle();
    }
#endif
    else if (cardAch && achMedalAt(x, y) >= 0) {  // a medal: its card
      sfxPlay(SFX_TAP);
      achDetail = achMedalAt(x, y);
    }
    else if (closeHit(x, y)) {
      sfxPlay(SFX_TAP);
      cardOpen = cardAch = false;
    }
    return;
  }
  if (lvCardUp()) {  // V2, the Lv 100 Club: the message at 3 days old, waiting for an answer (champions_v2.h)
    lvCardTap(x, y);
    return;
  }
  if (lvEvoWarnUp()) {  // ...evolving into a form that waits: EVOLVE replaces it, BACK keeps it
    if (lvEvoWarnTap(x, y)) {
      int16_t old = pet.speciesId;
      pet.evolve();
      evoPmd.load(old, pet.shiny);
    }
    return;
  }
  if (choiceKind) {          // decision dialog: action button (top) / keep (bottom)
    bool b1 = (x >= 93 && x <= 373 && y >= 206 && y <= 258);  // action
    bool b2 = (x >= 93 && x <= 373 && y >= 268 && y <= 320);  // keep / stay together
    if (choiceKind == 1) {                 // evolution
      if (b1) { int16_t old = pet.speciesId; pet.evolve(); evoPmd.load(old, pet.shiny); }
      else if (b2) pet.declineEvolve();
    } else if (choiceKind == 4) {          // runaway: caring for it is the top option
      if (b1) pet.rescue();
      else if (b2) pet.startRunaway();
    } else if (choiceKind == 5) {          // the buddy invites
      if (b1) buddyAcceptInvite();
      else buddyDeclineInvite();
    } else if (choiceKind == 3 && !v2ResetSure && b1) {  // V2: ERASE EVERYTHING asks once more (Fedor)
      v2ResetSure = true;
      v2ResetSureT = millis();
      choiceUntil = millis() + 12000;
      sfxPlay(SFX_DENY);
      return;
    } else if (choiceKind == 3 && v2ResetSure && b2 && millis() - v2ResetSureT > 500) {  // the second time it's below
      pet.factoryReset();
      clockWifiSignOff();
      delay(100);
      boardBeforeRestart();
      ESP.restart();
    }
    choiceKind = 0;
    return;
  }
  if (confirmUntil) {        // the hold's dialog: SEND / KEEP (the first 3 days), and EVOLVE while it can
    if (timeLeft(confirmUntil) && pet.canSend() && x >= V2_REL_X0 - 4 && x <= V2_REL_X1 + 4 && y >= V2_REL_Y0 - 4 &&
        y <= V2_REL_Y1 + 4) {
      confirmUntil = 0;
      lvSend();  // V2: SEND: caught into a Poke Ball, then the pick (KEEP, or anywhere else, keeps it)
      return;
    } else if (timeLeft(confirmUntil) && pet.canEvolveNow() && x >= V2_HEVO_X0 - 4 && x <= V2_HEVO_X1 + 4 &&
             y >= V2_HEVO_Y0 - 4 && y <= V2_HEVO_Y1 + 4) {  // EVOLVE, while it can: as the evolve dialog's
      if (pet.evolveReplaces()) {  // into a form that waits: it warns first (Fedor: "a warning that it would overwrite")
        lvEvoWarnOpen();
      } else {
        int16_t old = pet.speciesId;
        pet.evolve();
        evoPmd.load(old, pet.shiny);
      }
    }
    confirmUntil = 0;
    return;
  }
  if (feedMenuUntil) {       // food picker: V2's bubble out of the bag, four seats a row
    int item = timeLeft(feedMenuUntil) ? v2FeedAt(x, y) : -1;
    if (item >= v2FeedFoods()) {  // the Repel: it starts, and the bag closes
      v2RepelUse();
      feedMenuUntil = 0;
    } else if (item >= 0) {  // a food: it drops onto your Pokemon, and the bag stays open for another (Fedor)
      if (item == 3) pet.feedCandy();
      else pet.feedBerry(item);
      sfxPlay(SFX_EAT);
      v2FoodDropStart(item);
      feedMenuUntil = millis() + 6000;
    } else {
      feedMenuUntil = 0;  // anywhere else: it closes
    }
    return;
  }
  if (pet.isEgg()) return;  // (no Pokemon yet: nothing to tap)
  if (homeModalTap(x, y)) return;  // a medal or evolving is up: it answers, nothing behind
  if (partyPillAt(x, y)) {  // the Party Boost button
    sfxPlay(SFX_TAP);
    partyOpen = true;
    partyVisitor = partyVisitorOnly = false;
    return;
  }
  if (visitorAt(x, y)) {  // the visitor: its stats (it has no menu)
    sfxPlay(SFX_TAP);
    partyOpen = partyVisitor = partyVisitorOnly = true;
    return;
  }
  int bt = buddyAt(x, y);
  if (bt >= 0) {
    sfxPlay(SFX_TAP);
    if (bsState == BS_IDLE) buddySelect(bt);
    buddyPage = 1;  // straight to Battle/Trade/Play; its stats are a swipe away
    buddyFromParty = false;
    buddyMenuOpen = true;
    return;
  }
  // V2: the name: its keyboard, the name as it shows already typed (Fedor)
  if (homeNameAt(x, y, nullptr)) {
    sfxPlay(SFX_TAP);
    openKeyboard();
    return;
  }
  // evolution button: opens the evolve/keep dialog
  if (pet.wantEvolveButton() && x >= EVO_BTN_X && x <= EVO_BTN_X + EVO_BTN_W &&
      y >= EVO_BTN_Y && y <= EVO_BTN_Y + EVO_BTN_H) {
    choiceKind = 1; choiceUntil = millis() + 12000;
    return;
  }
  // ending buttons (same box): both open a dialog
  if (x >= FAR_BTN_X && x <= FAR_BTN_X + FAR_BTN_W &&
      y >= FAR_BTN_Y && y <= FAR_BTN_Y + FAR_BTN_H) {
    if (pet.canRunawayNow()) { choiceKind = 4; choiceUntil = millis() + 12000; return; }
  }
  int i = buttonAt(x, y);
  if (i >= 0) {
    Serial.printf("BTN %d\n", i);
    sfxPlay(SFX_TAP);
    if (i == 0) {
      if (!pet.sleeping) {  // V2: opened from closed, the band slides up out of the bag
        if (!feedMenuUntil || !timeLeft(feedMenuUntil)) v2FeedOpenT = millis();
        feedMenuUntil = millis() + 6000;
      }
    } else if (i == 1) {
      v2GamesToCarts();  // V2: opened from home, the cartridges (a game's end opens its own page)
      openGamesMenu();
    } else if (i == 2) {
      openZones();
    } else if (i == BTN_LIGHT) {
      pet.toggleLight();
    } else {
      startBath();
    }
    return;
  }
  // tap the pet = caress
  if (inPetZone(x, y)) {
    Serial.println("PET");
    pet.caress();
    if (!pet.sleeping) sfxPlay(SFX_HEART);
#if HAS_MUSIC
    v2SayPet();  // V2: it says its name
#endif
  }
}

// A medal (or a streak) being celebrated, the evolve button, or the goodbye ("wants to tell you..."):
// drawn over everything with the rest dimmed, and nothing behind answers a tap. A tap off it puts it
// away (the medal seen; evolving asked again later, as Keep; the goodbye as "stay together").
bool homeModal() {
  if (pet.isEgg() || pet.ceremony) return false;
  return pet.showMedal() || pet.showMilestone() || pet.wantEvolveButton();
}

bool homeModalTap(int16_t x, int16_t y) {
  if (!homeModal()) return false;
  if (celebrationTap(x, y)) return true;  // on the banner: the medal's page
  if (pet.showMedal() || pet.showMilestone()) {
    pet.endCelebration();  // off it: seen
    return true;
  }
  if (pet.wantEvolveButton()) {
    if (x >= EVO_BTN_X && x <= EVO_BTN_X + EVO_BTN_W && y >= EVO_BTN_Y && y <= EVO_BTN_Y + EVO_BTN_H) {
      choiceKind = 1;  // the evolve/keep dialog
      choiceUntil = millis() + 12000;
    } else {
      EVO_DECLINE_IF pet.declineEvolve();  // off it: as Keep, asked again an hour later (V2: NOT NOW only)
    }
    return true;
  }
  return true;
}

#ifdef BOARD_HOST
// The Mac and Windows apps and the web page ask these: the auto-update setting (kept with the game, like
// the Knomi's), and whether an update may go in now: the home screen showing, nothing being decided or
// played with a buddy, and nobody touching it for a minute. Then the app restarts on the new version.
extern "C" bool hostAutoUpdate() { return autoUpdate; }
extern "C" bool hostHolidays() { return holidaysOn; }
extern "C" void hostSetHolidays(bool on) { holidaysSet(on); }
extern "C" void hostSetAutoUpdate(bool on) { autoUpdateSet(on); }
extern "C" bool hostQuietForUpdate() {
  return onMainScreen() && !choiceKind && !confirmUntil && !pet.ceremony && bsState == BS_IDLE &&
         millis() - lastInteract > 60000UL;
}
#endif

// ---------- render ----------

bool gNight = false;  // real night (by time) or sleeping: set by render()
bool gV2Dark = false;  // V2: the home's zone is dark at every hour (the Cave, the Mansion): light text over it
uint16_t inkColor() {
  return gNight || gV2Dark ? UI_INK_NIGHT : UI_INK;
}

// ---------- background scene: type biome + real RTC time ----------

#define C565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define HORIZON 232  // line where the sky meets the ground

uint16_t lerp565(uint16_t a, uint16_t b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar + (br - ar) * i / n) << 11)) |
                    (((ag + (bg - ag) * i / n) << 5)) | (ab + (bb - ab) * i / n));
}

// hour of day 0-23 (from the real time cached every 30s; 13 if there is no clock)
int sceneHour() {
  uint32_t e = pet.lastSeenEpoch;
  return e ? (int)((e / 3600) % 24) : 13;
}

// ground of each biome by day (at night it blends toward the night blue)
static const uint16_t BIOME_SOIL[6] = {
  C565(0x7e, 0xc0, 0x7f),  // 0 meadow
  C565(0xdc, 0xca, 0x94),  // 1 beach (sand)
  C565(0x4f, 0x8a, 0x55),  // 2 forest
  C565(0x8a, 0x55, 0x44),  // 3 volcano
  C565(0xa8, 0x90, 0x6a),  // 4 mountain
  C565(0xe6, 0xee, 0xf5),  // 5 snow
};

void drawClouds(uint32_t now, uint16_t col) {
  for (int k = 0; k < 2; k++) {
    int cx = (int)((now / 50 + k * 250) % 560) - 40;
    int cy = 70 + k * 34;
    gFillCircle(cx, cy, 16, col);
    gFillCircle(cx + 18, cy + 3, 13, col);
    gFillCircle(cx - 15, cy + 4, 12, col);
  }
}

void drawScene(uint8_t biome, uint32_t now, bool night) {
  int h = sceneHour();
  uint16_t top, bot;
  if (night)            { top = C565(0x0c, 0x12, 0x24); bot = C565(0x1e, 0x26, 0x46); }
  else if (h < 8)       { top = C565(0xd1, 0x6a, 0x86); bot = C565(0xf3, 0xb8, 0x7c); }  // dawn
  else if (h < 18)      { top = C565(0x8f, 0xc8, 0xea); bot = C565(0xdc, 0xee, 0xe6); }  // day
  else                  { top = C565(0xc7, 0x5a, 0x4a); bot = C565(0xf0, 0xae, 0x64); }  // dusk

  // sky in bands
  for (int y = 0; y < HORIZON; y += 8)
    gRect(0, y, 466, 8, lerp565(top, bot, y, HORIZON));

  // sun or moon
  if (night) {
    // below the name and level, so it doesn't cover them
    gFillCircle(360, 134, 24, C565(0xe8, 0xee, 0xf5));
    gFillCircle(370, 128, 22, lerp565(top, bot, 134, HORIZON));  // crescent
    for (auto &st : STARS) gRect(st[0], st[1], 4, 4, UI_WHITE);
  } else if (h < 18) {
    gFillCircle(360, 138, 26, h < 8 ? C565(0xff, 0xd9, 0x8a) : C565(0xff, 0xe7, 0x9f));
    drawClouds(now, C565(0xff, 0xff, 0xff));
  } else {
    gFillCircle(233, HORIZON - 6, 34, C565(0xff, 0xf1, 0xc8));  // setting sun
  }

  // beach sea: a strip of water over the sand
  uint16_t soil = BIOME_SOIL[biome < 6 ? biome : 0];
  if (night) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), 9, 16);
  if (biome == 1) {
    uint16_t sea = night ? C565(0x1c, 0x34, 0x52) : C565(0x4f, 0x96, 0xc4);
    gRect(0, HORIZON - 26, 466, 26, sea);
    for (int i = 0; i < 3; i++) {
      int wy = HORIZON - 22 + i * 7;
      uint16_t fc = night ? C565(0x3a, 0x58, 0x78) : C565(0xbf, 0xe6, 0xf5);
      gRect(60 + ((now / 60 + i * 30) % 60), wy, 26, 2, fc);
      gRect(300 - ((now / 60 + i * 20) % 60), wy, 26, 2, fc);
    }
  }

  // ground
  gRect(0, HORIZON, 466, 466 - HORIZON, soil);
  uint16_t hill = lerp565(soil, night ? C565(0x0c, 0x12, 0x24) : C565(0xff, 0xff, 0xff), 3, 16);
  gFillRR(-60, HORIZON - 14, 586, 60, 30, hill);

  // biome details
  uint16_t dk = lerp565(soil, C565(0x10, 0x18, 0x20), night ? 11 : 7, 16);
  if (biome == 2) {  // forest: conifers in silhouette
    for (int tx : { 60, 150, 360, 416 }) {
      gTri(tx, HORIZON - 46, tx - 16, HORIZON, tx + 16, HORIZON, dk);
      gTri(tx, HORIZON - 60, tx - 12, HORIZON - 28, tx + 12, HORIZON - 28, dk);
    }
  } else if (biome == 3) {  // volcano: rocks and embers
    gTri(70, HORIZON, 40, HORIZON + 30, 100, HORIZON + 30, dk);
    gTri(400, HORIZON + 4, 372, HORIZON + 30, 430, HORIZON + 30, dk);
    if (!night)
      for (int e = 0; e < 4; e++)
        gRect(120 + e * 70, HORIZON + 8 + (e % 2) * 6, 4, 4, C565(0xff, 0x9b, 0x3a));
  } else if (biome == 4) {  // mountain: peaks in the background
    gTri(140, HORIZON - 50, 60, HORIZON, 220, HORIZON, dk);
    gTri(330, HORIZON - 38, 250, HORIZON, 410, HORIZON, dk);
  } else if (biome == 5 && !night) {  // snow: flakes falling
    for (int f = 0; f < 10; f++) {
      int fx = (f * 53 + now / 40) % 466;
      int fy = (f * 90 + now / 18) % HORIZON;
      gRect(fx, fy, 3, 3, UI_WHITE);
    }
  } else if (biome == 0) {  // meadow: tufts of grass
    for (int gx : { 80, 175, 300, 395 })
      for (int b = -1; b <= 1; b++)
        gRect(gx + b * 5, HORIZON + 6, 2, 8 + (b == 0 ? 4 : 0), dk);
  }
}

// first game: choose a starter among Bulbasaur / Charmander / Squirtle
void renderStarterSelect() {
  v2StarterScreen();  // V2: the four starters walk toward you through the Field (starter_v2.h)
  gfx->flush();
  return;
}

// ---------- text: size and cursor (CJK-font ready) ----------
// The classic font anchors the cursor at the TOP CORNER of the text, and the 74
// Y coordinates in the code are written that way. U8g2 fonts anchor it at the
// BASELINE (drawChar does curY = y - baseline*size), so when switching
// font all the text would shift up. setCur() compensates for that difference in one
// place, so that Y keeps meaning "top" with any font.
//
// setSize() exists only because the library has textsize_x protected and setCur()
// needs to know the active scale to multiply the ascent.
//
// With the classic font gFontAscent is 0, so setCur(x,y) is exactly
// setCur(x,y): this doesn't move a pixel in the six current languages.
uint8_t gTextSize = 1;
int gFontAscent = 0;  // px from the top edge to the baseline, 0 = classic font

// --- CJK font tuning (the two values go together) ---
// The classic font is 8 px tall at scale 1. If the CJK one is taller, the scale has to
// be divided so the sizes match... but dividing THINS the
// stroke: at scale 1 unifont draws 1 px lines while Latin at scale
// 2 draws them at 2, and Japanese looks faint even though it is the same size.
//
// So a small base font that is also BOLD (_b_) is desirable, allowing the
// SAME scale as Latin: that way the thickness matches and no division is needed.
//
// A truly bold font (b10_b) was tried and does NOT work at this size: the
// strokes merge and the kana lose detail, unreadable even for a native
// reader. We go back to unifont, which is the most legible, and the thin stroke is
// compensated in printT() by repainting shifted 1 px (pseudo-bold).
// japanese3 and not japanese1: subsets 1 and 2 have kana and kanji but
// NO CJK punctuation, and Arduino_GFX draws nothing when the
// glyph is missing (nor does it advance the cursor), so the 25 ！ and ？ marks in the
// strings vanished. It is the same unifont family: identical metrics header and
// a strict superset, checked glyph by glyph over the 226 codepoints
// the firmware uses. It costs 102 KB more flash and doesn't move a pixel.
// Korean needs a font with hangul, and CJK_FONT was a single #define.
// Instead of assuming one subset serves both scripts, the
// font is chosen per language. korean2 and not korean1: the Korean here uses 296
// distinct syllables and all of them are in KS X 1001, the 2350-set that is the
// size measured for korean2; korean1 has 478. The check looks at
// membership in KS X 1001, it doesn't walk the font table, so it relies
// on korean2's set being that one; ASCII is assumed present.
// Not checked on the board: whether CJK_SIZE_DIV 2 suits korean2 the same as the
// Japanese one. The ascent is measured at runtime in applyLangFont().
#define CJK_FONT_JA u8g2_font_unifont_t_japanese3
#define CJK_FONT_KO u8g2_font_unifont_t_korean2
#define CJK_SIZE_DIV 2

void setSize(uint8_t n) {
  // gTextSize stores the scale ACTUALLY applied, not the requested one: setCur()
  // multiplies the ascent by it and it has to match what is drawn.
  gTextSize = gCjkFont ? (n >= CJK_SIZE_DIV ? n / CJK_SIZE_DIV : 1) : n;
  gfx->setTextSize(gTextSize);
}

void setCur(int x, int y) {
  gfx->setCursor(SNAP2(x), SNAP2(y) + gFontAscent * gTextSize);  // on even pixels: sharp on the Knomi
}

// Sets the active language's font. It is the ONLY place that touches it: the rest of the
// code draws the same for all languages thanks to textW()/setCur().
//
// The ascent is measured instead of hard-coded: getTextBounds() returns y1 as the
// offset of the top edge relative to the cursor, negative with U8g2
// fonts (which anchor at the baseline). That way setCur() can keep treating Y
// as "top" whatever the font, with no per-font magic constants.
void applyLangFont() {
  gCjkFont = LANG_IS_CJK(gLang);
  if (!gCjkFont) {
    gfx->setFont();            // classic 5x7, CP437: Y is already the top edge
    gfx->setUTF8Print(false);
    gFontAscent = 0;
    return;
  }
  gfx->setFont((gLang == LANG_KO) ? CJK_FONT_KO : CJK_FONT_JA);
  gfx->setUTF8Print(true);     // CJK strings are multibyte UTF-8
  int16_t x1, y1;
  uint16_t w, h;
  uint8_t before = gTextSize;
  gfx->setTextSize(1);
  gfx->getTextBounds("A", 0, 0, &x1, &y1, &w, &h);
  gFontAscent = -y1;           // y1 negative: go up from the baseline
  gfx->setTextSize(before);
}

// ---------- text measurement (CJK-font ready) ----------
// The classic Arduino_GFX font advances 6 px per character at size 1, and the UI
// centered with a bare strlen(s)*6*n. That only works for one byte per character and
// fixed width: with a U8g2 font for Japanese/Korean/Chinese, strlen() neither counts
// characters (UTF-8 is multibyte) nor do they all have the same width. Centralizing it here is
// what will allow adding those languages without touching every draw point.
//
// For the classic font it returns EXACTLY the same count as before,
// so this change doesn't move a pixel in the six current languages.
uint16_t textW(const char *s, uint8_t size) {
  if (!gCjkFont) return (uint16_t)strlen(s) * 6 * size;
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  return w;
}

// cursor x to leave the text centered on CX
int centerX(const char *s, uint8_t size) { return CX - textW(s, size) / 2; }

// Prints respecting the active font. With CJK it repaints the text shifted by
// 1 px: unifont at reduced scale leaves 1 px strokes and looks faint, and a
// truly bold font at this size merges the strokes and ruins the kana.
// Repainting thickens the stroke without distorting the glyph. Tested on the board by
// usakomint, who compared both options in Japanese.
// The nickname keyboard is alphabet only (left that way on purpose), so
// there is never any CJK here and nothing needs thickening.
void printT(char c) { gfx->print(c); }

void printT(const char *s) {
  if (gCjkFont) {
    int16_t x = gfx->getCursorX(), y = gfx->getCursorY();
    gfx->print(s);
    gfx->setCursor(x + 1, y);
  }
  gfx->print(s);
}

// Screens that only change on a touch (or with data that changes very rarely):
// while their "key" doesn't change they are neither repainted nor flushed over QSPI.
static uint32_t v2CloudKey();  // (cloud_v2.h)
static bool staticScreen() {
  if (v2CloudScreenUp()) return true;  // the save code's screens: a question, a message
  if (kbOpen && v2CodeKbUp()) return true;  // ...and its keyboard (over the starters too)
  if (pet.awaitingStarter()) return false;  // V2: the starters walk
  if (pet.awaitingEggPick() || buddyMenuOpen || partyOpen || playMenuOpen || tradeOpen || sdOpen || vbOpen || galleryOpen || gameOpen || battleOpen || quizOpen || zoneScreen || runOpen || surfOpen || dungeonOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen) return false;  // the gallery manages its own repainting
  // V2: the Games menu, drawn again only when what it shows changes (Fedor, 2026-11-25: "speed up the time between
  // hitting play and the game starting. Especially on the knomi"): drawn every frame there, ~200 ms each, a tap on it
  // waited up to that long to be read. Its power light's flicker is put back on its own (render(): v2GbLightOnly())
  if (gamesMenuOpen) return true;
  if (clockOpen && clockPage == V2_ABOUT_PAGE) return false;  // V2: About's coin spins and gleams
  if (kbOpen || clockOpen) return true;
  if (cardOpen && !cardAch && cardPage >= 4) return false;  // V2: an item's page: the item hovers (Fedor)
  if (cardOpen && cardAch && achDetail < 0 && achGroup < 0 && (pet.medals | pet.trainerMedals)) return false;  // V2: the trophy room's gleam
  return cardOpen && (cardAch || cardPage != 0);  // the card's page 0 has the animated portrait
}
static uint32_t mixKey(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t screenKey() {
  uint32_t h = 2166136261u;
  h = mixKey(h, pet.awaitingStarter() ? 1 : kbOpen ? 2 : clockOpen ? 3 : 4 + cardPage + (cardAch ? 16 : 0));
  h = mixKey(h, cardAch ? achDetail + 1 : 0);
  h = mixKey(h, cardAch ? achGroup + 1 : 0);  // V2: the trophy room's shelves
  h = mixKey(h, sdEpoch);
  h = mixKey(h, partyBoostOn());  // the stats page shows the boost
  h = mixKey(h, (uint32_t)(v2KbZoomX + 1));  // V2: a keyboard zoomed in or out
  h = mixKey(h, v2CloudKey());  // the save code: its page, its screens
  h = mixKey(h, v2CloudScreenUp());
  if (gamesMenuOpen) {
    h = mixKey(h, v2GamesScreenKey());  // V2: its page, the board, the tag... (leaderboard_v2.h)
  } else if (kbOpen) {
    h = mixKey(h, v2KbScreenKey());  // V2: its layer, and the gamer tag's (menus_v2.h)
    h = mixKey(h, nameLen);
    for (int i = 0; i < nameLen; i++) h = mixKey(h, (uint8_t)nameBuf[i]);
  } else if (clockOpen) {
    h = mixKey(h, clockH * 60 + clockM);
    h = mixKey(h, clockPage);
    h = mixKey(h, holidaysOn);  // V2: the Holidays switch
#if HAS_MUSIC
    h = mixKey(h, soundOpen * 1024 + audioEnabled() * 512 + musicEnabled() * 256 + soundVolume() * 16 + musicVolume());
#endif
    h = mixKey(h, clockLocked() ? rtcEpoch() / 60 : 0);  // a shown clock moves on by the minute
    h = mixKey(h, tzPickOpen * 256 + tzPickIdx + clockTzUi * 65536);
    h = mixKey(h, wifiSetupState());
    h = mixKey(h, wifiListPage);
    h = mixKey(h, wifiKbLayer);
    h = mixKey(h, (uint32_t)(wifiKbHover + 1));
    h = mixKey(h, wifiSetupNetCount());
    for (const char *p = wifiSetupPass(); *p; p++) h = mixKey(h, (uint8_t)*p);
#ifdef BOARD_KNOMI_V2
    h = mixKey(h, clockWifiStatus());
    h = mixKey(h, otaState() * 2 + otaChecking + autoUpdate * 64);
    h = mixKey(h, clockWifiSsid()[0]);
#endif
    h = mixKey(h, audioEnabled());
#if HAS_MUSIC
    h = mixKey(h, musicEnabled());  // V2: the settings page's Music row, and both rows' levels
    h = mixKey(h, soundVolume() * 4 + musicVolume());
#endif
    h = mixKey(h, gLang);
  } else if (cardOpen) {
    for (uint32_t v : { (uint32_t)pet.speciesId, (uint32_t)pet.shiny, (uint32_t)pet.ageMinutes, (uint32_t)pet.streak,
                        (uint32_t)pet.bestStreak, (uint32_t)pet.bond, (uint32_t)pet.medals, (uint32_t)pet.weight,
                        (uint32_t)pet.trAtk, (uint32_t)pet.trDef, (uint32_t)pet.trSpe, (uint32_t)pet.geneAtk,
                        (uint32_t)pet.geneDef, (uint32_t)pet.geneSpe, (uint32_t)pet.careMistakes,
                        (uint32_t)pet.fullness, (uint32_t)pet.joy, (uint32_t)pet.energy, (uint32_t)pet.hygiene,
                        (uint32_t)pet.berryKnown, (uint32_t)pet.battleWins, (uint32_t)pet.trainerMedals, (uint32_t)gLang })
      h = mixKey(h, v);
    for (uint32_t v : { (uint32_t)pet.masterBar, (uint32_t)pet.masterBalls, (uint32_t)pet.ultraBar, (uint32_t)pet.ultraBalls,
                        (uint32_t)pet.repelHeld, (uint32_t)pet.repelPlaySec,
                        (uint32_t)pet.repelMinutesLeft() })  // V2: the Items page
      h = mixKey(h, v);
    for (const char *c = pet.nick; *c; c++) h = mixKey(h, (uint8_t)*c);
  }
  return h;
}
bool screenKeyValid = false;  // (the host renderer invalidates it between scenes)
uint32_t lastScreenKey = 0;

#include "src/scene_v2.h"  // V2's home: header, bars, band, icons (uses the helpers above)

#if defined(BOARD_WS21) || defined(BOARD_HOST)
// Every screen paints all of itself each time it's drawn, so on the XL it draws straight into the frame to be shown
// (ws21_hal.h): no copy. Not the Games menu: it's kept as it was and only its power light drawn again over it
// (v2GbLightOnly()), and drawn straight, the next frame holds a picture from three frames back, not the menu (2.2.19
// to 2.2.22, the home screen or a game's SCORE panel came and went over it with each flicker: Fedor's videos,
// 2026-11-27). It's drawn on the canvas, which keeps it. (On the computers it changes nothing, except in the host test,
// whose XL frames check that every screen drawn straight paints all of itself: host_hal.h hostXl())
static void ws21DirectForScreen() { gfx->setDirect(gWs21DirectOk && !gamesMenuOpen); }
#endif

// Draws a frame and returns true if it flushed it to the panel.
bool render() {
#ifdef KNOMI_RIM
  gKnomiLiftOn = false;  // V2: nothing over the Knomi's rim until this frame's need bars mark their labels (knomi_rim.h)
#endif
  if (v2Sliding()) {  // V2: a page sliding: its frames are made from the two pages, nothing drawn (slide_v2.h)
#if defined(BOARD_WS21) || defined(BOARD_HOST)
    ws21DirectForScreen();
#endif
    gfx->flush();
    return true;
  }
  if (v2StartupSplash()) {  // V2: the start-up, the whole screen until its circle opens (startup_v2.h)
#if defined(BOARD_WS21) || defined(BOARD_HOST)
    ws21DirectForScreen();
#endif
    v2StartupDraw();
    gfx->flush();
    return true;
  }
  if (v2StartupOn()) screenKeyValid = false;  // ...then the circle opening: the screen under it drawn every frame
  if (!galleryOpen && zoneScreen != ZS_ZONE && !pet.awaitingEggPick()) dexGridUnload();  // off the grids: their shinies go
  cardStillDrop();  // (a game's card kept, the game gone)
  if (staticScreen()) {
    uint32_t k = screenKey();
    if (screenKeyValid && k == lastScreenKey) {
      // V2: the Games menu as it was, its power light flickering on. Not while a finger's preview is up: drawn over
      // every flush, over a menu that isn't drawn again, it left a trail of itself (the preview moves with the finger)
      if (gamesMenuOpen && !pressOn && v2GbLightDue()
#if defined(BOARD_WS21) || defined(BOARD_HOST)
          && !gfx->isDirect()  // (the menu is on the canvas, ws21DirectForScreen(); drawn straight, it isn't there)
#endif
      ) {
        v2GbLightOnly();
        gfx->flush();
        return true;
      }
      return false;
    }
    lastScreenKey = k;
    screenKeyValid = true;
  } else {
    screenKeyValid = false;
  }
#if defined(BOARD_WS21) || defined(BOARD_HOST)
  ws21DirectForScreen();
#endif
  if (v2CloudScreenUp()) {  // the save code's screens: over everything, the starters too (cloud_v2.h)
    v2CloudScreen();
    gfx->flush();
    return true;
  }
  if (kbOpen && v2CodeKbUp()) {  // ...and its keyboard
    renderKeyboard();
    return true;
  }
  if (kbOpen && gTagKbOverGame) {  // V2: the gamer tag's keyboard over a game's card
    renderKeyboard();
    return true;
  }
  if (lvMomentOn()) {  // V2, the Lv 100 Club: caught into a Poke Ball, the new one out of one (before the pick a SEND opens)
    lvMomentRender();
    gfx->flush();
    return true;
  }
  if (pet.awaitingStarter()) {  // first game: choose starter (top priority)
    renderStarterSelect();
    return true;
  }
  if (pet.awaitingEggPick()) {
    renderEggPick();
    return true;
  }
  if (buddyMenuOpen && buddyPage == 0) {  // V2: Battle/Trade/Play is a panel over the home, drawn at its end
    renderBuddyMenu();
    return true;
  }
  if (partyOpen) {
    renderParty();
    return true;
  }
  if (playMenuOpen) {
    renderPlayMenu();
    return true;
  }
  if (sdOpen) {
    renderShowdown();
    return true;
  }
  if (vbOpen) {
    renderVolley();
    return true;
  }
  if (tradeOpen) {
    renderTrade();
    return true;
  }
  if (galleryOpen) {
    renderGallery();
    return true;
  }
  if (gameOpen) {
    renderGame();
    return true;
  }
  if (dungeonOpen) {
    renderDungeon();
    return true;
  }
  if (runOpen) {
    renderRun();
    return true;
  }
  if (surfOpen) {
    renderSurf();
    return true;
  }
  if (fishOpen) {
    renderFish();
    return true;
  }
  if (pinOpen) {
    renderPinball();
    return true;
  }
  if (bmOpen) {
    renderMatch();
    return true;
  }
  if (psOpen) {
    renderSnap();
    return true;
  }
  if (rdOpen) {
    renderRush();
    return true;
  }
  if (battleOpen) {
    renderBattle();
    return true;
  }
  if (quizOpen) {
    renderQuiz();
    return true;
  }
  if (gamesMenuOpen) {
    renderGamesMenu();
    return true;
  }
  if (zoneScreen) {
    renderZones();
    return true;
  }
  if (kbOpen) {
    renderKeyboard();
    return true;
  }
  if (clockOpen) {
    renderClock();
    return true;
  }
  if (cardOpen) {
    renderCard();
    return true;
  }
  int h = sceneHour();
  gNight = pet.sleeping || h < 6 || h >= 20;
  // drawScene covers the full 466x466: no prior fillScreen(BLACK) so
  // an overlapping DMA flush never captures half-black (anti-flicker)
  {  // V2: the pixel scene of the Pokemon's Travel zone; while it walks the world slides by (walk_v2.h)
    uint8_t zone = v2HomeZone();
    gV2Dark = zone == Z_CAVE || zone == Z_MANSION;
    v2WalkUpdate();
    uint8_t tod = pet.ceremony && pet.ceremony != CER_RUNAWAY ? 1 : v2HomeTod();  // a goodbye at sunset (r11-farewell.png)
    if (zone == Z_MEADOW || !v2DrawWalkScene(zone, tod)) v2DrawScene(zone, tod);
  }

  if (pet.ceremony) {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    const char *msg = (pet.ceremony == CER_FAREWELL) ? T(S_FAREWELL)
                      : (pet.ceremony == CER_RUNAWAY) ? T(S_RUNAWAY)
                                                      : T(S_GOODBYE);
    {  // V2: its name and level over the scene; the panel says goodbye (v2Departure())
      char lv[12];
      snprintf(lv, sizeof(lv), T(S_LVL_FMT), pet.level());
      drawHeader(pet.nick[0] ? pet.nick : dexName(pet.speciesId), UI_WHITE, "", lv);  // (white: a red name vanishes in the sunset)
      (void)msg;
      (void)d;
    }
    drawCeremony();
    gfx->flush();
    return true;
  }

  if (pet.isEgg()) {  // (never shown: a pick screen comes first, and an older save's waiting one arrives at once)
    drawHeader("", inkColor(), "", nullptr);
    char reg[24];
    snprintf(reg, sizeof(reg), T(S_POKEDEX_FMT), pet.registeredCount());
    gRect(0, HOME_PANEL_Y, 466, 466 - HOME_PANEL_Y, gNight ? UI_BG_NIGHT : UI_BG_DAY);
    gfx->setTextColor(inkColor());
    setSize(2);
    setCur(centerX(reg, 2), HOME_PANEL_Y + 36);
    printT(reg);
  } else {
    // V2: while it evolves it's still the old form by name and colour (evoPmd, the form it was), until it has
    // (Fedor: "during the evolution it said Venusaur is evolving")
    int16_t shown = v2ShownSpecies();
    const DexEntry &d = DEX_TBL[shown];
    char name[28];
    char lv[12];
    const char *base = pet.nick[0] ? pet.nick : dexName(shown);
    snprintf(name, sizeof(name), "%s%s", pet.shiny ? "*" : "", base);
    snprintf(lv, sizeof(lv), T(S_LVL_FMT), pet.level());
    // V2: the scene runs to the rim; the bars ride on it and the icons sit on their band. The radial menu's ring
    // is see-through (Fedor), so while it's open what it would show through stays out: the header, the band, the
    // icons and the pill (radial_v2.h)
    if (!v2RadialOpen && partyPillShown()) v2PartyBadge();  // the Party Boost, behind yours and the others (menus_v2.h)
    const bool holiday = v2Holiday();  // the holidays (holiday_v2.h): a hat on each of them, the snow in front of them
    v2HatOn = holiday;
    v2HatBudget = 2;
    drawPet();
    v2HatOn = false;
    if (holiday && v2HolidayForce != 2) {
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
      uint32_t t0 = micros();
      v2SnowDraw(millis());
      gProfSnowUs += micros() - t0;
#else
      v2SnowDraw(millis());
#endif
    }
    // (the header over the Pokemon, which stands higher now: a tall one never covers its words)
    // (V2, the Lv 100 Club: under the message at 3 days old, the scene and it alone, as under a game's how-to card)
    const bool bare = v2RadialOpen || lvCardUp();
    if (!bare) drawHeader(name, gNight || gV2Dark ? v2LightAccent(d.accent) : d.accent, statusMsg(), lv);
    drawBath();
    drawPoops();
    if (!lvCardUp()) v2DrawBars();
    if (!bare) {
      v2DrawBand();
      v2DrawIcons();
      drawBuddyTop();  // under the dialogs, and dimmed with the rest behind a medal or the evolve button
      v2SleepClockDraw();  // asleep: the clock, big, between it and the icons (scene_v2.h)
    }
    if (homeModal()) dimFrame();  // what's behind a medal, the evolve button or the goodbye
    // V2: a medal's banner is drawn last, in front of everything (at the end of the frame)
    if (pet.wantEvolveButton()) drawEvolveButton();        // red CTA: evolve
    else if (pet.canRunawayNow()) drawRunawayButton();     // grim CTA: runaway (neglect)
  }

  // food picker
  if (feedMenuUntil) {
    // V2: open till it's closed (Fedor: "If I opened the backpack, I want it to stay opened"): by a tap off it or on
    // the bag, the Repel, or your Pokemon falling asleep. Kept open only while it's drawn: back from a screen over it
    // after 6 s, it's closed
    if (pet.sleeping) feedMenuUntil = 0;
    else if (timeLeft(feedMenuUntil)) feedMenuUntil = millis() + 6000;
    if (!timeLeft(feedMenuUntil)) {
      feedMenuUntil = 0;
    } else {
      // once the day's candies are used up, the menu stays at the three berries
      int count = pet.canHaveCandy() ? 4 : 3;
      v2DrawFoodPicker(count);  // a text-box bubble out of the bag (its seats: scene_v2.h)
    }
  }

  v2FoodDropDraw();  // V2: a food from the bag dropping onto it (repel_v2.h)
  if (v2RadialOpen) v2RadialDraw();  // V2: the radial menu, over everything on the home (radial_v2.h)

  // "release?" dialog (long press on the pet)
  if (confirmUntil) {
    // V2: it waits for an answer (Fedor: "pretty much nothing in the game closes or changes by itself"; 10 s): kept
    // open while it's drawn, as the backpack is
    if (timeLeft(confirmUntil)) confirmUntil = millis() + 10000;
    if (!timeLeft(confirmUntil) || (!pet.canSend() && !pet.canEvolveNow())) {
      confirmUntil = 0;
    } else {
      lvSendDialog();  // V2, the Lv 100 Club: "Send CHARMANDER to your Pokedex?", the first 3 days (champions_v2.h)
      if (pet.canEvolveNow()) v2HoldEvolve();  // V2: and, while it can, EVOLVE in a box of its own above (Fedor)
    }
  }

  if (pet.isEgg()) drawBuddyTop();  // (with a Pokemon it's drawn before the dimming, above)

  // decision dialog (evolve/keep, say goodbye/stay together)
  if (choiceKind) {
    // V2: evolve, goodbye, run away and ERASE EVERYTHING wait for an answer (12 s) while they're up; a buddy's
    // invitation still goes when they stop waiting
    if (choiceKind != 5 && timeLeft(choiceUntil)) choiceUntil = millis() + 12000;
    if (!timeLeft(choiceUntil)) choiceKind = 0;
    else drawChoiceDialog();
  } else if (FAR_HINT_ON) {  // after "stay together": the way back to the goodbye (V2: after "keep form", to evolving)
    setSize(2);
    int w1 = textW(T(FAR_HINT1), 2), w2 = textW(T(S_FAREWELL_HINT2), 2);
    int w = (w1 > w2 ? w1 : w2) + 40;  // as wide as the longer line
    if (w > 404) w = 404;
    gFillRR(CX - w / 2, 196, w, 84, 16, UI_WHITE);
    gDrawRR(CX - w / 2, 196, w, 84, 16, UI_INK);
    gfx->setTextColor(UI_INK);
    setCur(centerX(T(FAR_HINT1), 2), 218);
    printT(T(FAR_HINT1));
    setCur(centerX(T(S_FAREWELL_HINT2), 2), 246);
    printT(T(S_FAREWELL_HINT2));
  }

  // V2: a medal's banner, in front of everything on the screen. A dialog asking something answers taps
  // before the banner does (onTap): over it, the banner would hide the question while a tap pressed the
  // button beneath, so while one is open the banner waits, whole (as found for 1.52's fix)
  if (pet.evolving()) {  // the evolution, over everything
    char en[28];
    char el[12];
    snprintf(en, sizeof(en), "%s%s", pet.shiny ? "*" : "", pet.nick[0] ? pet.nick : dexName(v2ShownSpecies()));
    snprintf(el, sizeof(el), T(S_LVL_FMT), pet.level());
    v2EvolveFX(evoPmd, pet.evolveT(), en, el);
  }
  if (!pet.isEgg() && !choiceKind && !confirmUntil && !buddyMenuOpen && !lvCardUp() && !lvEvoWarnUp())
    drawCelebration();  // (under the buddy's panel it waits)
  // V2, the Lv 100 Club (champions_v2.h): the message at 3 days old, once nothing else is up, and the warning before
  // evolving into a form that waits, over everything
  if (!pet.isEgg()) {
    lvCardCheck(!choiceKind && !confirmUntil && !buddyMenuOpen && !feedMenuUntil && !v2RadialOpen && !homeModal() &&
                !lvEvoWarnUp() && !v2ArriveT && !(FAR_HINT_ON));
    lvCardDraw();
    lvEvoWarnDraw();
  }
  if (buddyMenuOpen) {  // a buddy's Battle/Trade/Play over all of it, dimmed (its stats page is a screen of its own)
    if (bPeers[bCur].on) v2BuddyActions(buddyTradeOk());
    else buddyMenuOpen = false;
  }
  gfx->flush();
  return true;
}

// ---------- minigame: taps with the pokeball ----------

void startGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameOpen = true;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  hitTime = 0;
  gamePetX = 233;
  lastGameStep = millis();
  gameStartT = lastGameStep;
  tiltZero();
  respawnBall();
}

// the falling berry (ballX/ballY) spawns from any point that fits on the round screen
void respawnBall() {
  ballX = 96 + random(275);
  ballY = 96;
  ballVX = 0;
  ballKind = random(3);
  ballSpin = random(2) ? 1 : -1;
  ballSpawnT = millis();
  // faster and faster: quickly up to 40 caught, then slowly and with no limit, until the
  // Pokemon can't get under it in time (about 120-150 for a quick player)
  ballVY = gameScore <= 40 ? 8.0f + gameScore * 0.25f : 18.0f + (gameScore - 40) * 0.15f;
}

// swipe up in any game: out immediately and with no reward (the reward is given when
// the game ends, so closing is enough)
void quitGame() {
  sfxPlay(SFX_TAP);
  introCard = -1;
  if (sdOpen) sdQuit();
  if (vbOpen) vbQuit();
  if (battleOpen) closeBattle();
  if (quizOpen) closeQuiz();
  if (runOpen) closeRun();
  if (surfOpen) {
    if (surfDuel && !surfDuelDoneT) buddyNetSend(buddyMsg(BM_LEAVE));
    if (surfDuel) buddyEndSession();
    closeSurf();
  }
  if (dungeonOpen) closeDungeon();
  if (fishOpen) closeFish();
  if (pinOpen) closePinball();
  if (bmOpen) closeMatch();
  if (psOpen) closeSnap();
  if (rdOpen) closeRush();
  gameOpen = gamesMenuOpen = false;
}

// tilt zero: whatever it reads now is "straight"
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
// the screen follows gravity, except with a finger on it or in a game (Fedor, 2026-11-23: Pic Snap and BerryMatch
// "hold the screen still like the other games"). On the Waveshare 2.1 in quarter turns from its own (WS21_ROT_DEG: 45,
// 135, 225, 315; Fedor: "Can we turn auto rotate back on? But in 90* increments from where it is now?"): upside down
// is drawn straight into the frame and turned by the refill, sideways is turned pixel by pixel
void autoRotateTick(uint32_t now) {
  static uint32_t last = 0;
  static RotFilter filter;
  if (now - last < 100) return;
  last = now;
  if (screenOff || wasPressed || gameOpen || surfOpen || vbOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen ||
      (battleOpen && bPhase >= BP_AIM)) {
    filter.reset();
    return;
  }
  float g[3];
#ifdef BOARD_WS21
  static uint8_t quarter = 0;  // quarter turns from WS21_ROT_DEG
  if (!accel.readBase(g)) return;
  uint8_t rot = quarter;
  if (filter.update(g[0], g[1], now, &rot)) {
    quarter = rot;
    ws21SetRotation(WS21_ROT_DEG + 90 * rot);
    screenReshow();  // some screens only redraw on change: the picture last shown, turned
    screenKeyValid = false;  // ...and drawn whole after (turned sideways from direct drawing, its rim was shaded twice)
    Serial.printf("screen: %d degrees\n", gWs21RotDeg);
  }
#else
  if (!accel.read(g)) return;
  uint8_t rot = gPanelRot;
  if (filter.update(g[0], g[1], now, &rot)) {
    gPanelRot = rot;
    gfx->flush();  // some screens only redraw on change
    Serial.printf("screen: rotation %u\n", rot);
  }
#endif
}
#endif

float tiltRaw() {
#ifdef BOARD_KNOMI_V2
  float g[3];
  if (accel.read(g)) return rotTilt(g, gPanelRot);
#endif
  return 0;
}

void tiltZero() {
#ifndef BOARD_HOST  // with arrow keys, straight is straight even if the key is already pressed at the start
  tiltBase = tiltRaw();
#endif
  tiltSmooth = 0;
}

// -1..1. About 30 degrees reaches the limit. Without an accelerometer, aim with the finger.
// In Berry Drop and PikaSurf a finger (or the mouse) held on the screen leads the Pokemon to it, whatever the tilt.
float playerTilt() {
  tiltBySensor = false;
  if (tiltForced) return tiltOverride;
  float t;
  if ((gameOpen || surfOpen || rdOpen) && wasPressed) t = (tXl - (gameOpen ? gamePetX : surfOpen ? surf.x : rd.meX)) / 60.0f;  // full speed until 60 px away, then easing in
  else
#ifdef BOARD_KNOMI_V2
  if (accel.ready()) {
    t = (tiltRaw() - tiltBase) / 0.5f;
#ifdef BOARD_HOST
    tiltBySensor = hostTiltIsSensor();  // (on a computer, the arrow keys come this way too)
#else
    tiltBySensor = true;
#endif
  } else
#endif
    t = wasPressed ? (tXl - CX) / 150.0f : 0;
  if (t > -0.06f && t < 0.06f) t = 0;  // dead zone: a shaky hand moves nothing
  if (t != 0) v2PlayInputAt = millis();  // V2: steering
  t = t > 1 ? 1 : (t < -1 ? -1 : t);
  tiltSmooth += (t - tiltSmooth) * 0.5f;
  return tiltSmooth;
}

void stepGame() {
  uint32_t now = millis();
  float k = lastGameStep ? (now - lastGameStep) / 85.0f : 1.0f;
  if (k > 3) k = 3;
  lastGameStep = now;

  float tilt = playerTilt();
  gamePetX += tilt * 22.0f * k;  // (22 px every 85 ms at full tilt)
  if (tiltBySensor) gamePetX = tiltSnap(gamePetX, ballX, tilt, k * 0.085f, 22.0f / 0.085f);  // a gentle tilt settles
  if (gamePetX < 90) gamePetX = 90;                                                          // it under the berry
  if (gamePetX > 376) gamePetX = 376;
  gamePetVX = tilt;

  ballY += ballVY * k;
  // into the mouth: also when it went past the mouth in this step, since a fast berry can skip it
  if (ballY >= 330 && fabsf(ballX - gamePetX) < 54) {
    if (gameScore < 255) gameScore++;
    hitX = ballX;
    hitY = ballY;
    hitTime = now;
    sfxPlay(SFX_PLAY);
    respawnBall();
  } else if (ballY > 392) {  // to the ground
    sfxPlay(SFX_DENY);
    if (++gameMisses >= 3) {
      gameNewHi = (gameScore > pet.gameHi);
      pet.playResult(gameScore);  // updates the record and gives happiness
      scoreReport(0);  // V2: the leaderboard
      sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
      gameOverUntil = now + 3500;
      return;
    }
    respawnBall();
  }
}

// ---------- punching bag (trains strength) ----------

// ---------- games menu ----------
// As the zones: a round window onto each game, its own scene with your Pokemon in it, the name under.
#define GAMES_COUNT 10   // battles have their own icon on the home screen
#define GAME_PINBALL 6
#define GAME_MATCH 7
#define GAME_SNAP 8
#define GAME_RUSH 9
#define GAME_ICON_R 50

const char *gameLabel(int row) {
  static const StrId L[GAMES_COUNT] = { S_GAME_TILT, S_GAME_WHO, S_GAME_RUN, S_GAME_DUNGEON, S_GAME_SURF, S_GAME_FISH, S_GAME_PINBALL, S_GAME_MATCH, S_GAME_SNAP, S_GAME_RUSH };
  return T(L[row]);
}

// how to play it, plainly: the ways to move and the point. Two versions where the controls differ: the
// Knomi's (tilting, touch) and the one for computers and the web (the arrow keys too); neither names a device
const char *gameHowTo(int row) {
  static const StrId H[GAMES_COUNT] = { S_HOW_BERRY, S_HOW_WHO, S_HOW_RUN, S_HOW_DN, S_HOW_SURF, S_HOW_FISH, S_HOW_PINBALL, S_HOW_MATCH, S_HOW_SNAP, S_HOW_RUSH };
  static const StrId K[GAMES_COUNT] = { S_HOW_BERRY_KEYS, S_HOW_WHO, S_HOW_RUN, S_HOW_DN_KEYS, S_HOW_SURF_KEYS, S_HOW_FISH_KEYS, S_HOW_PINBALL_KEYS, S_HOW_MATCH_KEYS, S_HOW_SNAP_KEYS, S_HOW_RUSH_KEYS };
  return T(playKeysUi ? K[row] : H[row]);
}

// copies an n x n picture out of the canvas, each pixel the average of the k x k block from (x0, y0)
void grabArt(uint16_t *art, int n, int x0, int y0, int k) {
  const uint16_t *fb = gfx->getFramebuffer();
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) {
      uint32_t r = 0, g = 0, b = 0;
      for (int j = 0; j < k; j++)
        for (int i = 0; i < k; i++) {
          int sx = x0 + x * k + i, sy = y0 + y * k + j;
          sx = sx < 0 ? 0 : sx > 465 ? 465 : sx;
          sy = sy < 0 ? 0 : sy > 465 ? 465 : sy;
          uint16_t c = fb[sy * 466 + sx];
          r += c >> 11;
          g += (c >> 5) & 0x3F;
          b += c & 0x1F;
        }
      int kk = k * k;
      art[y * n + x] = (uint16_t)(((r / kk) << 11) | ((g / kk) << 5) | (b / kk));
    }
}

// paints a moment of each game on the canvas (not shown) and keeps the piece for its window
void gameGlimpsesPaint() {
  v2PaintGameLabels();  // V2: the cartridges' labels, each its game's background at half size with yours at 1x
  return;
}

// a game that has ended goes back to the games menu, where it was chosen; home instead when the main
// screen has something to say first (an evolution to decide, a farewell)
// a game over: back to the Games menu, on the page with that game on it (g: its number, 0 Berry Drop .. 7 BerryMatch;
// Fedor: "it should go back to the same page with games that contains that game. Not just to page 1")
void v2GamesShow(int g);  // (menus_v2.h)
void gameEndToMenu(int g) {
  v2GamesShow(g);
  if (pet.isEgg() || pet.sleeping || pet.ceremony || choiceKind) return;
  openGamesMenu();
  // (V2: the gamer tag isn't asked for here any more, from 2.2.21: once, before the first game chosen, gamesMenuTap())
}

void openGamesMenu() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) { sfxPlay(SFX_DENY); return; }
  gameGlimpsesPaint();
  gamesMenuOpen = true;
  introCard = -1;
  boardAsk(false);  // V2: the leaderboard's pages, fresh
}

// the game under a tap: its window or its name under it, or -1
int gameAt(int16_t x, int16_t y) {
  return v2GameAt(x, y);  // V2: a cartridge on the TV
}

// ---- a game's how-to-play card (introCard): a white disc a little smaller than the screen, so the game
// shows round it, dimmed. It drops in from the top; Ready, GO! sends it up and away, a swipe sends it off
// that way, and the game's clock starts once it has gone.
#define CARD_R 188
#define CARD_DROP_MS 420
#define CARD_AWAY_MS 260
#define CARD_BTN_W 240
#define CARD_BTN_H 52
#define CARD_BTN_DY 76      // the button's top, below the card's centre

// Breaks s into lines no wider than maxW at the spaces, each centred on the screen, lineH apart from
// y. With draw false it only counts them. A word wider than maxW gets a line of its own.
int drawWrappedAt(const char *s, uint8_t size, int maxW, int cx, int y, int lineH, bool draw) {
  setSize(size);
  char line[160], test[160];
  int n = 0;
  line[0] = 0;
  while (*s) {
    while (*s == ' ') s++;
    const char *e = s;
    while (*e && *e != ' ') e++;
    if (e == s) break;
    bool num = true;  // "3 misses": a number keeps to the word after it
    for (const char *q = s; q < e; q++) num = num && *q >= '0' && *q <= '9';
    if (num && *e == ' ') {
      while (*e == ' ') e++;
      while (*e && *e != ' ') e++;
    }
    snprintf(test, sizeof(test), "%s%s%.*s", line, line[0] ? " " : "", (int)(e - s), s);
    if (line[0] && textW(test, size) > maxW) {  // the word starts the next line
      if (draw) { setCur(cx - textW(line, size) / 2, y + n * lineH); printT(line); }
      n++;
      snprintf(line, sizeof(line), "%.*s", (int)(e - s), s);
    } else {
      memcpy(line, test, sizeof(line));
    }
    s = e;
  }
  if (line[0]) {
    if (draw) { setCur(cx - textW(line, size) / 2, y + n * lineH); printT(line); }
    n++;
  }
  return n;
}
int drawWrapped(const char *s, uint8_t size, int maxW, int y, int lineH, bool draw) {
  return drawWrappedAt(s, size, maxW, CX, y, lineH, draw);
}

// a card is up over a game that is open (a card left over from a closed game counts for nothing)
bool introUp() { return introCard >= 0 && (gameOpen || quizOpen || runOpen || surfOpen || dungeonOpen || sdOpen || vbOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen); }

// Play together's games have cards too (after the Games menu's 0..4): the same card on both boards, and
// the game begins once both players have pressed Ready, GO! (buddyGameReady)
#define CARD_VOLLEY GAMES_COUNT
#define CARD_SHOWDOWN (GAMES_COUNT + 1)
#define CARD_DUEL (GAMES_COUNT + 2)
const char *introTitle(int g) {
  if (g == CARD_VOLLEY) return T(S_VOLLEY);
  if (g == CARD_SHOWDOWN) return T(S_SHOWDOWN);
  if (g == CARD_DUEL) return T(S_GAME_SURF);
  return gameLabel(g);
}
const char *introHow(int g) {
  if (g == CARD_VOLLEY) return T(playKeysUi ? S_HOW_VB_KEYS : S_HOW_VB);
  if (g == CARD_SHOWDOWN) return T(S_HOW_SD);
  if (g == CARD_DUEL) return T(playKeysUi ? S_HOW_DUEL_KEYS : S_HOW_DUEL);
  return gameHowTo(g);
}

// ---- both ready: each board says so (BM_READY) once its card has gone, until the other surely has it.
// A buddy on older firmware never says it: its first move counts, or the wait runs out.
bool bReadyMine = false, bReadyTheirs = false;
uint32_t bReadyT0 = 0, bReadySendT = 0, bReadyBothT = 0;
#define BUDDY_READY_WAIT_MS 30000UL
#define BUDDY_READY_SEND_MS 400UL

void buddyReadyStart(int card) {
  bReadyMine = bReadyTheirs = false;
  bReadyT0 = millis();
  bReadySendT = bReadyBothT = 0;
  introOpen(card);
}

bool buddyGameReady() {
  if (!bReadyMine) return false;
  if (!bReadyTheirs && millis() - bReadyT0 < BUDDY_READY_WAIT_MS) return false;
  if (!bReadyBothT) bReadyBothT = millis();
  return true;
}

void buddyReadyTick(uint32_t now) {
  if (bsState != BS_PLAY || !bReadyMine || now - bReadySendT < BUDDY_READY_SEND_MS) return;
  if (bReadyBothT && now - bReadyBothT > 3000) return;  // they have it by now
  bReadySendT = now;
  BuddyMsg m = buddyMsg(BM_READY);
  m.kind = bsKind;
  buddyNetSend(m);
}

// everything drawn so far, at half brightness: what's behind a card or a message
void dimFrame() {
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  for (int i = 0; i < 466 * 466; i++) fb[i] = (fb[i] >> 1) & 0x7BEF;
}

// a game's start timed for the console (drawIntroCard()): its first frame and its card landed, from PLAY
static uint16_t introFrames = 0;
static bool introLandSaid = false;
void introOpen(int g) {
  introCard = g;
  introT = millis();
  introAwayT = 0;
  introFrames = 0;
  introLandSaid = false;
}

// where the card's centre is: dropping in (a little overshoot, so it lands), settled, or flying off
void introCardPos(uint32_t now, int &cx, int &cy) {
  cx = CX;
  cy = CY;
  if (introAwayT) {
    float a = (now - introAwayT) / (float)CARD_AWAY_MS;
    float d = (a > 1 ? 1 : a * a) * 520;  // speeding up as it goes
    cx += (int)(introAwayDx * d);
    cy += (int)(introAwayDy * d);
  } else {
    float p = (now - introT) / (float)CARD_DROP_MS;
    if (p < 1) {
      float q = p - 1, e = 1 + 2.70158f * q * q * q + 1.70158f * q * q;  // ease out, backing off a touch
      cy = (int)(-CARD_R + (CY + CARD_R) * e);
    }
  }
}

// the gamer tag on the card (menus_v2.h v2IntroCard()): a game of the leaderboard's (not Who's That?, nor a buddy game)
static bool introHasTag(int g) { return g >= 0 && g < LB_GAMES && lbHasBoard(g) && pet.gamerTag[0]; }
static const char *introTagOf(int g) { return introHasTag(g) ? pet.gamerTag : nullptr; }
// its band: the panel's width, at its top
static bool introTagHit(int16_t x, int16_t y) {
  return introHasTag(introCard) && x >= CX - 140 && x < CX + 140 && y >= CY + CARD_TAG_Y0 && y < CY + CARD_TAG_Y1;
}

bool introBtnHit(int16_t x, int16_t y) {  // a little roomier than the button
  return x >= CX - CARD_BTN_W / 2 - 12 && x < CX + CARD_BTN_W / 2 + 12 && y >= CY + CARD_BTN_DY - 12 &&
         y < CY + CARD_BTN_DY + CARD_BTN_H + 14;
}
// the tag tapped on a landed card: its keyboard over the game, the game waiting under it; back to the card after
void openTagKeyboard(bool fromGames);
static int32_t psHoldShown = -1;  // (Pic Snap's frames held: renderSnap())
static void introTagOpen() {
  sfxPlay(SFX_TAP);
  openTagKeyboard(false);
  gTagKbOverGame = true;
}
void introTagDone() {
  gTagKbOverGame = false;
  psHoldShown = -1;  // (what's on the screen is the keyboard: the card's frame drawn again)
}

// sends it off: up for the button, along a swipe
void introDismiss(int dx, int dy) {
  if (introCard < 0 || introAwayT) return;
  sfxPlay(SFX_TAP);
  introAwayT = millis() | 1;
  introAwayDx = dx;
  introAwayDy = dy;
}

// the game's own clock starts once the card has gone
void introBegin(int g) {
  uint32_t now = millis();
  if (g == 0) {
    lastGameStep = gameStartT = ballSpawnT = now;
    tiltZero();
  } else if (g == 1) {
    quizT = now;
  } else if (g == 2) {
    runLast = now;
  } else if (g == 4) {
    surfLast = now;
    tiltZero();
  } else if (g == 5) {
    fishLast = now;
    tiltZero();
  } else if (g == GAME_MATCH) {
    bmLast = now;
  } else if (g == GAME_SNAP) {
    psLast = now;
  } else if (g == GAME_RUSH) {
    rdLast = now;
    tiltZero();
  } else if (g >= CARD_VOLLEY) {  // a game with a buddy: say you're ready; it begins when they are too
    bReadyMine = true;
    bReadySendT = 0;
    tiltZero();
  }
}

// true while the card is up: the game waits under it
bool introPaused() {
  if (introCard < 0) return false;
  if (introAwayT && millis() - introAwayT >= CARD_AWAY_MS) {
    int g = introCard;
    introCard = -1;
    introBegin(g);
    return false;
  }
  return true;
}

// a tap or a swipe while the card is up (handleTouch's games branch): the button, or a swipe, sends it off
void introTouch(int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool picked) {
  int dx = x1 - x0, dy = y1 - y0;
  if (abs(dx) >= 40 || abs(dy) >= 40) {
    if (abs(dx) > abs(dy)) introDismiss(dx > 0 ? 1 : -1, 0);
    else introDismiss(0, dy > 0 ? 1 : -1);
  } else if (!introAwayT && introTagHit(x0, y0)) {  // V2: the gamer tag: its keyboard
    int cx, cy;
    introCardPos(millis(), cx, cy);
    if (cx == CX && cy == CY) introTagOpen();
  } else if (picked || introBtnHit(x0, y0)) {
    introDismiss(0, -1);
  }
}

// The card, once it has landed, kept (it cost 56 ms a frame on the XL, in every game: Fedor's go, 2026-11-23): which of
// its pixels are its own (drawn over black and over white, the same on both: rows of runs) and those pixels, worked out
// once; each frame after, the game under it darkened only round them, and they put back. The same picture as drawing
// it each frame (the host test checks every frame it's used). Not on a computer: there the button lifts under the
// mouse (hover_v2.h), and drawing it costs nothing to speak of.
#ifdef BOARD_HOST
bool gCardStillOn = false;  // (the host test turns it on, and its check)
bool gCardStillCheck = false;
uint32_t gCardStillChecked = 0, gCardStillWrong = 0;
uint32_t gCardStillMade = 0;  // (how many times a card was worked out: once a PLAY, cardStillEarly())
#else
static const bool gCardStillOn = true;
#endif
struct CardRun {
  int16_t y, x0, x1;  // the card's own pixels on row y, x0..x1 - 1
};
static struct {
  int g = -1;
  const char *title = nullptr, *how = nullptr;
  char tag[GAMER_TAG_LEN + 1] = "";  // (the gamer tag on it, and whether it's the given one)
  bool given = false;
  CardRun *runs = nullptr;
  int nRuns = 0;
  uint16_t *px = nullptr;  // their colours, run after run
  bool failed = false;     // (a pixel the card blends with what's under it: drawn each frame, as before)
} cardStill;
#define CARD_STILL_Y0 (CY - 176)  // the rows it can reach: its board's top to its panel's bottom
#define CARD_STILL_Y1 (CY + 148)
static void cardStillFree() {
  free(cardStill.runs), free(cardStill.px);
  cardStill.runs = nullptr, cardStill.px = nullptr;
  cardStill.nRuns = 0;
  cardStill.g = -1;
  cardStill.failed = false;
}
// no card up: the kept one goes (render(), each frame). A game closed with its card still up (a ceremony, the BOOT
// button's reset, the console's QUIT) left it in PSRAM until the next game's card, and Pic Snap then found less room
void cardStillDrop() {
  if (introCard < 0 && (cardStill.runs || cardStill.px)) cardStillFree();
}
static bool cardStillMake(int g, const char *title, const char *how);
// Game g's card kept before the game takes its memory (PLAY: the game then opens under it). Made only once it landed,
// it came out of what the game had left, and for Pic Snap that's the room it keeps in one piece for its Pokemon: the
// card's picture sat in the middle of it, so the first Pokemon didn't load until the card had gone. Made here, the card
// lands as kept and isn't made again (only if what's on it changes: a gamer tag picked over it)
void cardStillEarly(int g) {
  if (gCardStillOn && g >= 0) cardStillMake(g, introTitle(g), introHow(g));
}
// Pic Snap's Pokemon didn't load with the kept picture in the way (cardStillEarly() came too soon: a new gamer tag on
// the card): it goes, and the card is drawn each frame from now on, as it was before it was kept. True if there was one
bool cardStillGiveWay() {
  if (!cardStill.runs && !cardStill.px) return false;
  free(cardStill.runs), free(cardStill.px);
  cardStill.runs = nullptr, cardStill.px = nullptr;
  cardStill.nRuns = 0;
  cardStill.failed = true;  // (the same card: not made again)
  Serial.println("start: the card's kept picture let go, for Pic Snap's Pokemon");
  return true;
}
// worked out from the screen as the game left it (put back after): true if it's kept
static bool cardStillMake(int g, const char *title, const char *how) {
#ifdef BOARD_HOST
  gCardStillMade++;
#endif
  cardStillFree();
  cardStill.g = g, cardStill.title = title, cardStill.how = how;
  const char *tag = introTagOf(g);
  snprintf(cardStill.tag, sizeof(cardStill.tag), "%s", tag ? tag : "");
  cardStill.given = pet.tagGiven;
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  const int Y0 = CARD_STILL_Y0 < 0 ? 0 : CARD_STILL_Y0, Y1 = CARD_STILL_Y1 > V2_W ? V2_W : CARD_STILL_Y1;
  const size_t n = (size_t)(Y1 - Y0) * V2_W;
  uint16_t *keep = (uint16_t *)ps_malloc(n * 2), *onBlack = (uint16_t *)ps_malloc(n * 2);
  bool ok = keep && onBlack;
  if (ok) {
    uint16_t *band = fb + (size_t)Y0 * V2_W;
    memcpy(keep, band, n * 2);
    memset(band, 0, n * 2);  // over black
    v2IntroCard(CX, CY, false, title, how, tag, pet.tagGiven);
    memcpy(onBlack, band, n * 2);
    for (size_t i = 0; i < n; i++) band[i] = 0xFFFF;  // over white: its own pixels are the same
    v2IntroCard(CX, CY, false, title, how, tag, pet.tagGiven);
    int runs = 0, pxN = 0;  // counted, then kept
    for (int pass = 0; pass < 2 && ok; pass++) {
      if (pass == 1) {
        cardStill.runs = (CardRun *)ps_malloc((size_t)(runs ? runs : 1) * sizeof(CardRun));
        cardStill.px = (uint16_t *)ps_malloc((size_t)(pxN ? pxN : 1) * 2);
        if (!cardStill.runs || !cardStill.px) { ok = false; break; }
        runs = pxN = 0;
      }
      for (int y = Y0; y < Y1 && ok; y++) {
        const uint16_t *a = onBlack + (size_t)(y - Y0) * V2_W, *b = band + (size_t)(y - Y0) * V2_W;
        for (int x = 0; x < V2_W;) {
          if (a[x] != b[x]) {
            if (a[x] != 0 || b[x] != 0xFFFF) ok = false;  // (blended with what's under it)
            x++;
            continue;
          }
          int x0 = x;
          while (x < V2_W && a[x] == b[x]) x++;
          if (pass == 1) {
            cardStill.runs[runs] = { (int16_t)y, (int16_t)x0, (int16_t)x };
            memcpy(cardStill.px + pxN, a + x0, (size_t)(x - x0) * 2);
          }
          runs++, pxN += x - x0;
        }
      }
    }
    cardStill.nRuns = runs;
    memcpy(band, keep, n * 2);  // the game as it was
  }
  free(keep), free(onBlack);
  if (!ok) {
    cardStillFree();
    cardStill.g = g, cardStill.title = title, cardStill.how = how;
    snprintf(cardStill.tag, sizeof(cardStill.tag), "%s", tag ? tag : "");
    cardStill.given = pet.tagGiven;
    cardStill.failed = true;
  }
  return ok;
}
// the card as kept, over the game: what isn't the card's darkened, the card's put back
static void cardStillDraw() {
  V2Lut L;
  v2LutStart(L);
  v2LutBlend(L, sc565(V2_DIM_TINT), V2_CARD_DIM);
  uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
  int y = 0;  // rows done
  const uint16_t *px = cardStill.px;
  for (int i = 0; i < cardStill.nRuns;) {
    int ry = cardStill.runs[i].y;
    if (ry > y) v2LutRun(fb + (size_t)y * V2_W, (ry - y) * V2_W, L);  // rows without the card
    uint16_t *row = fb + (size_t)ry * V2_W;
    int x = 0;
    for (; i < cardStill.nRuns && cardStill.runs[i].y == ry; i++) {
      const CardRun &r = cardStill.runs[i];
      v2LutRun(row + x, r.x0 - x, L);
      memcpy(row + r.x0, px, (size_t)(r.x1 - r.x0) * 2);
      px += r.x1 - r.x0;
      x = r.x1;
    }
    v2LutRun(row + x, V2_W - x, L);
    y = ry + 1;
  }
  if (y < V2_W) v2LutRun(fb + (size_t)y * V2_W, (V2_W - y) * V2_W, L);
}

// The card dropping in, or landed but not kept yet (the frame that keeps it draws it whole): a game's own slow first
// painting waits until it's kept (Pinball's table), so the card drops in at once and the painting is done behind a card
// that stands still. False on a computer (the card isn't kept there, and nothing takes long)
bool introCardDropping() {
  if (!gCardStillOn || introCard < 0 || introAwayT) return false;
  int cx, cy;
  introCardPos(millis(), cx, cy);
  return cx != CX || cy != CY || cardStill.g != introCard;
}

// drawn over the game, last before its flush: the game at half brightness, then the card
void drawIntroCard() {
  if (introCard < 0 || introAwayT) {  // (gone, or going: what was kept goes)
    if (cardStill.g >= 0) cardStillFree();
    if (introCard < 0) return;
  }
  int g = introCard;
  uint32_t now = millis();
  int cx, cy;
  introCardPos(now, cx, cy);
  const char *title = introTitle(g), *how = introHow(g);
  if (++introFrames == 1) Serial.printf("start: game %d, its first frame %lu ms after PLAY\n", g, (unsigned long)(now - introT));
  if (!introLandSaid && !introAwayT && cx == CX && cy == CY) {
    introLandSaid = true;
    Serial.printf("start: game %d, its card landed %lu ms after PLAY, %u frames\n", g, (unsigned long)(now - introT), introFrames);
  }
  if (gCardStillOn && !introAwayT && cx == CX && cy == CY) {  // landed: kept
    const char *tag = introTagOf(g);
    if (cardStill.g != g || cardStill.title != title || cardStill.how != how || strcmp(cardStill.tag, tag ? tag : "") ||
        cardStill.given != pet.tagGiven)
      cardStillMake(g, title, how);
    if (!cardStill.failed && cardStill.runs) {
#ifdef BOARD_HOST
      if (gCardStillCheck) {  // (the host test: drawn both ways, the same?)
        uint16_t *fb = (uint16_t *)gfx->getFramebuffer();
        size_t n = (size_t)V2_W * V2_W;
        uint16_t *game = (uint16_t *)malloc(n * 2), *kept = (uint16_t *)malloc(n * 2);
        memcpy(game, fb, n * 2);
        cardStillDraw();
        memcpy(kept, fb, n * 2);
        memcpy(fb, game, n * 2);
        v2IntroCard(cx, cy, true, title, how, introTagOf(g), pet.tagGiven);
        gCardStillChecked++;
        if (memcmp(kept, fb, n * 2)) gCardStillWrong++;
        free(game), free(kept);
        return;
      }
#endif
      cardStillDraw();
      return;
    }
  }
  v2IntroCard(cx, cy, !introAwayT || now - introAwayT < CARD_AWAY_MS / 2, title, how, introTagOf(g), pet.tagGiven);  // V2: board, panel, button
}

void gamesMenuTap(int16_t x, int16_t y) {
  if (v2TagChipHit(x, y)) {  // V2: the gamer tag's label: its keyboard, back to the menu after (menus_v2.h)
    sfxPlay(SFX_TAP);
    openTagKeyboard(true);
    return;
  }
  if (int d = v2GamesArrowAt(x, y)) {  // V2: a page arrow turns the page, and the menu stays
    if (v2GamesTurn(d)) sfxPlay(SFX_TAP);
    return;
  }
  int adx = pageArrowDx(V2_PAGE_ARROW_Y);  // where an arrow isn't (the first page's left, the last's right): nothing
  if (pageArrowHit(x, y, CX - adx, V2_PAGE_ARROW_Y) || pageArrowHit(x, y, CX + adx, V2_PAGE_ARROW_Y)) return;
  bool onScreen = x >= V2_GB_X0 && x < V2_GB_X1 && y >= V2_GB_Y0 && y < V2_GB_Y1;
  if (v2GamesPage >= 0) {  // V2: the cartridges
    int c = v2CartIndexAt(x, y);
    if (c >= 0) {  // its game's own page: its leaderboard, TAP TO PLAY (Fedor: "each game has its own page")
      sfxPlay(SFX_TAP);
      v2GamesPage = -1 - c;
      return;
    }
    // a tap on the screen between the cartridges does nothing (four a page leave room round them, where a page
    // arrow may not be): the X, or a tap off the screen, closes it, with the click every X has (Fedor)
    if (onScreen) return;
    sfxPlay(SFX_TAP);
    gamesMenuOpen = false;
    return;
  }
  // V2: a game's page: a tap anywhere on its screen plays it (Fedor: "you should be able to click anywhere on that
  // screen to launch the game. Not just the tiny button at the bottom. Its too hard to press on the knomi"). Its play
  // line acts as it's touched; the rest of the screen on the lift, if the finger didn't move: a swipe there still turns
  // the page (handleTouch())
  int g = v2LbPlayAt(x, y), c = -1 - v2GamesPage;
  if (g < 0 && onScreen && c >= 0 && c < V2_LB_PAGES) g = V2_CART_GAME[c];
  if (g < 0) {
    sfxPlay(SFX_TAP);  // its X, or a tap off the screen: back to the cartridges
    v2GamesToCarts();
    return;
  }
  gamesMenuOpen = false;
  sfxPlay(SFX_TAP);
  cardStillEarly(g);  // (before the game takes its memory)
  if (g == 0) startGame();
  else if (g == 1) startQuiz();
  else if (g == 2) startRun();
  else if (g == 3) startDungeon();
  else if (g == 4) startSurf();
  else if (g == 5) startFish();
  else if (g == 6) startPinball();
  else if (g == 7) startMatch();
  else if (g == 8) startSnap();
  else startRush();
  if (!(gameOpen || quizOpen || runOpen || dungeonOpen || surfOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen)) return;
  introOpen(g);  // it opens under its card
  // V2: the first game chosen, for a player without a gamer tag of their own (none, or the one made up for them), and
  // one who updated without picking one: its keyboard over the card first, once, a name typed or OK keeping the one
  // given; then the card, PLAYING AS it, and its button plays. Its EDIT changes it after, on the card and the Games
  // menu's label (Fedor, 2026-11-27: "Before anyone plays a mini game they chose, only for the first time, the playing
  // as window should come up and ask to make a name first, before playing"; "Now there is no need for windows to
  // come up later"; "If a player has just updated and they HAVENT set a name, this window should come up for them")
  if (!pet.tagAsked && (!pet.gamerTag[0] || pet.tagGiven)) {
    openTagKeyboard(false);  // (pet.askedForTag(): once)
    gTagKbOverGame = true;
  }
}

// the art in a rounded square r from its centre, its corners rad round
void drawTileArt(const uint16_t *art, int cx, int cy, int r, int rad, uint16_t fallback) {
  if (!art) {
    gFillRR(cx - r, cy - r, 2 * r, 2 * r, rad, fallback);
    return;
  }
  for (int ty = 0; ty < 2 * r; ty++) {
    float d = ty < rad ? rad - ty - 0.5f : ty >= 2 * r - rad ? ty - (2 * r - rad) + 0.5f : -1;
    int inset = d < 0 ? 0 : rad - (int)sqrtf(rad * rad - d * d);
    gfx->draw16bitRGBBitmap(cx - r + inset, cy - r + ty, (uint16_t *)art + ty * 2 * r + inset, 2 * r - 2 * inset, 1);
  }
}

// a window onto a game or a zone, as an app tile: the art in a rounded square, framed in white and its
// own colour, with a soft shadow. TILE_FRAME: how far the frame reaches past the art
#define TILE_FRAME 6
#define TILE_RAD 20
void drawTile(const uint16_t *art, int cx, int cy, int r, uint16_t col) {
  int f = r + TILE_FRAME;
  gFillRR(cx - f + 3, cy - f + 5, 2 * f, 2 * f, TILE_RAD + 6, C565(0xdc, 0xd2, 0xc2));
  gFillRR(cx - f, cy - f, 2 * f, 2 * f, TILE_RAD + 6, col);
  gFillRR(cx - f + 3, cy - f + 3, 2 * f - 6, 2 * f - 6, TILE_RAD + 3, UI_WHITE);
  drawTileArt(art, cx, cy, r, TILE_RAD, col);
}

void renderGamesMenu() {
  if (pet.sleeping || pet.ceremony) { gamesMenuOpen = false; return; }  // left alone it stays open
  if (v2GamesPage < 0) v2LbPage();  // V2: a leaderboard page (leaderboard_v2.h)
  else v2GamesTv();  // V2: the Game Boy with its cartridges
  gfx->flush();
  return;
}

// ---------- who's that pokemon ----------
int16_t quizAsked[QUIZ_ROUNDS];  // this game's answers so far: none comes up twice

void quizNextRound() {
  int16_t prev = quizAnswer;  // nor the last one of the game before
  bool again;
  do {
    quizAnswer = 1 + random(151);
    again = quizAnswer == prev;
    for (int i = 0; i < quizRound && i < QUIZ_ROUNDS; i++) again = again || quizAsked[i] == quizAnswer;
  } while (again);
  if (quizRound < QUIZ_ROUNDS) quizAsked[quizRound] = quizAnswer;
  quizChoices(quizAnswer, 1 + random(151), 1 + random(151), random(3), quizOpts);
  quizPmd.load(quizAnswer, false);
  quizTapped = 0;
  quizPhase = QP_ASK;
  quizT = millis();
}

void startQuiz() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  quizRound = 0;
  quizScore = 0;
  quizPts = 0;
  quizGot = 0;
  quizNewHi = false;
  quizAnswer = 0;
  quizNextRound();
  if (!quizPmd.loaded) return;  // without sprites there is no silhouette to show
  quizOpen = true;
}

void closeQuiz() {
  quizOpen = false;
  introCard = -1;
  quizPmd.unload();
}

#define QUIZ_OPT_Y 268
#define QUIZ_OPT_H 44
#define QUIZ_OPT_GAP 6
#define QUIZ_OPT_INSET(i) 26  // V2: all three as narrow as the bottom one (Fedor: "make all three choice buttons be the same width. The narrower one")
#define QUIZ_ASK_MS 10000UL  // V2: 10 s to answer, then it counts as wrong (Fedor), as a Showdown round (SD_ROUND_MS)

void quizTap(int16_t x, int16_t y) {
  if (quizPhase == QP_END) {
    if (millis() - quizT > 800) {
      closeQuiz();
      gameEndToMenu(1);
    }
    return;
  }
  if (quizPhase != QP_ASK) return;
  if (y < QUIZ_OPT_Y) return;
  int i = (y - QUIZ_OPT_Y) / (QUIZ_OPT_H + QUIZ_OPT_GAP);
  if (i > 2) return;
  quizTapped = quizOpts[i];
  bool right = quizTapped == quizAnswer;
  if (right) quizScore++;
  quizGot = quizPoints(right, millis() - quizT, QUIZ_ASK_MS);  // V2: 100 at once down to 0 at the 10 s, 0 if wrong
  quizPts += quizGot;
  sfxPlay(right ? SFX_HEART : SFX_DENY);
  quizPhase = QP_REVEAL;
  quizT = millis();
}

// the console's QUIZRIGHT / QUIZWRONG (testing, pictures): the right name tapped now, or a wrong one
void quizTapTest(bool right) {
  for (int i = 0; i < 3; i++)
    if ((quizOpts[i] == quizAnswer) == right) {
      quizTap(CX, QUIZ_OPT_Y + i * (QUIZ_OPT_H + QUIZ_OPT_GAP) + QUIZ_OPT_H / 2);
      return;
    }
}

void renderQuiz() {
  if (pet.ceremony) { closeQuiz(); return; }
  if (introPaused() && quizPhase == QP_ASK) quizT = millis();  // V2: the countdown waits under the card
  uint32_t t = millis() - quizT;
  if (quizPhase == QP_ASK && t >= QUIZ_ASK_MS) {  // V2: out of time: it counts as wrong, and the answer shows
    quizTapped = 0;
    quizGot = 0;
    sfxPlay(SFX_DENY);
    quizPhase = QP_REVEAL;
    quizT = millis();
    t = 0;
  }
  if (quizPhase == QP_REVEAL && t > 2000) {
    if (++quizRound >= QUIZ_ROUNDS) {
      quizNewHi = quizPts > pet.quizHi;
      pet.quizResult(quizScore, quizPts);
      scoreReport(1);  // V2: the leaderboard (2.3.2: its points)
      sfxPlay(quizScore >= QUIZ_ROUNDS ? SFX_MEDAL : SFX_LEVEL);
      quizPhase = QP_END;
      quizT = millis();
    } else {
      quizNextRound();
    }
    t = 0;
  }
  if (!quizOpen) return;

  v2BurstScene(false);  // V2: the burst of rays in two blues
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  char b[32];
  if (quizPhase == QP_END) {
    // V2: the result in a panel over the dimmed burst: the points big, how many were right over them, the record
    char top[12];
    char rec[24];
    snprintf(top, sizeof(top), "%u/%u", quizScore, QUIZ_ROUNDS);
    lbThousands(quizPts, b, sizeof(b), gLang);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.quizHi);
    v2GameResult(gameLabel(1), top, b, quizNewHi, rec, quizScore >= 3 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
    gfx->flush();
    return;
  }
  bool reveal = quizPhase == QP_REVEAL;
  if (reveal) snprintf(b, sizeof(b), T(S_ITS_FMT), dexName(quizAnswer));
  else strlcpy(b, T(S_WHO_Q), sizeof(b));
  v2QuizHead(b, quizRound + 1, QUIZ_ROUNDS, reveal ? -1 : (int)((QUIZ_ASK_MS - t + 999) / 1000), reveal ? quizGot : -1);  // V2: the question (or the answer) on a board, the round and the countdown in panels
  gPmdForceScale = pmdFitScale(quizPmd, PMD_IDLE, 300, 166);
  gPmdCeil = 104;  // (at 8 a tall one covered the round and the clock: it stands lower, its feet behind the answers)
  drawPmdActM(quizPmd, PMD_IDLE, CX, 262, reveal ? millis() : 0, true, !reveal, 8);
  gPmdCeil = -1;
  gPmdForceScale = 0;
  for (int i = 0; i < 3; i++) {
    int y = QUIZ_OPT_Y + i * (QUIZ_OPT_H + QUIZ_OPT_GAP);
    int inset = QUIZ_OPT_INSET(i);  // (V1: the bottom one, narrower: the circle closes in)
    uint16_t bg = UI_WHITE;
    if (reveal && quizOpts[i] == quizAnswer) bg = UI_BAR_OK;
    else if (reveal && quizOpts[i] == quizTapped) bg = UI_BAR_BAD;
    v2QuizOption(83 + inset, y, 300 - 2 * inset, QUIZ_OPT_H, dexName(quizOpts[i]), bg);  // V2: panels, V1's boxes
  }
  drawIntroCard();  // its how-to-play card, while it is up
  gfx->flush();
}

// ---------- daily visit ----------
// Once a day a wild Pokemon comes over for an hour (VISIT_MINUTES, counted by the pet so a restart
// keeps it). It joins the party and gives the Party Boost: beside yours when it's the only one there, else in the yard
// behind the balloons with the buddies (renderYard).
#define VISIT_ANNOUNCE_MS 3500UL
#define VISIT_ENTER_MS 2500UL
#define VISIT_MINUTE_MS 60000UL
#define VISIT_LEAVE_MS 3500UL

// resume: one that stepped out, back without the announcement and without starting a new day's visit
void startVisitWith(int16_t dex, bool resume) {
  if (visitPhase != VP_NONE || pet.isEgg() || pet.sleeping || pet.ceremony) return;
  if (dex < 1 || dex > DEX_COUNT) dex = pet.pickWildSpecies(btlCapLevel(pet.level()));
  visitPmd.load(dex, false);
  if (!visitPmd.loaded) return;
  visitDex = dex;
  visitPhase = resume ? VP_ENTER : VP_ANNOUNCE;
  visitT = millis();
  if (!resume) pet.visitorArrived(dex);
  sfxPlay(SFX_HEART);
  Serial.printf("visit: #%d%s\n", dex, resume ? " (back)" : "");
}

void endVisit() {
  visitPhase = VP_NONE;
  visitPmd.unload();
}

// checks the time and advances the visit, even with another screen open on top
bool onMainScreen() {
  return !gameOpen && !runOpen && !surfOpen && !dungeonOpen && !fishOpen && !pinOpen && !bmOpen && !psOpen && !rdOpen && !battleOpen && !quizOpen && !gamesMenuOpen && !zoneScreen && !galleryOpen && !cardOpen &&
                      !kbOpen && !clockOpen && !choiceKind && !confirmUntil && !buddyMenuOpen && !partyOpen && !tradeOpen &&
                      !playMenuOpen && !sdOpen && !vbOpen;
}

void visitTick(uint32_t now) {
  pet.partyBoost = partyBoostOn();
  if (visitPhase == VP_NONE) {
    if (now - visitCheckT < 20000) return;
    visitCheckT = now;
    // with the screen dimmed nobody is looking: better to wait until someone returns
    if (!onMainScreen() || screenOff || dimStage != 0) return;
    if (pet.visitorResumable()) startVisitWith(pet.visitDex, true);
    else if (pet.visitorDueNow()) startVisitWith(0, false);
    return;
  }
  // once here it stays its hour, its minutes running, even if yours goes to sleep (it only arrives when
  // yours is awake); a goodbye still sends it out, its minutes waiting. With four buddies it stays too (round ten:
  // only one other stands at home now, the rest are in the yard)
  if (pet.ceremony) {
    endVisit();
    return;
  }
  uint32_t t = now - visitT;
  if (visitPhase == VP_ANNOUNCE && t > VISIT_ANNOUNCE_MS) {  // a new visit walks in, with a candy
    visitPhase = VP_ENTER;
    visitT = now;
    snprintf(buddyNote, sizeof(buddyNote), T(S_VISIT_CANDY_FMT), dexName(visitDex));
    buddyNoteUntil = now + 3500;
  }
  else if (visitPhase == VP_ENTER && t > VISIT_ENTER_MS) { visitPhase = VP_HANG; visitT = now; }
  else if (visitPhase == VP_HANG && t >= VISIT_MINUTE_MS) {
    visitT += VISIT_MINUTE_MS;
    if (pet.visitorMinute()) {  // its hour is up
      visitPhase = VP_LEAVE;
      visitT = now;
      sfxPlay(SFX_BYE);
    }
  } else if (visitPhase == VP_LEAVE && t > VISIT_LEAVE_MS) {
    pet.visitorLeft();
    endVisit();
  }
}

void drawVisitBanner(const char *msg) {
  setSize(2);
  int w = textW(msg, 2) + 32;
  gFillRR(CX - w / 2, 116, w, 36, 12, UI_WHITE);
  gDrawRR(CX - w / 2, 116, w, 36, 12, UI_INK);
  gfx->setTextColor(UI_INK);
  setCur(centerX(msg, 2), 126);
  printT(msg);
}

// the buddies, then the visitor at the end of the row (walking in from the right edge)
void drawVisitor(uint32_t now) {
  drawBuddyPet(now);
  if (visitPhase == VP_NONE) return;
  if (visitPhase == VP_ANNOUNCE) {
    drawVisitBanner(T(S_VISITOR));
    return;
  }
  uint32_t t = now - visitT;
  int n = partyOthers(), gx = homeGuestX(), x = gx;  // it walks in from the left, to the left of yours (and out the same way)
  uint8_t act = PMD_IDLE;
  if (visitPhase == VP_ENTER) {
    x = -80 + (int)((gx + 80) * (float)t / VISIT_ENTER_MS);
    if (visitPmd.has(PMD_WALKR)) act = PMD_WALKR;
  } else if (visitPhase == VP_LEAVE) {
    x = gx - (int)((gx + 80) * (float)t / VISIT_LEAVE_MS);
    if (visitPmd.has(PMD_WALKL)) act = PMD_WALKL;
  } else if ((t / 6000) % 2 && visitPmd.has(PMD_HOP)) {
    act = PMD_HOP;
  }
  bool walk = visitPhase == VP_HANG && v2Walking && visitPmd.has(PMD_WALKD);  // V2: it walks beside yours
  if (walk) act = PMD_WALKD;
  int dir = 0;
  if (visitPhase == VP_HANG) {  // its turn at home starting or ending (homeTick): walking in, or off to the left
    x = homeX(now, &dir);
    if (dir) {
      walk = false;
      uint8_t w = dir < 0 ? PMD_WALKL : PMD_WALKR;
      act = visitPmd.has(w) ? w : PMD_IDLE;
    }
  }
  if (homeWho == -1 && homeGuestScale()) {  // the one at home with yours when it's its turn (else it's in the yard)
    int gy = v2GroundAt(x);  // on the hill's curve (scene_v2.h)
    int gs = homeGuestScale();  // (half size beside a wide one of yours: homeSpotsFor)
    v2PetShadow(x, gy - 4 + v2Bob, gs == 2 ? 18 : 30);
    gPmdCeil = 112;  // (as the buddies)
    if (gs == 2) gPmdForceScale = 2;
    drawPmdActM(visitPmd, act, x, gy + v2Bob, walk ? v2WalkT() : dir ? now - homeT : now - visitT, true, false, 4);
    gPmdForceScale = 0;
    gPmdCeil = -1;
  }
  if (visitPhase == VP_HANG && n == 1 && !dir && (t / 900) % 4 == 0) drawMap(SPR_HEART, 32, (homeGuestX() + homeMineX()) / 2 - 20, PET_GROUND - 150, 1, false);
  if (visitPhase == VP_LEAVE) {
    char b[40];
    snprintf(b, sizeof(b), T(S_VISIT_BYE_FMT), dexName(visitDex));
    drawVisitBanner(b);
  }
}

#ifdef BOARD_KNOMI_V2
// Knomi BOOT button (GPIO0, active low): tap = wild foe, 1-3 s = screen,
// 10 s = ask whether to delete the game.
// The CH340 DTR line also moves this pin when the serial port opens, hence the wait
// after boot. Holding it during a reset still enters flashing mode.
#define KNOMI_BTN_HOLD_MS 800      // release from here on: screen
#define KNOMI_BTN_HOLD_MAX_MS 3000 // releasing later does nothing: they changed their mind
#define KNOMI_BTN_RESET_MS 10000   // held this long: asks whether to delete the game

void knomiButtonTap() {
  bool wasAsleep = screenOff || dimStage > 0;
  screenOff = false;
  wakeUI();
  if (wasAsleep) return;  // in the dark it only wakes, like the touchscreen
  if (fishOpen || pinOpen || bmOpen || psOpen || rdOpen) return;  // (Reel Fishing, Pinball, BerryMatch and Pic Snap have the button as it goes down: handleKnomiButton())
#if defined(BOARD_HOST)
  if (v2KeyThrow()) return;  // V2 on a computer: Space throws on the catch (master_v2.h)
#endif
  if (dungeonOpen) {  // Dungeon Crawler: the bag
    dungeonButton();
    return;
  }
  if (buddyMenuOpen || partyOpen || playMenuOpen || tradeOpen || sdOpen || vbOpen || gameOpen || runOpen || surfOpen || dungeonOpen || quizOpen || gamesMenuOpen || zoneScreen || galleryOpen || cardOpen || kbOpen || clockOpen || choiceKind || confirmUntil) return;
  startBattle();
}

// the dialog is drawn on the main screen: close whatever is open on top
void knomiAskReset() {
  if (pet.awaitingStarter() || pet.ceremony) return;  // nothing to delete, or farewell in progress
  if (battleOpen) closeBattle();
  if (quizOpen) closeQuiz();
  if (sdOpen) sdQuit();
  if (vbOpen) vbQuit();
  if (runOpen) closeRun();
  if (surfOpen) closeSurf();
  if (dungeonOpen) closeDungeon();
  if (fishOpen) closeFish();
  if (pinOpen) closePinball();
  if (bmOpen) closeMatch();
  if (psOpen) closeSnap();
  if (rdOpen) closeRush();
  gamesMenuOpen = playMenuOpen = false;
  zoneDetailClose();
  zoneScreen = ZS_NONE;
  if (galleryOpen) { galleryOpen = false; galleryUnload(); }
  wifiSetupStop();
  gameOpen = cardOpen = cardAch = kbOpen = clockOpen = false;
  gTagKbOverGame = v2TagKbOn = false;  // (the gamer tag's keyboard, if it was up: its next OK went back to a game gone)
  confirmUntil = 0;
  screenOff = false;
  wakeUI();
  sfxPlay(SFX_DENY);
  choiceKind = 3;
  choiceUntil = millis() + 12000;
  v2ResetSure = false;  // V2: it asks twice
}

void handleKnomiButton(uint32_t now) {
  static uint32_t downAt = 0;
  static bool down = false, resetAsked = false;
  if (now < 3000) return;
  bool pressed = digitalRead(KNOMI_BTN_PIN) == LOW || timeLeft(gBtnSimUntil) > 0;
  if (pressed && !down) {
    down = true;
    resetAsked = false;
    downAt = now;
    // to the game, unless the gamer tag's keyboard is over its card (from 2.2.19, its EDIT; 2.2.21, the first game
    // chosen): the press went to the card under it, which left unseen, and the game began without its READY, GO!
    const bool toGame = !screenOff && dimStage == 0 && !kbOpen;
    if (fishOpen && toGame) fishButton();  // Reel Fishing: the button casts, strikes, reels
    if (pinOpen && toGame) pinButton(true);  // Pinball: both flippers, while it's held
    if (bmOpen && toGame) matchButton();     // BerryMatch: the card's READY, GO!; Space picks
    if (psOpen && toGame) snapButton();      // Pic Snap: the card's READY, GO!; then the shutter
    if (rdOpen && toGame) rushButton();      // Rush Defend: the card's READY, GO!; then the special
  } else if (pressed && !resetAsked && !pinOpen && now - downAt >= KNOMI_BTN_RESET_MS) {  // (Pinball: held is flippers up)
    resetAsked = true;
    knomiAskReset();
  } else if (!pressed && down) {
    down = false;
    if (pinOpen) pinButton(false);
    uint32_t held = now - downAt;
    if (held < 30 || resetAsked) return;  // 30 ms: debounce
    if (held < KNOMI_BTN_HOLD_MS) {
      knomiButtonTap();
    } else if (fishOpen || pinOpen || bmOpen || psOpen || rdOpen) {
      // Reel Fishing, Pinball and BerryMatch have the button: a long press is just a press there, never the screen off
    } else if (held < KNOMI_BTN_HOLD_MAX_MS) {
      screenOff = !screenOff;
      if (!screenOff) wakeUI();
      Serial.printf("button: screen %s\n", screenOff ? "off" : "on");
    }
  }
}
#endif

// ---------- battle ----------
// Bottom band for messages and buttons; what is above is the scene, as in gen 1.
#define BTL_BAND_Y 336
#define BTL_FOE_X 330
#define BTL_FOE_GROUND 186
#define BTL_ME_X 128
#define BTL_ME_GROUND 322
// a draw (neither can hurt the other): "<it> ran away!", a moment, and off it runs (Fedor 2026-12-15: "you can still
// see the pokemon, but once its clear its a draw, it can run away with a quick message")
#define BTL_FOE_RAN_TURN_MS 500
#define BTL_FOE_RAN_MS 2200

void battleSetPhase(BattlePhase p) {
  if (p == BP_INTRO) bRunFailed = false;  // every battle starts there
  bPhase = p;
  bPhaseT = millis();
}

BtlFighter petFighter(uint8_t lvl) {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  BtlFighter f;
  f.dex = pet.speciesId;
  f.level = lvl;
  f.hp = f.maxHp = btlMaxHp(d.bHp, lvl);
  f.atk = btlStat(d.bAtk, pet.geneAtk, lvl, pet.trAtk);
  f.def = btlStat(d.bDef, pet.geneDef, lvl, pet.trDef);
  f.spe = btlStat(d.bSpe, pet.geneSpe, lvl, pet.trSpe);
  return f;
}

void startBattleWith(int16_t dex) {
  if (pet.isEgg() || pet.ceremony || battleOpen || !pmd.loaded) return;
  uint8_t lvl = btlCapLevel(pet.level());
  if (pet.sleeping || pet.energy < BTL_MIN_ENERGY) {
    battleOpen = true;  // a brief notice instead of a button that does nothing
    sfxPlay(SFX_DENY);
    battleSetPhase(BP_TIRED);
    return;
  }
  uint8_t foeLvl = btlWildLevel(lvl, random(4));
  if (pet.repelOn() && (bZone < 0 || pet.zoneComplete(bZone))) foeLvl = btlWildLevel(lvl, 3);  // V2: a Repel: none below yours
  if (dex < 1 || dex > DEX_COUNT) dex = bZone >= 0 ? pet.pickZoneSpecies(bZone, foeLvl) : pet.pickWildSpecies(foeLvl);
  bFoeShiny = bNextShiny || random(100) < WILD_SHINY_PCT;
  bNextShiny = false;
  wildPmd.load(dex, bFoeShiny);
  if (!wildPmd.loaded) return;  // without a sprite there is no foe to show

  bMe = petFighter(lvl);
  partyBoostFighter(bMe);
  bFoe = btlMakeWild(dex, foeLvl, btlWildGene(random(16)));
  bMeMoves = btlMovesFor(bMe.dex, lvl, dex);
  bFoeMoves = btlMovesFor(dex, foeLvl, bMe.dex);
  bShownMe = bMe.hp;
  bShownFoe = bFoe.hp;
  bWon = false;
  bGain = 0;
  battleOpen = true;
  battleSetPhase(BP_INTRO);
  sfxPlay(bFoeShiny ? SFX_MEDAL : SFX_PLAY);
  Serial.printf("battle: foe #%d%s Lv.%u %s/%s vs %s/%s\n", dex, bFoeShiny ? " shiny" : "", foeLvl,
                MOVE_TBL[bFoeMoves.ids[0]].name, MOVE_TBL[bFoeMoves.ids[1]].name,
                MOVE_TBL[bMeMoves.ids[0]].name, MOVE_TBL[bMeMoves.ids[1]].name);
}

void startBattle() { startBattleWith(0); }


void closeBattle() {
  bool fainted = !bWon && !bPvp && bPhase == BP_END;  // yours fainted (one that ran away ends in BP_RAN)
  if (bPvp) buddyBattleClosed();
  battleOpen = false;
  wildPmd.unload();
  if (bTower) {  // V2: back to the climb
    bTower = false;
    towerFightEnded(bWon, bPhase == BP_RAN);
    return;
  }
  if (bZone >= 0) zoneBattleEnded();
  if (bFromIsland) {
    bFromIsland = false;
    zoneScreen = ZS_PICK;  // (asleep, a farewell or no Pokemon yet shuts it again: zone render)
  }
  // fainted: straight home, not back to the zone's Pokedex or the island (Fedor: "it should take you all the way back
  // home. Since you cant do much else besides sleep or eat a candy")
  if (fainted) zoneScreen = ZS_NONE;
}

void battleMoveRect(uint8_t i, int &x0, int &x1) {
  if (bMeMoves.count == 1) { x0 = 116; x1 = 350; return; }
  x0 = i == 0 ? 62 : 238;
  x1 = i == 0 ? 228 : 404;
}

void battleTap(int16_t x, int16_t y) {
  if (bPhase == BP_CAUGHT) {  // a tap skips to the result
    if (millis() - bPhaseT > 600) battleSetPhase(BP_RESULT);
    return;
  }
  if (bPhase == BP_RESULT) {
    if (closeHit(x, y)) {
      sfxPlay(SFX_TAP);
      closeBattle();
    }
    return;
  }
  if (bPhase == BP_END) {
    if (millis() - bPhaseT > 800 && (!v2MasterNew || millis() - bPhaseT > V2_MASTER_SKIP_MS)) battleAfterEnd();  // time to read the result
    return;
  }
  if (bPhase == BP_AIM) {
    v2BallTap(x, y);  // V2: a ball chooses, THROW throws (master_v2.h)
    return;
  }
  if (bPhase != BP_CHOOSE) return;
  if (y >= 392 && x >= 160 && x <= 306) {
    if (bRunFailed) { sfxPlay(SFX_DENY); return; }
    if (!bPvp && !bTower && random(100) < RUN_FAIL_PCT) {  // a buddy battle can always be left (V2: and a tower fight)
      bRunFailed = true;
      sfxPlay(SFX_DENY);
      return;
    }
    sfxPlay(SFX_TAP);
    battleSetPhase(BP_RAN);
    return;
  }
  if (y < 344 || y > 386) return;
  for (uint8_t i = 0; i < bMeMoves.count; i++) {
    int x0, x1;
    battleMoveRect(i, x0, x1);
    if (x < x0 || x > x1) continue;
    sfxPlay(SFX_TAP);
    if (bPvp) {  // wait for the buddy's move; the turn is resolved on both boards at once
      bPvpMine = i;
      buddySendMove(bPvpTurn, i, false);
      bsResendT = millis();
      battleSetPhase(BP_WAIT);
      return;
    }
    bool first = btlPlayerFirst(bMe.spe, bFoe.spe, random(2));
    uint8_t foeMove = btlWildMove(bFoeMoves, random(100));
    bTurn[0] = { first, first ? i : foeMove };
    bTurn[1] = { !first, first ? foeMove : i };
    bStep = 0;
    battleSetPhase(BP_ATTACK);
    return;
  }
}

void battleFinish(bool won) {
  bWon = won;
#if HAS_MUSIC
  if (won) v2SayWin();  // V2: yours says its name
#endif
  if (bTower) {  // V2: a Knomi Tower fight won fills the balls' bars like any (Fedor); the rest of its end is the climb's
    v2MasterNew = won ? pet.fightPays() : 0;
    bGain = 0;
    sfxPlay(won ? SFX_LEVEL : SFX_DENY);
    battleSetPhase(BP_END);
    return;
  }
  // V2: a fight won fills the balls' bars (master_v2.h; Fedor: "You should only get one for winning one")
  v2MasterNew = bPvp || !won ? 0 : pet.fightPays();
  if (bPvp) {
    pet.friendlyBattle(won);
    bGain = 0;
  } else {
    bGain = pet.battleResult(won);
  }
  sfxPlay(won ? SFX_LEVEL : SFX_DENY);
  Serial.printf("battle: won=%d atk+%u\n", won, bGain);
  battleSetPhase(BP_END);
}

// after the result: every wild win can be caught, a form you have too (it may have more stars)
void battleAfterEnd() {
  if (!bPvp && bWon && !bTower) {  // (V2: a tower's guardians can't be caught)
    bBalls = CATCH_BALLS;
    v2Pick = V2_BALL_POKE;  // V2: each catch starts on the Poke Ball (master_v2.h)
    catchRunStart();
    battleSetPhase(BP_AIM);
  } else {
    closeBattle();
  }
}

#define MEDAL_GOLD C565(0xf2, 0xb8, 0x2a)  // medals and stars
uint8_t bBreakAt = 0, bShakesHeard = 0;  // the throw that hit: when it breaks out (0 = holds), tones played
#define CATCH_CAUGHT_MS 1800  // the ball holds and sparkles, then the result screen says what it was
uint8_t bCatchStars = 0, bCatchYours = 0;  // the catch's stars, and the ones of the form you had (0: none)
CatchResult bCatchResult = CR_NEW;
float bCatchX = CX;                      // where the ball landed: the foe stops swaying in it

// the foe sways side to side so you have to aim
// After the battle the wild Pokemon runs back and forth on the field, trying to get away
#define CATCH_RUN_MS 4500.0f  // one run there and back, for a Pokemon of base speed 70
#define CATCH_GROUND_Y 268    // its feet: on the field, not along the horizon
#define CATCH_SPIN_DEG_MS 0.6f  // the thrown ball spins: 0.6 degrees a millisecond, nearly two turns a second
#define CATCH_TIP_DEG 30        // how far the ball tips over on each count
// Its own pace: the faster the species (its base speed), the quicker the run, from about 6 s there
// and back for a Slowpoke to 2.6 s for an Electrode. On the way it speeds up and slows down a little,
// never the same twice, and the quick ones (base speed over 50) now and then turn back early.
float bRunPhase = 0;          // where it is in its run (radians: 0 the middle, going right)
float bRunMs = CATCH_RUN_MS;  // this one's run there and back at its usual pace
float bRunPace = 1;           // how fast it goes right now, against its usual pace
int8_t bRunDir = 1;           // 1 forward through the run, -1 turned back
uint16_t bRunTurn = 0;        // chance of turning back, per 100000 a millisecond
uint32_t bRunLast = 0, bRunTurnT = 0;
float bRunSeed = 0;

void catchRunStart() {
  int spe = DEX_TBL[bFoe.dex].bSpe;
  bRunMs = 6500.0f - 28.0f * spe;  // base speeds run 5 to 150
  if (bRunMs < 2400) bRunMs = 2400;
  if (bRunMs > 6800) bRunMs = 6800;
  bRunTurn = spe > 50 ? (spe - 50) * 3 : 0;  // up to about one turn in 4 s for the quickest
  bRunPhase = 0;
  bRunDir = 1;
  bRunPace = 1;
  bRunLast = bRunTurnT = 0;
  bRunSeed = random(1000) / 100.0f;
}

// moves it on to now (once a frame, however often it is asked)
void catchRunStep(uint32_t now) {
  if (now == bRunLast) return;
  float dt = bRunLast ? (float)(now - bRunLast) : 0;
  if (dt > 100) dt = 100;  // after a pause (in the ball) it carries on from where it was
  bRunLast = now;
  bRunPace = 1.0f + 0.4f * sinf(now * 0.0013f + bRunSeed) * sinf(now * 0.0031f + bRunSeed * 0.7f);
  bRunPhase += bRunDir * dt * 6.28318f / bRunMs * bRunPace;
  if (bRunTurn && now - bRunTurnT > 900 && (uint32_t)random(100000) < bRunTurn * dt) {
    bRunDir = -bRunDir;
    bRunTurnT = now;
  }
}
float battleFoeSway(uint32_t now) {
  catchRunStep(now);
  return CX + 110.0f * sinf(bRunPhase);
}
int battleFoeDir(uint32_t now) {  // 1: running right
  catchRunStep(now);
  return bRunDir * cosf(bRunPhase) >= 0 ? 1 : -1;
}
float battleFoeSpeed(uint32_t now) {  // 0 turning at an end, 1 at its usual top speed
  catchRunStep(now);
  return fabsf(cosf(bRunPhase)) * bRunPace;
}

void battleThrowStep(uint32_t now) {
  static uint32_t last = 0;
  float dt = (now - last) / 1000.0f;
  last = now;
  if (dt > 0.2f) dt = 0.2f;
  bBallX += playerTilt() * 280.0f * dt;  // (no tilt snap here: Fedor, "nothing for the pokeball throw")
  if (tiltAim) bBallX = battleFoeSway(now);
  if (bBallX < 70) bBallX = 70;
  if (bBallX > 396) bBallX = 396;
  if (now - bBallT < 1500) return;
  if (catchHit(bBallX, battleFoeSway(now))) {  // in the ball: now the three shakes
    bCatchX = battleFoeSway(now);
    uint8_t chance = catchChance(bBallX, bCatchX);  // which ring it landed in
    bBreakAt = catchBreakAt(random(100), random(CATCH_SHAKES), chance);
    if (v2Throw == V2_BALL_MASTER && pet.useMasterBall()) {
      bBreakAt = 0;  // V2: a Master Ball that hits always holds
    } else if (v2Throw == V2_BALL_ULTRA && pet.useUltraBall()) {  // V2: an Ultra Ball triples its chance (Fedor)
      chance = chance > 33 ? 100 : chance * 3;
      bBreakAt = catchBreakAt(random(100), random(CATCH_SHAKES), chance);
    }
    bShakesHeard = 0;
    Serial.printf("catch: in the ball, %u%% ring (%s)\n", chance, bBreakAt ? "will break out" : "holds");
    battleSetPhase(BP_SHAKE);
  } else {
    if (v2Throw == V2_BALL_POKE)  // V2: a missed Ultra or Master Ball comes back, and isn't one of the three
    bBalls--;
    Serial.printf("catch: miss, %u left\n", bBalls);
    sfxPlay(SFX_DENY);
    battleSetPhase(BP_MISS);
  }
}

// applies the current turn's hit
void battleApplyHit() {
  bool mine = bTurn[bStep].mine;
  BtlFighter &a = mine ? bMe : bFoe, &t = mine ? bFoe : bMe;
  uint8_t aType = DEX_TBL[a.dex].type, tType = DEX_TBL[t.dex].type;
  BtlMove m = MOVE_TBL[(mine ? bMeMoves : bFoeMoves).ids[bTurn[bStep].move]];
  uint16_t dmg = btlDamage(a.level, m, a.atk, t.def, aType, tType, bPvp ? pvpRoll(bRng) : 85 + random(16));
  bLastEff = btlEffect(m.type, tType);
  t.hp = dmg >= t.hp ? 0 : t.hp - dmg;
  if (dmg) sfxPlay(SFX_PLAY);
}

void battleAfterHit() {
  if (bFoe.hp == 0) { battleFinish(true); return; }
  if (bMe.hp == 0) { battleFinish(false); return; }
  if (++bStep < 2) battleSetPhase(BP_ATTACK);
  else if (!bPvp && !bTower && btlStalemate(bMeMoves, DEX_TBL[bMe.dex].type, bFoeMoves, DEX_TBL[bFoe.dex].type))
    battleSetPhase(BP_FOE_RAN);  // neither can hurt the other (both just saw "No effect!"): the wild one runs off, a draw
  else battleSetPhase(BP_CHOOSE);
}

void battleStep() {
  uint32_t t = millis() - bPhaseT;
  switch (bPhase) {
    case BP_TIRED: if (t > 1500) closeBattle(); break;
    case BP_INTRO:
      if (t > 1800) {
        // the new move is announced only once; DITTO copies, doesn't learn
        bool announces = bMe.dex != DEX_DITTO && !bPvp && !bTower;  // (V2: a tower friend's moves aren't yours)
        int16_t learned = announces ? btlMoveToAnnounce(pet.movesSeen, bMeMoves) : -1;
        if (announces) pet.movesSeen = btlMovesSeenValue(bMeMoves);
        if (learned >= 0) {
          bLearned = learned;
          sfxPlay(SFX_MEDAL);
          battleSetPhase(BP_LEARNED);
        } else battleSetPhase(BP_CHOOSE);
      }
      break;
    case BP_LEARNED: if (t > 2000) battleSetPhase(BP_CHOOSE); break;
    case BP_CHOOSE:  // a wild battle waits for you; a buddy's doesn't keep them waiting: after a minute it's over
      if (bPvp && idleSince(millis(), lastInteract) > 60000) battleSetPhase(BP_RAN);
      break;
    case BP_WAIT:
      if (bPvpFoeTurn == bPvpTurn) {
        bool first = pvpMineFirst(bMe.spe, bFoe.spe, buddyNetId(), bPeers[bCur].id, bRng);
        bTurn[0] = { first, first ? bPvpMine : bPvpFoeMove };
        bTurn[1] = { !first, first ? bPvpFoeMove : bPvpMine };
        bPvpMinePrev = bPvpMine;
        bPvpTurn++;
        bStep = 0;
        battleSetPhase(BP_ATTACK);
      } else if (t > BUDDY_REPLY_MS) {
        buddyGoneFromBattle();
      }
      break;
    case BP_ATTACK:
      if (t > 800) { battleApplyHit(); battleSetPhase(BP_HIT); }
      break;
    case BP_HIT:
      if (t > 700) {
        if (bLastEff != 2) battleSetPhase(BP_EFFECT);
        else battleAfterHit();
      }
      break;
    case BP_EFFECT: if (t > 1000) battleAfterHit(); break;
    case BP_RAN: if (t > (bPvpGone ? 2500UL : 1200UL)) closeBattle(); break;
    case BP_FOE_RAN: if (t > BTL_FOE_RAN_MS) closeBattle(); break;
    case BP_END: if (t > 3500 && (!v2MasterNew || t > V2_MASTER_END_MS)) battleAfterEnd(); break;  // (V2: a Master Ball's moment)
    case BP_AIM:
#if defined(BOARD_HOST)
      v2AimKeys();  // V2 on a computer: the up arrow throws (master_v2.h)
#endif
      break;  // it keeps running until you throw, however long you wait
    case BP_THROW: battleThrowStep(millis()); break;
    case BP_MISS:
      if (t > 2000) battleSetPhase(bBalls ? BP_AIM : BP_FLED);
      break;
    case BP_BROKE:
      if (t > 3000) closeBattle();  // it broke out and ran off: no more throws
      break;
    case BP_SHAKE: {  // a rock and a tone per count; it may pop out halfway through one
      if (t < V2_CATCH_DROP_MS) break;  // V2: still falling to the ground (master_v2.h)
      t -= V2_CATCH_DROP_MS;
      uint8_t shake = t / CATCH_SHAKE_MS;  // 0..2 while counting
      if (shake < CATCH_SHAKES && bShakesHeard <= shake) {
        bShakesHeard = shake + 1;
        sfxPlay((Sfx)(SFX_SHAKE1 + shake));
      }
      if (bBreakAt && t > (bBreakAt - 1) * CATCH_SHAKE_MS + CATCH_SHAKE_MS * 3 / 5) {
        Serial.printf("catch: broke out on %u and got away\n", bBreakAt);
        sfxPlay(SFX_DENY);
        battleSetPhase(BP_BROKE);
      } else if (!bBreakAt && t > CATCH_SHAKES * CATCH_SHAKE_MS + 250) {
        bCatchStars = Pet::rollStars();
        bCatchYours = pet.starsOf(bFoe.dex, bFoeShiny);
        bCatchResult = pet.catchWild(bFoe.dex, bFoeShiny, bCatchStars);
        Serial.printf("catch: #%d%s %u stars, result %d\n", bFoe.dex, bFoeShiny ? " shiny" : "", bCatchStars, bCatchResult);
        sfxPlay(bCatchResult == CR_KEPT ? SFX_LEVEL : SFX_MEDAL);
        battleSetPhase(BP_CAUGHT);
      }
      break;
    }
    case BP_CAUGHT: if (t > CATCH_CAUGHT_MS) battleSetPhase(BP_RESULT); break;  // then what it is worth
    case BP_RESULT: break;  // stays until its X is tapped, so the stars can't be missed
    case BP_FLED: if (t > 3500) closeBattle(); break;
  }
}

void drawBattlePanel(int x, int y, const BtlFighter &f, float shown, bool numbers) {
  v2Panel(x, y, x + 177, y + 61, 10);  // V2: the text box
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(x + 10, y + 6);
  printT(v2BtlName(f));  // (V2: yours by its nickname)
  float pct = f.maxHp ? shown / f.maxHp : 0;
  gFillRR(x + 10, y + 28, 158, 10, 4, UI_TRACK);
  int w = (int)(158 * pct);
  if (w > 2) gFillRR(x + 10, y + 28, w, 10, 4, pct > 0.5f ? UI_BAR_OK : (pct > 0.2f ? UI_BAR_WARN : UI_BAR_BAD));
  char b[16];
  if (numbers) snprintf(b, sizeof(b), "L%u  %u/%u", f.level, (unsigned)(shown + 0.5f), f.maxHp);
  else snprintf(b, sizeof(b), "L%u", f.level);
  setCur(x + 10, y + 42);
  printT(b);
}

// the ones that fly or float: a tall one hangs low over its base, wings out (Fedor: "Moltres is flying, so its wings
// arent its legs and it can be moved down"); the rest stand on it
static bool gFlies(int dex) {
  static const uint8_t F[] = { 12, 15, 17, 18, 21, 22, 41, 42, 49, 81, 82, 92, 93, 109, 110, 142, 144, 145, 146, 148, 149, 151 };
  for (uint8_t d : F)
    if (d == dex) return true;
  return false;
}
void drawBattleFighter(PmdMon &m, bool mine, int cx, int ground, uint8_t maxS) {
  uint32_t now = millis(), t = now - bPhaseT;
  uint8_t act = PMD_IDLE;
  bool attacking = bPhase == BP_ATTACK && bTurn[bStep].mine == mine;
  bool hurt = (bPhase == BP_HIT || bPhase == BP_EFFECT) && bTurn[bStep].mine != mine && bLastEff != 0;
  int x = cx, y = ground;
  if (attacking) {
    if (m.has(PMD_ATTACK)) act = PMD_ATTACK;
    float k = sinf(min(t, 800UL) * 3.14159f / 800.0f);  // lunge toward the foe
    x += (int)((mine ? 34 : -34) * k);
    y += (int)((mine ? -14 : 14) * k);
  } else if (hurt && bPhase == BP_HIT) {
    if (m.has(PMD_HURT)) act = PMD_HURT;
    if ((t / 90) % 2) return;  // hit blink
  }
  if (bPhase == BP_END && (mine ? bMe.hp : bFoe.hp) == 0) return;  // the defeated one is gone
  if (!mine && bPhase == BP_FOE_RAN && t > BTL_FOE_RAN_TURN_MS) {  // a draw: it turns and runs off, away from yours
    x += (int)((t - BTL_FOE_RAN_TURN_MS) * 0.3f);
    if (m.has(PMD_WALKR)) act = PMD_WALKR;
  }
  // V2: yours from behind, facing the foe up to its right, as in the Game Boy games (Fedor: "shouldnt our own
  // pokemon be facing the other pokemon during battle like in pokemon blue?"): standing, attacking and hurt, each
  // where its pack has it (sdmon.h; one without stays facing you)
  if (mine) {
    uint8_t b = act == PMD_ATTACK ? PMD_ATTACKUR : act == PMD_HURT ? PMD_HURTUR : PMD_IDLEUR;
    if (m.has(b)) act = b;
  }
  gPmdCeil = mine ? 134 : 16;  // (yours under the wild one's panel, the wild one at the screen's top)
  gPmdCeilMid = !mine && !gFlies(bFoe.dex);  // (a wild one standing on its base: by its usual frame)
  drawPmdActM(m, act, x, y, now - bPhaseT, true, false, maxS);
  gPmdCeil = -1;
  gPmdCeilMid = false;
}

void battleCenterLine(const char *s, int y) {
  if (gV2LineBox) v2LineBox(s, y);  // V2: over the scene, in a text box
  setCur(centerX(s, 2), y);
  printT(s);
}

// the result of a throw: large text on color, so nobody is left in doubt
void catchBanner(const char *s, uint16_t bg) { catchBannerAt(s, bg, 352, 3); }
void catchBannerAt(const char *s, uint16_t bg, int y, uint8_t maxSize) {
  maxSize = 2;  // V2: size 2 (bold below), crisp on the Knomi; 3 was soft
  uint8_t size = maxSize >= 3 && textW(s, 3) <= 306 ? 3 : 2;
  int w = textW(s, size) + 24, h = size == 3 ? 44 : 36;
  gFillRR(CX - w / 2, y, w, h, 12, bg);
  gfx->setTextColor(UI_WHITE);
  setSize(size);
  setCur(centerX(s, size), y + (h - 8 * size) / 2);
  printT(s);
  if (!gCjkFont) {  // V2: bold, a Knomi pixel over
    setCur(SNAP2(centerX(s, size)) + 2, y + (h - 8 * size) / 2);
    printT(s);
  }
  setSize(2);
  gfx->setTextColor(UI_INK);
}

// a form's stars in a row centred on cx: gold, only the ones it has (V2, the Lv 100 Club, Fedor: "Lets change it all to
// lit only"; they were three, the rest dim) (n 0: nothing)
void drawStars(int cx, int cy, int r, uint8_t n) {
  int gap = r * 5 / 2;
  for (int i = 0; i < n && i < 3; i++) {
    int x = cx - (n - 1) * gap / 2 + i * gap;
    fillStar(x, cy, r + 2, UI_INK);  // the outline, like the sprites'
    fillStar(x, cy, r, MEDAL_GOLD);
  }
}

// a line of text followed by small stars, the pair centred
void lineWithStars(const char *s, uint8_t n, int y, uint16_t color) {
  int w = textW(s, 2) + 8 + n * 18;
  int x = CX - w / 2;
  gfx->setTextColor(color);
  setCur(x, y);
  printT(s);
  for (int i = 0; i < n; i++) {
    int sx = x + textW(s, 2) + 16 + i * 18;
    fillStar(sx, y + 7, 9, UI_INK);
    fillStar(sx, y + 7, 7, MEDAL_GOLD);
  }
  gfx->setTextColor(UI_INK);
}

// the catch rings around the Pokemon, as in Pokemon GO: a faint ring for where a ball still hits,
// a bold white one around the body (three in four hold), and the small green circle that always holds
// centred on the Pokemon's body: halfway up what its sprite fills above the ground (drawn at 3x on 216)
int catchRingY() {
  const PmdAct &a = wildPmd.acts[PMD_IDLE];
  if (!a.frames) return 176;
  int top = a.h;
  for (int r = 0; r < a.h && top == a.h; r++)
    for (int c = 0; c < a.w; c++)
      if (a.data[r * a.w + c] != 0xFF) { top = r; break; }
  uint8_t s = pmdScale(wildPmd, 3);
  return CATCH_GROUND_Y - ((a.base ? a.base : a.h) - top) * s / 2;
}
void drawCatchRings(int cx) {
  int cy = catchRingY();
  gDrawCircle(cx, cy, CATCH_RADIUS, C565(0xdd, 0xe4, 0xea));
  for (int i = 0; i < 2; i++) gDrawCircle(cx, cy, CATCH_RING_MID - i, UI_WHITE);
  for (int i = 0; i < 3; i++) gDrawCircle(cx, cy, CATCH_RING_IN - i, C565(0x4c, 0xd9, 0x3c));
}

static const uint16_t ZONE_GROUND[ZONE_COUNT] = { C565(0x4f, 0x9a, 0x4a), C565(0xec, 0xd5, 0x93), C565(0x54, 0x4b, 0x63), C565(0x25, 0x28, 0x3a), C565(0x79, 0xbd, 0x4f) };

// caught: the ball bursts with light, a flash ring, rays that shoot out and fade, then a few
// sparkles twinkling around it
void drawCatchShine(int cx, int cy, uint32_t t) {
  const uint16_t gold = C565(0xff, 0xd9, 0x5e), pale = C565(0xff, 0xf6, 0xc8);
  if (t < 450) {  // the flash: rings spreading out
    int rr = 28 + (int)(t * 0.16f);
    for (int i = 0; i < 3; i++) gDrawCircle(cx, cy, rr + i, i == 1 ? UI_WHITE : pale);
    if (t > 120) for (int i = 0; i < 2; i++) gDrawCircle(cx, cy, rr - 18 + i, gold);
  }
  if (t < 1100) {  // the rays: out, then shorter as they fade
    float k = t / 1100.0f, len = 46 * sinf(k * 3.14159f), start = 32 + 20 * k;
    for (int i = 0; i < 12; i++) {
      float a = i * 6.28318f / 12 + 0.13f;
      int x0 = cx + (int)(cosf(a) * start), y0 = cy + (int)(sinf(a) * start);
      int x1 = cx + (int)(cosf(a) * (start + len)), y1 = cy + (int)(sinf(a) * (start + len));
      uint16_t c = i % 2 ? UI_WHITE : gold;
      gLine(x0, y0, x1, y1, c);
      gLine(x0 + 1, y0, x1 + 1, y1, c);
      gLine(x0, y0 + 1, x1, y1 + 1, c);
    }
  }
  if (t > 250 && t < 3000) {  // sparkles, each on its own beat
    for (int i = 0; i < 6; i++) {
      float a = i * 6.28318f / 6 + 0.5f;
      int d = 52 + (i % 2) * 18;
      uint32_t beat = (t + i * 230) % 900;
      int sz = beat < 300 ? 13 * beat / 300 : beat < 600 ? 13 * (600 - beat) / 300 : 0;
      drawSparkle(cx + (int)(cosf(a) * d), cy + (int)(sinf(a) * d * 0.8f), sz);
    }
  }
}

// A miss flies on the way it was thrown, off into the distance (Fedor, 2026-11-19: it dropped to the bottom of the
// screen; "it should appear to fly away into the distance ... get smaller and smaller until you cant see it"): on up
// the screen from where it passed the Pokemon, at the throw's speed at first, its size falling steadily to nothing
// and its speed with the size squared, as a thing going away does; still spinning
#define CATCH_MISS_FLY_MS 1100
void catchMissBall(uint32_t now) {
  uint32_t t = now - bPhaseT;
  if (t >= CATCH_MISS_FLY_MS) return;
  float g = 1 - t / (float)CATCH_MISS_FLY_MS;  // its size against the throw's end (2x), 1 down to 0
  if (g < 0.1f) return;                       // a speck: gone
  int ringY = catchRingY();
  float vy = (360 - ringY) / 1500.0f;  // the throw's speed up the screen (renderCatch(): 360 to the rings in 1.5 s)
  float y = ringY - vy * CATCH_MISS_FLY_MS / 3 * (1 - g * g * g);  // (the speed vy g^2, added up)
  float spin = (1500 + t) * CATCH_SPIN_DEG_MS, step = 1 / g;  // cells of 2 px, each 1/g of its pixels: 2g times its size
  if (v2Throw) v2SpecialBallTurned(2, spin, bBallX, y, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f, step);
  else drawMapTurnedStep(SPR_HOME_BALL, HOME_ICON_N, 2, step, spin, bBallX, y, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
}

void renderCatch() {
  uint32_t now = millis();
  v2BattleScene(bZone, false, BTL_FOE_X, BTL_FOE_GROUND, BTL_ME_X, BTL_ME_GROUND);  // V2: the scene, no bases
  bool held = bPhase == BP_SHAKE || bPhase == BP_CAUGHT;  // in the ball, where it landed
  float foeX = held ? bCatchX : battleFoeSway(now);
  bFoeX = foeX;
  uint16_t soil = battleSoil();
  if (bPhase == BP_MISS) catchMissBall(now);  // gone past it, so behind it
  if (bPhase == BP_BROKE) {  // out of the ball and off it runs
    uint32_t t = now - bPhaseT;
    int dir = bCatchX < CX ? -1 : 1;
    int x = (int)bCatchX + dir * (int)(t > 400 ? (t - 400) * 0.25f : 0);
    uint8_t act = dir > 0 ? PMD_WALKR : PMD_WALKL;
    drawPmdActM(wildPmd, wildPmd.has(act) && t > 400 ? act : PMD_IDLE, x, CATCH_GROUND_Y, t, true, false, 3);
  } else if (bPhase != BP_CAUGHT && bPhase != BP_FLED && bPhase != BP_SHAKE) {
    // running, facing the way it goes, with its shadow and a little dust kicked up behind
    int dir = battleFoeDir(now);
    uint8_t act = dir > 0 ? PMD_WALKR : PMD_WALKL;
    if (!wildPmd.has(act)) act = PMD_IDLE;
    int fx = (int)foeX;
    v2PetShadow(fx, CATCH_GROUND_Y, 28);
    float speed = battleFoeSpeed(now);  // slows to turn at each end
    if (speed > 0.35f) {
      uint16_t dust = lerp565(soil, UI_WHITE, 9, 16);
      for (int i = 0; i < 3; i++) {
        uint32_t age = (now + i * 120) % 360;  // each puff lives 360 ms
        gFillCircle(fx - dir * (22 + (int)age / 12), CATCH_GROUND_Y - 3 - (int)age / 60, 2 + age / 120, dust);
      }
    }
    drawPmdActM(wildPmd, act, fx, CATCH_GROUND_Y, (uint32_t)((now - bPhaseT) * CATCH_RUN_MS / bRunMs), true, false, 3);  // quicker steps for the quick ones
    if (bPhase == BP_AIM || bPhase == BP_THROW) drawCatchRings(fx);
  }
  int ballGround = CATCH_GROUND_Y - 51 + V2_BALL_LOWER;  // V2: it lands lower, in front of where it stood (master_v2.h)
  if (bPhase == BP_THROW) {
    float k = (now - bBallT) / 1500.0f;
    if (k > 1) k = 1;
    int y = 360 - (int)((360 - catchRingY()) * k), s = k < 0.5f ? 3 : 2;  // moves away, to the rings
    float spin = (now - bBallT) * CATCH_SPIN_DEG_MS;  // spinning all the way there
    if (v2Throw) v2SpecialBallTurned(s, spin, bBallX, y, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);  // V2
    else
    drawMapTurned(SPR_HOME_BALL, HOME_ICON_N, s, spin, bBallX, y, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
  } else if (bPhase == BP_SHAKE) {  // on the ground, tipping over to one side on each count: it wants out
    uint32_t t = now - bPhaseT;
    if (t < V2_CATCH_DROP_MS) {  // V2: first it falls from where it hit to the ground where the Pokemon stood (Fedor)
      float k = t / (float)V2_CATCH_DROP_MS, top = catchRingY() + 16, yb, gy = ballGround + 51;  // its bottom: where it hit,
      if (k < 0.25f) yb = top - 28 * sinf(k * 2 * 3.14159f);  // then up off the Pokemon a little,
      else if (k < 0.8f) yb = top - 28 + (gy - top + 28) * ((k - 0.25f) / 0.55f) * ((k - 0.25f) / 0.55f);  // down,
      else yb = gy - 8 * sinf((k - 0.8f) * 5 * 3.14159f);  // and a little bounce on the ground
      float m = k < 0.8f ? k / 0.8f : 1, a0 = fmodf(1500 * CATCH_SPIN_DEG_MS, 360), a = a0 + (360 - a0) * m;  // upright on landing
      int s = k < 0.5f ? 2 : 3;
      float x = bBallX + (bCatchX - bBallX) * m, cy = yb - 8 * s;
      v2PetShadow((int)bCatchX, (int)gy, 8 + (int)(12 * m));  // its shadow on the ground, growing as it comes down
      if (v2Throw) v2SpecialBallTurned(s, a, x, cy, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
      else drawMapTurned(SPR_HOME_BALL, HOME_ICON_N, s, a, x, cy, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
    } else {
    t -= V2_CATCH_DROP_MS;
    v2PetShadow((int)bCatchX, ballGround + 51, 20);  // V2: on the ground, its shadow
    uint32_t in = t % CATCH_SHAKE_MS;
    float k = in < 420 ? sinf(in * 3.14159f / 420) : 0;  // a tip, then still until the next count
    int side = (t / CATCH_SHAKE_MS) % 2 ? 1 : -1;
    float pivotX = bCatchX + side * 3 * HOME_ICON_N / 2.0f * k * 0.35f;  // rolling a little on its edge
    if (v2Throw) v2SpecialBallTurned(3, side * CATCH_TIP_DEG * k, pivotX, ballGround + 3 * HOME_ICON_N - 3,
                                          HOME_ICON_N / 2.0f, HOME_ICON_N - 1);  // V2
    else
    drawMapTurned(SPR_HOME_BALL, HOME_ICON_N, 3, side * CATCH_TIP_DEG * k, pivotX, ballGround + 3 * HOME_ICON_N - 3,
                  HOME_ICON_N / 2.0f, HOME_ICON_N - 1);
    }
  } else if (bPhase == BP_CAUGHT) {
    v2PetShadow((int)bFoeX, ballGround + 51, 20);  // V2: its shadow
    drawCatchShine((int)bFoeX, ballGround + 27, now - bPhaseT);
    if (v2Throw) v2SpecialBall((int)bFoeX - 27, ballGround, 3);  // V2
    else
    drawMap(SPR_HOME_BALL, HOME_ICON_N, (int)bFoeX - 27, ballGround, 3, false);
  }

  gV2LineBox = true;  // V2: no band; the lines go in text boxes
  gfx->setTextColor(UI_INK);
  setSize(2);
  char b[48];
  switch (bPhase) {
    case BP_AIM:
      v2PickDraw(bBalls);  // V2: the hint in the sky, THROW and the balls to choose from (master_v2.h)
      break;
    case BP_THROW:
      battleCenterLine(T(S_TILT_HINT), 380);
      break;
    case BP_MISS:
      catchBanner(T(S_MISSED), C565(0xb8, 0x2e, 0x2a));
      drawMap(SPR_HOME_BALL, HOME_ICON_N, CX - 18, 398, 2, false);  // the ones left
      drawCountBadge(CX + 18, 402, bBalls);
      break;
    case BP_SHAKE: {  // the count to three, big
      uint32_t t = millis() - bPhaseT;
      if (t < V2_CATCH_DROP_MS) break;  // V2: no count until the ball has landed
      t -= V2_CATCH_DROP_MS;
      uint8_t n = t / CATCH_SHAKE_MS + 1;
      if (n > CATCH_SHAKES) n = CATCH_SHAKES;
      char c[8];
      snprintf(c, sizeof(c), n == 1 ? "1" : n == 2 ? "1  2" : "1  2  3");
      setSize(4);
      {
        int w = textW(c, 4) + 36;
        v2Panel(CX - w / 2, 352, CX + w / 2, 410, 10);
      }
      setSize(4);  // V2: size 4, crisp on the Knomi (5 was soft)
      setCur(centerX(c, 4), 366);
      printT(c);
      setSize(2);
      break;
    }
    case BP_BROKE:
      snprintf(b, sizeof(b), T(S_GOT_AWAY_FMT), dexName(bFoe.dex));
      snprintf(b, sizeof(b), T(S_BROKE_FREE_FMT), dexName(bFoe.dex));  // V2: "broke free!", as high as the hint
      catchBannerAt(b, C565(0x55, 0x55, 0x60), V2_HINT_Y - 7, 3);
      break;
    case BP_FLED:
      snprintf(b, sizeof(b), T(S_FLED_FMT), dexName(bFoe.dex));
      catchBanner(b, C565(0x55, 0x55, 0x60));
      break;
    default: break;
  }
  gV2LineBox = false;
  gfx->flush();
}

// a few words centred and wrapped over up to two lines; returns the y under them
int centerWrapped(const char *p, int y, int maxChars) {
  char line[48];
  for (int i = 0; *p && i < 2; i++, y += 24) {
    int skip, n = wrapNext(p, maxChars, skip);
    snprintf(line, sizeof(line), "%.*s", n, p);
    setCur(centerX(line, 2), y);
    printT(line);
    p += skip;
  }
  return y;
}

// after the catch, on its own screen: the Pokemon, its stars, and what that means for the one you had
// (new: added; better: it takes the weaker one's place; the same or worse: it goes back to the wild)
#define RESULT_ART_TOP 116
#define RESULT_ART_BOTTOM 236
#define RESULT_LINE_Y 292
void renderCatchResult() {
  gfx->fillScreen(UI_BG_DAY);  // to the edge: no black ring
  char b[48];
  snprintf(b, sizeof(b), T(S_CAUGHT_FMT), dexName(bFoe.dex));
  v2CaughtBack(b);  // V2: a gold burst, the news on a red ribbon

  int top, bottom, left, right;
  if (pmdBoxAll(wildPmd, PMD_IDLE, top, bottom, left, right)) {  // as big as it fits, centred in its box
    int boxH = RESULT_ART_BOTTOM - RESULT_ART_TOP;
    uint8_t s = pmdFitScaleAll(wildPmd, PMD_IDLE, 220, boxH, 5);
    const PmdAct &a = wildPmd.acts[PMD_IDLE];
    int base = a.base ? a.base : a.h;
    int down = (bottom + 1 - base) * s;  // standing just over its stars
    gPmdForceScale = s;
    drawPmdActM(wildPmd, PMD_IDLE, CX, RESULT_ART_BOTTOM - (down > 0 ? down : 0), millis(), true, false, 8);
    gPmdForceScale = 0;
  }
  v2CaughtStars(bCatchStars, bCatchResult == CR_NEW ? 1 : 2);  // V2: pixel stars, sparkles, the lines' panel

  setSize(2);
  if (bCatchResult == CR_NEW) {
    gfx->setTextColor(C565(0x1e, 0x7d, 0x3c));
    centerWrapped(T(S_BTL_NEWDEX), RESULT_LINE_Y, 30);
  } else if (bCatchResult == CR_BETTER) {
    lineWithStars(T(S_STARS_BETTER), bCatchYours, RESULT_LINE_Y, UI_INK);
    gfx->setTextColor(C565(0x1e, 0x7d, 0x3c));
    centerWrapped(T(S_STARS_REPLACES), RESULT_LINE_Y + 28, 30);
  } else {
    lineWithStars(T(bCatchYours > bCatchStars ? S_STARS_YOURS_BETTER : S_STARS_SAME), bCatchYours, RESULT_LINE_Y, UI_INK);
    gfx->setTextColor(C565(0x55, 0x55, 0x60));
    centerWrapped(T(S_STARS_TO_WILD), RESULT_LINE_Y + 28, 30);
  }
  gfx->setTextColor(UI_INK);
  drawCloseButton();
  gfx->flush();
}

// ---------- attack effects ----------
// A little of the move's element: a few on their way during the lunge for the moves that fly
// (fire, water, leaves, ice, sparks, the mind), then a small burst on the target as it lands.
static const uint16_t FX_WHITE = 0xFFFF, FX_YELLOW = 0xFECB, FX_ORANGE = 0xF427, FX_BLUE = 0x4C98,
                      FX_LIGHT_BLUE = 0x7E3D, FX_GREEN = 0x5DCD, FX_DARK_GREEN = 0x3C49, FX_ICE = 0xBF7F,
                      FX_PURPLE = 0x8A73, FX_PINK = 0xF454, FX_BROWN = 0x7AA6, FX_TAN = 0xB3C8;

static bool fxFlies(uint8_t ty) {
  return ty == TY_FIRE || ty == TY_WATER || ty == TY_GRASS || ty == TY_ICE || ty == TY_ELECTRIC ||
         ty == TY_PSYCHIC || ty == TY_POISON || ty == TY_GHOST || ty == TY_DRAGON;
}

#define FX_SIZE 3  // how big the pieces are, in halves: 3 = one and a half times the first size

// one piece of the element at (x, y); i tells the pieces apart, k is its age 0..1
static void fxPiece(uint8_t ty, int x, int y, int i, float k) {
  int r = (int)((5 - 2 * k) * FX_SIZE / 2);
  const int u = FX_SIZE;  // the other sizes, in halves too
  switch (ty) {
    case TY_FIRE:
    case TY_DRAGON: {  // a flame: round below, pointed above
      uint16_t out = ty == TY_FIRE ? FX_ORANGE : FX_PURPLE, in = ty == TY_FIRE ? FX_YELLOW : FX_PINK;
      gFillCircle(x, y, r + 1, out);
      gTri(x - r - 1, y, x + r + 1, y, x, y - 3 * r - 2, out);
      gFillCircle(x, y + 1, r - 2 > 0 ? r - 2 : 1, in);
      break;
    }
    case TY_WATER:  // a drop with a glint
      gFillCircle(x, y, r, i % 2 ? FX_BLUE : FX_LIGHT_BLUE);
      gRect(x - 1, y - r + 1, 2, 2, FX_WHITE);
      break;
    case TY_GRASS: {  // a leaf, turning as it goes
      int dx = ((i + (int)(k * 6)) % 2 ? 3 : -3) * u / 2;
      gFillCircle(x - dx / 2, y, 3 * u / 2, FX_GREEN);
      gFillCircle(x + dx / 2, y - 1, 3 * u / 2, FX_GREEN);
      gLine(x - dx, y + 1, x + dx, y - 2, FX_DARK_GREEN);
      break;
    }
    case TY_BUG:
      gFillCircle(x, y, 2 * u / 2, i % 2 ? FX_GREEN : FX_DARK_GREEN);
      break;
    case TY_ELECTRIC: {  // a short zigzag spark
      if ((millis() / 70 + i) % 3 == 0) break;  // they flicker
      int z = (i % 2 ? 5 : -5) * u / 2, h = 10 * u / 2, m = 3 * u / 2;
      for (int o = -1; o <= 2; o++) {  // thick, with a dark edge, so it shows against a light sky
        uint16_t c = o == 2 ? FX_ORANGE : FX_YELLOW;
        gLine(x + o, y - h, x + z + o, y - m, c);
        gLine(x + z + o, y - m, x - z + o, y + m, c);
        gLine(x - z + o, y + m, x + o, y + h, c);
      }
      gLine(x, y - h, x + z, y - m, FX_WHITE);
      break;
    }
    case TY_ICE:  // a little crystal
      gTri(x - r, y, x + r, y, x, y - r - 2, FX_ICE);
      gTri(x - r, y, x + r, y, x, y + r + 2, FX_ICE);
      gRect(x, y - 1, 1, 1, FX_WHITE);
      break;
    case TY_POISON:
    case TY_GHOST:  // bubbles
      gDrawCircle(x, y, r, FX_PURPLE);
      gFillCircle(x, y, r - 2 > 0 ? r - 2 : 1, ty == TY_POISON ? 0xC2F0 : 0x6AD3);
      break;
    case TY_ROCK:
    case TY_GROUND:  // pebbles
      gFillRR(x - 3 * u / 2, y - 3 * u / 2, 7 * u / 2, 6 * u / 2, 3, i % 2 ? FX_BROWN : FX_TAN);
      break;
    case TY_FLYING:  // a gust
      gRect(x - 8 * u / 2, y, 16 * u / 2, 2, FX_WHITE);
      gRect(x - 4 * u / 2, y + 3 * u / 2, 10 * u / 2, 2, FX_WHITE);
      break;
    default:  // NORMAL, FIGHTING, PSYCHIC on its way: an impact star
      gLine(x - r - 2, y, x + r + 2, y, i % 2 ? FX_WHITE : FX_YELLOW);
      gLine(x, y - r - 2, x, y + r + 2, i % 2 ? FX_WHITE : FX_YELLOW);
      gLine(x - r, y - r, x + r, y + r, FX_WHITE);
      break;
  }
}

// the burst on the target: k 0..1 over the hit
static void fxBurst(uint8_t ty, int cx, int cy, float k) {
  if (ty == TY_PSYCHIC) {  // the mind: rings spreading out
    for (int j = 0; j < 3; j++) {
      float kk = k * 1.4f - j * 0.2f;
      if (kk <= 0 || kk >= 1) continue;
      int rr = (8 + (int)(44 * kk)) * FX_SIZE / 2;
      gDrawCircle(cx, cy, rr, FX_PINK);
      gDrawCircle(cx, cy, rr + 1, FX_PINK);
    }
    return;
  }
  const int n = 8;
  for (int i = 0; i < n; i++) {
    float a = i * 6.28318f / n + 0.4f;
    float dist = (10 + 40 * k) * FX_SIZE / 2;
    int x = cx + (int)(cosf(a) * dist), y = cy + (int)(sinf(a) * dist * 0.75f);
    switch (ty) {
      case TY_FIRE: case TY_DRAGON: case TY_POISON: case TY_GHOST:
        y -= (int)(26 * k) * FX_SIZE / 2;  // they rise
        break;
      case TY_WATER: case TY_GRASS:
        y += ((int)(38 * k * k) - 8) * FX_SIZE / 2;  // thrown out, then they fall
        if (ty == TY_GRASS) x += (int)(6 * sinf(k * 9 + i));
        break;
      case TY_ROCK: case TY_GROUND:  // dropped on it from above
        x = cx + (i - n / 2) * 11 * FX_SIZE / 2;
        y = cy - 70 + (int)(80 * k * k) + (i % 3) * 6;
        break;
      case TY_ELECTRIC:
        dist = (14 + 20 * k) * FX_SIZE / 2;
        x = cx + (int)(cosf(a) * dist);
        y = cy + (int)(sinf(a) * dist);
        break;
      default: break;
    }
    fxPiece(ty, x, y, i, k);
  }
}

// the move being made right now, if any: its effect for this frame
void drawMoveFx(int meX, int meY, int foeX, int foeY) {
  if (bPhase != BP_ATTACK && bPhase != BP_HIT) return;
  bool mine = bTurn[bStep].mine;
  uint8_t ty = MOVE_TBL[(mine ? bMeMoves : bFoeMoves).ids[bTurn[bStep].move]].type;
  int ax = mine ? meX : foeX, ay = mine ? meY : foeY, tx = mine ? foeX : meX, ty_ = mine ? foeY : meY;
  uint32_t t = millis() - bPhaseT;
  if (bPhase == BP_ATTACK) {
    if (t < 420 || !fxFlies(ty)) return;
    float k = (t - 420) / 380.0f;
    for (int j = 0; j < 3; j++) {  // a few on their way
      float kk = k - j * 0.14f;
      if (kk < 0 || kk > 1) continue;
      fxPiece(ty == TY_PSYCHIC ? TY_NORMAL : ty, ax + (int)((tx - ax) * kk), ay + (int)((ty_ - ay) * kk) - (int)(18 * sinf(kk * 3.14159f)), j, 0);
    }
    return;
  }
  if (bLastEff == 0 || t > 700) return;  // no effect on an immune target
  fxBurst(ty, tx, ty_, t / 700.0f);
}

void renderBattle() {
  if (pet.ceremony) { closeBattle(); return; }  // the farewell takes priority
  battleStep();
  if (!battleOpen) return;

  if (bPhase == BP_RESULT) {
    renderCatchResult();
    return;
  }
  if (bPhase >= BP_AIM) {
    renderCatch();
    return;
  }
  v2BattleScene(bTower ? V2_ZONE_TOWER + towerHall() : bZone, bPhase != BP_TIRED, BTL_FOE_X, BTL_FOE_GROUND, BTL_ME_X, BTL_ME_GROUND);  // V2: with the two bases (Knomi Tower: its hall)
  bool tired = bPhase == BP_TIRED;
  if (!tired) {
    // the on-screen HP chases the real one
    bShownMe += (bMe.hp - bShownMe) * 0.28f;
    bShownFoe += (bFoe.hp - bShownFoe) * 0.28f;
    drawBattleFighter(wildPmd, false, BTL_FOE_X, BTL_FOE_GROUND + v2BtlBobFoe, 3);  // (V2: riding its base's bob)
    // (V2: in Knomi Tower, whoever of your team fights)
    drawBattleFighter(towerMePmd(pmd), true, BTL_ME_X, BTL_ME_GROUND + v2BtlBobMe, 4);
    drawMoveFx(BTL_ME_X, (BTL_ME_GROUND + pmdTopY(towerMePmd(pmd), BTL_ME_GROUND, 4)) / 2 + v2BtlBobMe,
               BTL_FOE_X, (BTL_FOE_GROUND + pmdTopY(wildPmd, BTL_FOE_GROUND, 3)) / 2 + v2BtlBobFoe);
    drawBattlePanel(72, 64, bFoe, bShownFoe, false);
    drawBattlePanel(226, 256, bMe, bShownMe, true);
  } else {
    drawPmdAct(pet.sleeping && pmd.has(PMD_SLEEP) ? PMD_SLEEP : PMD_IDLE, CX, 300, millis(), true, false, 4);
  }

  gV2LineBox = bPhase != BP_CHOOSE;  // V2: no band; the lines go in text boxes (not RUN's, on its button)
  gfx->setTextColor(UI_INK);
  setSize(2);
  char b[48];
  switch (bPhase) {
    case BP_TIRED: battleCenterLine(T(S_BTL_TIRED), 380); break;
    case BP_INTRO:
      if (bPvp) snprintf(b, sizeof(b), "VS %s!", buddyName());
      else if (bTower) snprintf(b, sizeof(b), "%s!", dexName(bFoe.dex));  // V2: the floor's guardian
      else snprintf(b, sizeof(b), T(bFoeShiny ? S_SHINY_WILD_FMT : S_BTL_WILD), dexName(bFoe.dex));
      battleCenterLine(b, 380);
      break;
    case BP_LEARNED:
      snprintf(b, sizeof(b), T(S_BTL_LEARNED), MOVE_TBL[bLearned].name);
      battleCenterLine(b, 380);
      break;
    case BP_CHOOSE:
      for (uint8_t i = 0; i < bMeMoves.count; i++) {
        BtlMove m = MOVE_TBL[bMeMoves.ids[i]];
        int x0, x1;
        battleMoveRect(i, x0, x1);
        v2Button(x0, 346, x1 - x0, 40, TYPE_ACCENT[m.type]);
        gfx->setTextColor(UI_WHITE);
        setCur((x0 + x1) / 2 - (int)strlen(m.name) * 6, 359);
        printT(m.name);
      }
      if (bRunFailed) {  // stays for the rest of the fight, in place of RUN
        const char *s = T(S_BTL_NO_ESCAPE);
        int w = textW(s, 2) + 24;
        v2Button(CX - w / 2, 394, w, 38, UI_BAR_BAD);
        gfx->setTextColor(UI_WHITE);
        battleCenterLine(s, 406);
      } else {
        v2Button(160, 394, 146, 38, C565(0x8e, 0x8c, 0x96));  // grey, as a way out
        gfx->setTextColor(UI_WHITE);
        battleCenterLine(T(S_BTL_RUN), 406);
      }
      break;
    case BP_ATTACK:
    case BP_HIT: {
      const BtlFighter &a = bTurn[bStep].mine ? bMe : bFoe;
      snprintf(b, sizeof(b), "%s: %s!", v2BtlName(a), MOVE_TBL[(bTurn[bStep].mine ? bMeMoves : bFoeMoves).ids[bTurn[bStep].move]].name);
      battleCenterLine(b, 380);
      break;
    }
    case BP_EFFECT:
      battleCenterLine(T(bLastEff == 0 ? S_BTL_IMMUNE : (bLastEff > 2 ? S_BTL_SUPER : S_BTL_WEAK)), 380);
      break;
    case BP_WAIT: battleCenterLine(T(S_BUDDY_WAITING), 380); break;
    case BP_RAN:
      if (bPvpGone) {
        snprintf(b, sizeof(b), T(S_BUDDY_LEFT_FMT), buddyName());
        battleCenterLine(b, 380);
      } else {
        battleCenterLine(T(S_BTL_RAN), 380);
      }
      break;
    case BP_FOE_RAN:
      snprintf(b, sizeof(b), T(S_FOE_RAN_FMT), dexName(bFoe.dex));
      battleCenterLine(b, 380);
      break;
    case BP_END: {
      if (bWon) {  // the foe fainted: said as when yours does, in green
        gfx->setTextColor(UI_BAR_OK);
        snprintf(b, sizeof(b), T(S_BTL_LOST), dexName(bFoe.dex));
        battleCenterLine(b, 352);
      } else {
        snprintf(b, sizeof(b), T(S_BTL_LOST), v2BtlName(bMe));
        battleCenterLine(b, 352);
      }
      if (!bPvp && bGain) {  // no training between friends, nor from a loss; nothing when it's maxed
        gfx->setTextColor(UI_BAR_BAD);
        snprintf(b, sizeof(b), T(S_STR_GAIN_FMT), bGain);
        battleCenterLine(b, 380);
      }
      if (!bPvp && bWon) v2MasterEnd(millis() - bPhaseT);  // V2: the balls' bars, or the one it earned (a loss: none)
      break;
    }
  }
  gV2LineBox = false;
  gfx->flush();
}


// your Pokemon's home: the biome of its species, as on the main screen
uint8_t homeBiome() {
  uint8_t b = pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome;
  return b < 6 ? b : 0;
}

// the ground the fighters stand on: the zone's, or home's
uint16_t battleSoil() {
  if (zoneBg) return ZONE_GROUND[bZone];
  uint16_t soil = BIOME_SOIL[homeBiome()];
  if (sceneHour() < 6 || sceneHour() >= 20) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), 9, 16);
  return soil;
}

// Berry Drop's woods: two tall trees frame the screen, their leafy tops meet over the corners with
// berries growing in them and vines hanging down, and a treeline behind. The middle of the sky stays
// open for the score, and the falling berry has plain sky behind it most of the way.
void drawCatchScene() {
  v2TiltScene();  // V2: the clearing between two big trees, in the 8-bit style
}

// Volley Ball's court, from above: your half, the net along the top where the ball crosses to
// your buddy's screen, the side lines where it bounces and the attack line.
void drawCourtScene() {
  v2CourtScene();  // V2: the mown court, the net's tape on VB_TOP
}

void renderGame() {
  // no fillScreen(BLACK): drawGameScene covers the full 466x466. If the
  // previous flush's DMA is still reading the buffer, it will see valid content (not
  // half-painted black), which was the flicker at 25 fps.
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;

  if (gameOverUntil) {
    drawCatchScene();
    // V2: the result in a panel over the dimmed clearing
    char big[24];
    char rec[24];
    snprintf(big, sizeof(big), T(S_SCORE_FMT), gameScore);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.gameHi);
    v2GameResult(gameLabel(0), nullptr, big, gameNewHi && gameScore > 0, rec, gameScore >= 10 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
    gfx->flush();
    return;
  }

  drawCatchScene();
  if (!introPaused()) stepGame();  // under its card the game waits

  // score, record and lives
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", gameScore);
  surfText(buf, 4, 30, UI_WHITE);  // V2: white with a shadow, over the leaves and the sky
  gfx->setTextColor(ink);
  // 24 and not 12: in Japanese "きろく %u" is 10 bytes before the number and the
  // record was cut to its first digit ("きろく 2" with 219). The sizes of
  // the text buffers are watched by TestBuffersDeTexto in test/test_tools.py.
  char rec[24];
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.gameHi);
  setSize(2);
  setCur(centerX(rec, 2), 76);
  printT(rec);
  for (int i = 0; i < 3; i++) v2LifeHeart(CX + (i - 1) * 28, 104, i < 3 - gameMisses);  // V2: three hearts, centred

  if (pmd.loaded) {
    uint8_t act = gamePetVX > 0.1f ? PMD_WALKR : gamePetVX < -0.1f ? PMD_WALKL : PMD_IDLE;
    if (!pmd.has(act)) act = PMD_IDLE;
    drawPmdAct(act, (int)gamePetX, 394, millis(), true, false, 3);
  } else if (mon.loaded) {
    int s = (mon.h * 2 > 130) ? 1 : 2;
    int w = mon.w * s, h = mon.h * s;
    uint16_t fm = mon.frameMs ? mon.frameMs : 100;
    uint16_t fi = (millis() / fm) % mon.frames;
    const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
    int px = (int)gamePetX - w / 2, py = 394 - h;
    for (int r = 0; r < mon.h; r++) {
      const uint8_t *row = fr + r * mon.w;
      forRuns(mon.w, [&](int c) { return indexedKey(row[c], false); },
              [&](int c0, int len, int k) { gRect(px + c0 * s, py + r * s, len * s, s, mon.pal[k]); });
    }
  }

  // impact ring that expands and fades (soft hit feedback)
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 260) {
    int rad = 22 + (int)(ht / 6);
    gDrawCircle((int)hitX, (int)hitY, rad, C565(0xff, 0xe7, 0x9f));
    gDrawCircle((int)hitX, (int)hitY, rad - 2, C565(0xff, 0xd9, 0x8a));
  }

  // the berry, one of the three from the food menu, slowly turning as it falls
  static const char *const *const BERRY[3] = { SPR_HOME_FOOD, SPR_BERRY_ORAN, SPR_BERRY_PINAP };
  drawMapTurned(BERRY[ballKind], HOME_ICON_N, 3, (millis() - ballSpawnT) * TC_SPIN_DEG_MS * ballSpin, ballX, ballY,
                HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
  if (millis() - gameStartT < 3000) {
    gfx->setTextColor(ink);
    setSize(2);
    setCur(centerX(T(S_TILT_HINT), 2), 136);
    printT(T(S_TILT_HINT));
  }

  drawIntroCard();  // its how-to-play card, while it is up
  gfx->flush();
}

// ---------- dungeon dive ----------

void startDungeon() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || !pmd.loaded) { sfxPlay(SFX_DENY); return; }
  BtlFighter me = petFighter(btlCapLevel(pet.level()));
  partyBoostFighter(me);
  dnStart(dn, me, esp_random());
  dungeonOpen = true;
  dnBot = dnNewHi = dnHeld = dnTouchWalked = false;
  dnOverT = dnStepT = dnHurtT = dnHitT = 0;
  dnBagOpen = dnTaught = false;
  dnBagSel = dnUsedKind = dnGotKind = -1;
  dnUseT = dnGotT = dnMsgT = dnHintT = 0;
  dnCamX = dn.x;
  dnCamY = dn.y;
  uint8_t fit = pmdFitScale(pmd, PMD_IDLE, 76, 76);
  dnScale = fit > 3 ? 3 : fit;
}

void closeDungeon() { dungeonOpen = false; dnBot = false; dnBagOpen = false; introCard = -1; }

// a line of the dungeon's own under it for a while (a find picked up, the bag full, one used)
static void dnSay(const char *s) {
  strlcpy(dnMsg, s, sizeof(dnMsg));
  dnMsgT = millis();
  dnHintT = 0;
}

void dungeonAfterStep() {
  uint32_t now = millis();
  dnStepT = now;
  for (uint8_t i = 0; i < dn.hitCount; i++) {
    if (dn.hits[i].mine) dnHitT = now;
    else dnHurtT = now;
    if (dn.hits[i].dmg) sfxPlay(SFX_PLAY);
  }
  if (dn.got >= 0) {  // in the bag: its panel says what it does; the first of a game, where the bag is, after
    dnGotKind = dn.got;
    dnGotT = now;
    dnHintT = dnTaught ? 0 : now + 900;
    dnTaught = true;
    sfxPlay(SFX_TAP);
  } else if (dn.full >= 0) {
    dnSay(T(S_DN_FULL));
    sfxPlay(SFX_DENY);
  }
  if (dn.descended) {
    sfxPlay(SFX_LEVEL);
    dnCamX = dn.x;  // new floor: no camera trip across the whole map
    dnCamY = dn.y;
  }
  if (dn.dead) {
    dnNewHi = dn.floor > pet.dungeonHi;
    pet.dungeonResult(dn.floor);  // the reward and record only on a real fall
    scoreReport(3);  // V2: the leaderboard
    sfxPlay(dnNewHi ? SFX_MEDAL : SFX_DENY);
    dnOverT = now;
    Serial.printf("dungeon: B%uF, %u KO\n", dn.floor, dn.kos);
  }
}

// uses what's in the bag at slot (dungeon.h dnUse()): its rings and its line, or a buzz if it would do nothing now.
// The bag closes once one's used.
void dungeonUse(uint8_t slot) {
  if (slot >= dn.bagN) return;
  uint8_t k = dn.bag[slot];
  if (dnUse(dn, slot) != DN_USED) {
    dnSay(T(S_DN_NOT_NOW));
    sfxPlay(SFX_DENY);
    return;
  }
  static const StrId SAID[DN_KINDS] = { S_DN_BERRY, S_DN_POWER, S_DN_WAY, S_DN_REPEL, S_DN_FAST };
  dnSay(T(SAID[k]));
  dnUsedKind = k;
  dnUseT = millis();
  dnGotT = 0;  // (its panel, if it was still up)
  dnBagOpen = false;
  dnBagSel = -1;
  sfxPlay(k == DN_ORAN ? SFX_TAP : SFX_LEVEL);
}

// the Knomi's button (Space on a computer): opens the bag on its first slot; again, uses the one picked
void dungeonButton() {
  if (introUp() || dnOverT || dn.dead) return;
  if (!dnBagOpen) {
    dnBagOpen = true;
    dnBagSel = 0;
    sfxPlay(SFX_TAP);
  } else if (dnBagSel >= 0 && dnBagSel < dn.bagN) {
    dungeonUse(dnBagSel);
  } else {
    dnBagOpen = false;
    sfxPlay(SFX_TAP);
  }
}

// a touch on your Pokemon: it opens the bag (no button for it: Fedor, 2026-12-01, "the backpack just being a tap on
// your pokemon and no buttons")
bool dungeonOnBag(int16_t x, int16_t y) {
  int dx = x - CX, dy = y - CY;
  return dx * dx + dy * dy < DN_TOUCH_MID * DN_TOUCH_MID;
}

// a tap that didn't walk as it touched (dungeonHold()): on your Pokemon, the bag; while it's open, a tap on one of its
// slots uses that one, and anywhere else closes it; at the end, its buttons. Otherwise a step toward it.
void dungeonTap(int16_t x, int16_t y) {
  if (dnOverT) {
    if (millis() - dnOverT > 800) {
      closeDungeon();
      gameEndToMenu(3);
    }
    return;
  }
  int dx = x - CX, dy = y - CY;
  if (dnBagOpen) {
    int slot = v2DnSlotAt(x, y);
    if (slot >= 0) {
      if (slot < dn.bagN) dungeonUse(slot);
      return;
    }
    if (slot == -2) return;  // the panel, between its slots
    dnBagOpen = false;
    dnBagSel = -1;
    sfxPlay(SFX_TAP);
    return;
  }
  if (dungeonOnBag(x, y)) {
    if (dn.dead) return;
    dnBagOpen = true;
    dnBagSel = -1;
    sfxPlay(SFX_TAP);
    return;
  }
  int8_t sx, sy;
  if (dnTouchDir(dx, dy, 0, 0, sx, sy) && dnStep(dn, sx, sy)) dungeonAfterStep();
}

// A finger on the dungeon walks you (Fedor, 2026-12-12: quick taps on the Knomi missed their way, so hold one down
// instead): a step toward it as it touches, then, held, another after DN_HOLD_FIRST ms and on every DN_HOLD_EVERY,
// each toward where the finger is now, so sliding it around your Pokemon turns you. On your Pokemon it waits (a tap
// there, the bag). A new floor, a pause first, to see it. down: the finger just touched. Not under the game's card,
// with the bag open, at the end, nor for a touch that only woke the screen.
#define DN_HOLD_FIRST 300
#define DN_HOLD_EVERY 230
#define DN_HOLD_FLOOR 700
void dungeonHold(bool down) {
  if (down) {
    dnHoldT = millis();
    dnHoldWait = 0;
    dnHoldDx = dnHoldDy = 0;
  }
  if (introUp() || swallowGesture || dnOverT || dn.dead || dnBagOpen) return;
  uint32_t now = millis();
  if (!down && (now - dnHoldT < dnHoldWait || now - dnHoldT < DN_HOLD_EVERY)) return;
  int8_t sx, sy;
  if (!dnTouchDir(tXl - CX, tYl - CY, dnHoldDx, dnHoldDy, sx, sy)) return;  // on your Pokemon: it waits
  dnHoldT = now;
  dnHoldDx = sx;
  dnHoldDy = sy;
  dnHoldWait = dnTouchWalked ? DN_HOLD_EVERY : DN_HOLD_FIRST;
  // (a finger that rested where it touched walks: its lift doesn't swipe you out of the game, even slid up to turn. One
  // already on its way as it walks is still a swipe: up from the bottom in under a second, out.)
  if (!down && abs(tXl - tX0) < 40 && abs(tYl - tY0) < 40) dnHeld = true;
  dnTouchWalked = true;
  wakeUI();
  if (dnStep(dn, sx, sy)) {
    dungeonAfterStep();
    if (dn.descended) dnHoldWait = DN_HOLD_FLOOR;
  }
}

void dnDrawTile(int tx, int ty, int sx, int sy) {
  dnDrawTileKind(dn.map[ty][tx], ty + 1 < DN_H && dn.map[ty + 1][tx] != DN_WALL, tx, ty, sx, sy);
}

// a tile of a kind (the games menu draws a room of its own); faceBelow: a wall with floor under it
// shows its face
void dnDrawTileKind(uint8_t t, bool faceBelow, int tx, int ty, int sx, int sy) {
  v2DnTile(t, faceBelow, tx, ty, sx, sy);  // V2: flagstones, brick faces, torches
}

void renderDungeon() {
  if (pet.ceremony || !pmd.loaded) { closeDungeon(); return; }
  uint32_t now = millis();

  bool paused = introPaused();  // under its card nobody moves
  if (dnBot && !paused && !dn.dead && now - dnStepT > 200 && now - dnUseT > 200) {
    int8_t dx, dy;
    int use = dnBotUse(dn);
    if (use >= 0) dungeonUse(use);  // (it uses the finds too: the Pinap Berry at once, the others when it needs them)
    else if (dnBotDir(dn, dx, dy) && dnStep(dn, dx, dy)) dungeonAfterStep();
  }
#ifdef BOARD_HOST
  {  // the arrow keys walk: a step on the press, then on as the finger does while it's held
    static bool keyWas = false;
    static uint32_t keyT = 0;
    int8_t kx, ky;
    bool key = hostArrowDir(&kx, &ky);
    if (key && dnBagOpen && !keyWas) {  // the bag open: left and right pick a slot, up and down close it
      wakeUI();
      if (ky) dnBagOpen = false;
      else dnBagSel = dnBagSel < 0 ? 0 : (dnBagSel + kx + DN_BAG) % DN_BAG;
      sfxPlay(SFX_TAP);
    } else if (key && !dnBagOpen && !paused && !dn.dead && !dnOverT && (!keyWas || now - keyT > 230)) {
      keyT = now;
      wakeUI();
      if (dnStep(dn, kx, ky)) dungeonAfterStep();
    }
    keyWas = key;
  }
#endif

  dnCamX += (dn.x - dnCamX) * 0.45f;
  dnCamY += (dn.y - dnCamY) * 0.45f;
  if (fabsf(dn.x - dnCamX) < 0.02f) dnCamX = dn.x;
  if (fabsf(dn.y - dnCamY) < 0.02f) dnCamY = dn.y;
  int ox = CX - DN_TILE / 2 - (int)(dnCamX * DN_TILE), oy = CY - DN_TILE / 2 - (int)(dnCamY * DN_TILE);

  gfx->fillScreen(C565(0x24, 0x20, 0x2c));
  int tx0 = (0 - ox) / DN_TILE - 1, ty0 = (0 - oy) / DN_TILE - 1;
  for (int ty = ty0 < 0 ? 0 : ty0; ty < DN_H && oy + ty * DN_TILE < 466; ty++)
    for (int tx = tx0 < 0 ? 0 : tx0; tx < DN_W && ox + tx * DN_TILE < 466; tx++)
      dnDrawTile(tx, ty, ox + tx * DN_TILE, oy + ty * DN_TILE);

  // the finds (dungeon_v2.h): each its berry or item
  for (auto &f : dn.find)
    if (f.on) v2DnFloorFind(f.kind, ox + f.x * DN_TILE + DN_TILE / 2, oy + f.y * DN_TILE + DN_TILE / 2);

  for (auto &m : dn.mon) {
    if (!m.on) continue;
    int mx = ox + m.x * DN_TILE + DN_TILE / 2, my = oy + m.y * DN_TILE + DN_TILE / 2;
    if (mx < -40 || mx > 506 || my < -40 || my > 506) continue;
    if (const uint8_t *t = thumbs.get(m.f.dex)) drawThumb(t, mx - 40, my - 44, 3, false);  // its cell is 80 wide
    else gFillCircle(mx, my, 20, DEX_TBL[m.f.dex].accent);
    gRect(mx - 24, my + 26, 48, 6, UI_INK);
    int w = 46 * m.f.hp / (m.f.maxHp ? m.f.maxHp : 1);
    gRect(mx - 23, my + 27, w < 1 ? 1 : w, 4, UI_BAR_BAD);
  }

  uint8_t act = PMD_IDLE;
  if (dnOverT) act = PMD_HURT;
  else if (now - dnHurtT < 300) act = PMD_HURT;
  else if (now - dnHitT < 350) act = PMD_ATTACK;
  else if (now - dnStepT < 260) act = dn.faceX > 0 ? PMD_WALKR : PMD_WALKL;
  if (!pmd.has(act)) act = PMD_IDLE;
  const int px = ox + dn.x * DN_TILE + DN_TILE / 2, py = oy + dn.y * DN_TILE + DN_TILE / 2;  // your tile's middle
  if (!dnOverT) v2DnUnder(px, py, dn.repel);  // a Repel's steps, a ring on the floor under you (dungeon_v2.h)
  gPmdForceScale = dnScale;
  drawPmdAct(act, px, oy + dn.y * DN_TILE + DN_TILE - 4, now, true, false, 3);
  gPmdForceScale = 0;
  if (!dnOverT) v2DnOnYou(px, py, dn.faceX, dn.power, dn.fast, dn.bagN);  // a Candy's lines, a Razz Berry's pips, the bag
  if (now - dnStepT < 900)  // each hit's damage rising off whoever took it
    for (uint8_t i = 0; i < dn.hitCount; i++) {
      const DnHit &h = dn.hits[i];
      if (!h.dmg) continue;
      const bool onRival = h.mine && h.mon >= 0;
      v2DnHitNumber(h.dmg, h.mine, onRival ? ox + dn.mon[h.mon].x * DN_TILE + DN_TILE / 2 : px,
                    onRival ? oy + dn.mon[h.mon].y * DN_TILE + DN_TILE / 2 : py, now - dnStepT);
    }
  if (dnUsedKind >= 0) v2DnUseRings(dnUsedKind, now - dnUseT);  // one just used
  if (dn.way && !dnOverT) v2DnWay(ox + dn.stairsX * DN_TILE + DN_TILE / 2, oy + dn.stairsY * DN_TILE + DN_TILE / 2);

  char b[48];
  v2DnHud(dn.floor, dn.me.hp, dn.me.maxHp);  // V2: the floor and the HP in one panel at the top
  if (dnGotT && !dnOverT) v2DnGot(dnGotKind, now - dnGotT);  // one just picked up: what it does
  if (dnBagOpen && !dnOverT) v2DnBag(dn.bag, dn.bagN, dnBagSel);

  // the latest thing that happened, while it can be read: a line of the finds', the bag's hint (a hit's damage rises
  // off whoever took it instead, above)
  b[0] = 0;
  if (dnMsgT && now - dnMsgT < 1400 && dnMsgT >= dnStepT) {
    strlcpy(b, dnMsg, sizeof(b));
  } else if (dnHintT && now >= dnHintT && now - dnHintT < 2600) {
    strlcpy(b, T(S_DN_TAP_HINT), sizeof(b));
  } else if (dnBagOpen) {
    strlcpy(b, T(dn.bagN ? S_DN_BAG_HINT : S_DN_BAG_EMPTY), sizeof(b));
  }
  setSize(2);
  if (b[0]) {
    int w = textW(b, 2) + 20;
    gFillRR(CX - w / 2, 390, w, 30, 8, UI_INK);
    gfx->setTextColor(UI_WHITE);
    setCur(centerX(b, 2), 397);
    printT(b);
  }

  if (dnOverT) {
    char top[44];  // V2: the result in a panel over the dimmed dungeon
    char big[12];
    char rec[24];
    snprintf(top, sizeof(top), T(S_BTL_LOST), v2MyName(dn.me.dex));
    snprintf(big, sizeof(big), "B%uF", dn.floor);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.dungeonHi);
    v2GameResult(gameLabel(3), top, big, dnNewHi, rec, dn.floor >= 5 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  }
  drawIntroCard();  // its how-to-play card, while it is up
  gfx->flush();
}

// ---------- pokerun ----------
void startRun() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || !pmd.loaded) { sfxPlay(SFX_DENY); return; }
  runStart(run, esp_random());
  runOpen = true;
  runJump = false;
  runNewHi = false;
  runOverT = 0;
  runFrames = 0;
  runLast = millis();
  uint8_t fit = pmdFitScale(pmd, PMD_IDLE, 90, 90);  // big ones must not hide what is coming
  runScale = fit > 3 ? 3 : fit;
}

void closeRun() { runOpen = false; runBot = false; introCard = -1; }

void runTap() {
  if (runOverT && millis() - runOverT > 800) {  // time to read the result
    closeRun();
    gameEndToMenu(2);
  }
}

// forest with two layers of pines that move slower than the ground
void drawForest(float dist, bool night) {
  (void)night;  // V2 grades it by the hour itself, dusk too
  v2RunScene(dist);
}

// one obstacle's pixel art (sprites.py), with the art's left edge at x and its outline on the grass:
// its map and size, and its leftmost column and bottom row inside the map
void drawRunArt(RunKind k, int x) {
  const char *const *map = SPR_RUN_ROCK;
  int n = 12, left = 1, bottom = 10;
  if (k == RUN_BUSH) map = SPR_RUN_BUSH, n = 15, bottom = 13;
  else if (k == RUN_LOG) map = SPR_RUN_LOG, n = 22, left = 2, bottom = 20;
  else if (k == RUN_STUMP) map = SPR_RUN_STUMP;
  else if (k == RUN_MUSHROOM) map = SPR_RUN_MUSHROOM, n = 13, bottom = 11;
  drawMap(map, n, x - left * RUN_ART_S, RUN_GROUND_Y + RUN_ART_S - (bottom + 1) * RUN_ART_S, RUN_ART_S, false);
}

void drawRunObstacle(const RunObstacle &o, bool night) {  // the art is the same by night, like the Pokemon
  int x = (int)o.x;
  if (o.kind == RUN_DOUBLE) {  // two rocks
    drawRunArt(RUN_ROCK, x);
    drawRunArt(RUN_ROCK, x + runObstacleW(RUN_DOUBLE) - runObstacleW(RUN_ROCK));
  } else {
    drawRunArt(o.kind, x);
  }
}

void renderRun() {
  if (pet.ceremony || !pmd.loaded) { closeRun(); return; }
  uint32_t now = millis();

  if (introPaused()) {
    runLast = now;  // under its card the run waits
  } else if (!run.dead) {
    bool jump = runJump || (runBot && runBotWantsJump(run));
    runJump = false;
    runStep(run, (now - runLast) / 1000.0f, jump);
    runLast = now;
    runFrames++;
    if (run.jumped) sfxPlay(SFX_TAP);
    if (run.dead) {
      uint16_t secs = (uint16_t)run.t;
      runNewHi = secs > pet.runHi;
      pet.runResult(secs);  // the reward and record only when it really ends
      scoreReport(2);  // V2: the leaderboard
      sfxPlay(runNewHi ? SFX_MEDAL : SFX_DENY);
      runOverT = millis();
      Serial.printf("pokerun: %u s, %lu frames\n", secs, (unsigned long)runFrames);
    }
  }

  int hh = sceneHour();
  bool night = hh < 6 || hh >= 20;
  drawForest(run.dist, night);
  for (auto &o : run.ob)
    if (o.on) drawRunObstacle(o, night);

  uint8_t act = PMD_WALKR;
  if (run.dead) act = PMD_HURT;
  if (!pmd.has(act)) act = PMD_IDLE;
  gPmdForceScale = runScale;
  drawPmdAct(act, RUN_PET_X, RUN_GROUND_Y + 2 - (int)run.h, now, true, false, 3);
  gPmdForceScale = 0;

  uint16_t ink = night ? UI_WHITE : UI_INK;
  char b[24];
  snprintf(b, sizeof(b), "%us", (unsigned)run.t);
  gfx->setTextColor(ink);
  if (runOverT) {  // V2: the result in a panel over the dimmed run
    char rec[24];
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.runHi);
    v2GameResult(gameLabel(2), nullptr, b, runNewHi, rec, run.t >= 30 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  } else
  if (runOverT) {
    setSize(6);  // (the pixel grid: whole Knomi pixels; it was 5)
    setCur(centerX(b, 6), 58);
    printT(b);
    setSize(2);
    if (runNewHi) {
      gfx->setTextColor(UI_BAR_WARN);
      setCur(centerX(T(S_NEW_RECORD), 2), 112);
      printT(T(S_NEW_RECORD));
    } else {
      snprintf(b, sizeof(b), T(S_RECORD_FMT), pet.runHi);
      setCur(centerX(b, 2), 112);
      printT(b);
    }
    const char *msg = run.t >= 30 ? T(S_GREAT_JOY) : T(S_PLUS_JOY);
    gfx->setTextColor(ink);
    setCur(centerX(msg, 2), 136);
    printT(msg);
  } else {
    setSize(4);
    setCur(centerX(b, 4), 44);
    printT(b);
    setSize(2);
    snprintf(b, sizeof(b), T(S_REC_FMT), pet.runHi);
    setCur(centerX(b, 2), 88);
    printT(b);
    if (run.t < 3) {
      setCur(centerX(T(S_TAP_JUMP), 2), 118);
      printT(T(S_TAP_JUMP));
    }
  }
  drawIntroCard();  // its how-to-play card, while it is up
  gfx->flush();
}

// ---------- Reel Fishing ----------
// Five casts off the Beach's pier (fishing.h), drawn by fishing_v2.h. Tap the water to cast (tilting or the arrow
// keys move the aim ring, and the button or Space casts there), tap when the float goes under, then tap at the fish's
// pace to reel it in; each one is weighed and let go. It all reads on the screen alone (the Knomi has no speaker):
// the sounds, and the buzzes that come with them on a phone or a controller, only add to it.
// Reel Fishing's heaviest fish since the leaderboard started over (pet.boardHi[5]), to the relay alone (BM_FISH,
// marked BOARD_SEASON): the weight, the kind and the gamer tag. Sent each time the relay connects and at each
// game's end
static void fishSend(int16_t dex, uint16_t kg10, bool shiny) {
  if (!buddyDexOk(dex) || !kg10 || !pet.gamerTag[0]) return;  // (no tag, no place: they all go once there's one)
  BuddyMsg m;
  buddyInit(m, BM_FISH, buddyNetId(), 0, 0);
  m.dex = dex;
  m.shiny = shiny ? 1 : 0;
  m.hp = kg10;
  m.turn = BOARD_SEASON;  // V2: a fish since the leaderboard started over, marked so
  strncpy(m.nick, pet.gamerTag, sizeof(m.nick) - 1);  // V2: the gamer tag, for the leaderboard
  buddyNetKey(m.reg);  // (this device's key: only it can change its entries, buddy.h)
  buddyNetReport(m);
}
void fishReport() {
  if (pet.boardHi[5]) fishSend(pet.boardFishDex, (uint16_t)pet.boardHi[5], pet.boardFishShiny);  // (pet.boardHi)
}

// V2: a game's best to the relay with the gamer tag, for the leaderboard (relay/src/index.js), as fishReport() sends the
// biggest fish: Berry Drop's score (game 0), Rock Hopper's seconds (2), Dungeon Crawler's floor (3), PikaSurf's
// seconds (4), Pinball's score (6), BerryMatch's (7), Pic Snap's (8), Rush Defend's (9, with the Pokemon that made it), as the Games menu numbers them. Nothing before there's one. Sent at each game's
// end (the relay keeps the best), all of them when the relay is reached anew or the tag changes
void scoreReport(uint8_t g) {
  uint32_t v = g == GAME_MATCH ? pet.boardMatch : g == GAME_SNAP ? pet.boardSnap : g == GAME_RUSH ? pet.boardRush : g < 7 && g != 5 ? pet.boardHi[g] : 0;  // the best since the leaderboard started over
  if (!v || !pet.gamerTag[0]) return;  // (no tag, no place on the board: kept here, and sent once one's picked)
  BuddyMsg m;
  buddyInit(m, BM_SCORE, buddyNetId(), 0, v);  // (the session field carries the score)
  m.kind = g;
  if (g == GAME_RUSH) m.dex = pet.boardRushDex, m.level = pet.boardRushWave;  // (Rush Defend's: the Pokemon it was made with, and the wave it reached, on the board with it)
  m.turn = BOARD_SEASON;  // the mark the relay takes it by (buddy.h)
  strncpy(m.nick, pet.gamerTag, sizeof(m.nick) - 1);
  buddyNetKey(m.reg);  // (this device's key: only it can change its entries, buddy.h)
  buddyNetReport(m);
}
// V2: the leaderboard's best three of each game, for the Games menu's leaderboard pages (leaderboard_v2.h): asked of
// the relay when the menu opens, when the relay is reached anew, and each minute while a leaderboard page is on
// screen (not twice in 2 s unless forced); the relay answers each game in a BM_BOARD (buddyHandle()). Nothing goes when
// it isn't connected
void boardAsk(bool force) {
  if (!force && gBoardAskT && millis() - gBoardAskT < 2000) return;
  gBoardAskT = millis();
  BuddyMsg m;
  boardAskMsg(m, buddyNetId());
  buddyNetReport(m);
}
// the console's BOARDTEST: the board as the relay sent it on 2026-11-19, built as relay/src/board.js boardReply()
// builds its messages and taken through buddyParse() and buddyHandle(), as the relay's are
void boardTest() {
  struct E { const char *tag; uint32_t score; uint8_t mon, day, dex, wave; };
  struct G { uint8_t game; uint8_t n; E e[3]; int16_t dex; uint8_t shiny; };
  static const G B[] = {
    { 0, 3, { { "BCUT", 50, 11, 19 }, { "TESS", 49, 11, 19 }, { "3DPS", 1, 11, 19 } }, 0, 0 },
    { 1, 2, { { "3DPS", 862, 12, 2 }, { "KLTZ", 818, 12, 2 } }, 0, 0 },  // (Who's That?: the relay's on 2026-12-03)
    { 2, 2, { { "TESS", 60, 11, 19 }, { "3DPS", 28, 11, 19 } }, 0, 0 },
    { 3, 1, { { "PIKA", 9, 11, 19 } }, 0, 0 },
    { 4, 2, { { "PIKA", 31, 11, 18 }, { "3DPS", 26, 11, 19 } }, 0, 0 },
    { 5, 2, { { "3DPS", 2485, 11, 17 }, { "KLTZ", 1446, 11, 17 } }, 131, 1 },
    { 6, 2, { { "PIKA", 43825, 11, 17 }, { "TESS", 8075, 11, 20 } }, 0, 0 },
    { 7, 2, { { "PIKA", 4150, 11, 20 }, { "TESS", 3170, 11, 20 } }, 0, 0 },
    { 9, 3, { { "KLTZ", 55160, 12, 8, 25, 31 }, { "3DPS", 22810, 12, 7, 6, 19 }, { "TESS", 22575, 12, 7, 133, 18 } }, 0, 0 },  // (Berry Defend: the relay's on 2026-12-08, its Pokemon and waves made up)
  };
  for (const G &b : B) {
    BuddyMsg m;
    buddyInit(m, BM_BOARD, BUDDY_RELAY_ID, buddyNetId(), b.e[0].score);
    m.kind = b.game, m.ack = 1, m.turn = BOARD_SEASON, m.move = b.n, m.dex = b.dex, m.shiny = b.shiny;
    uint8_t *raw = (uint8_t *)&m;
    static const uint8_t AT[3] = { 14, 26, 30 }, TAG_AT[3] = { 34, 38, 46 };
    for (int i = 0; i < b.n; i++) {
      memcpy(raw + AT[i], &b.e[i].score, 4);
      char t[5];
      snprintf(t, sizeof(t), "%-4s", b.e[i].tag);
      memcpy(raw + TAG_AT[i], t, 4);
      raw[50 + 2 * i] = b.e[i].mon;
      raw[51 + 2 * i] = b.e[i].day;
      if (b.game == 9) raw[56 + i] = b.e[i].dex, raw[59 + i] = b.e[i].wave;  // (Berry Defend's Pokemon and waves)
    }
    BuddyMsg in;
    if (buddyParse(raw, sizeof(m), in)) buddyHandle(in, millis());
  }
}
void scoreReportAll() {
  static const uint8_t G[] = { 0, 1, 2, 3, 4, 6, GAME_MATCH, GAME_SNAP, GAME_RUSH };
  for (uint8_t g : G) scoreReport(g);
  fishReport();
  for (int i = 0; i < Pet::BOARD_FISH_KINDS; i++)  // and each kind's heaviest, a few a second (fishKindsTick())
    if (pet.boardKinds[i].dex) pet.boardKindsUnsent |= 1UL << i;
}
// V2: each kind of fish's heaviest since the board started over (pet.boardKinds; Fedor: "a record weight for each type
// of fish caught"), to the relay as BM_FISH too, for its record of each kind: one every FISH_KIND_SEND_MS, the
// ones not sent yet (all of them each time it connects: the relay takes 16 at once at most, and the scores go then)
#define FISH_KIND_SEND_MS 400
void fishKindsTick(uint32_t now) {
  static uint32_t t = 0;
  if (!pet.boardKindsUnsent || now - t < FISH_KIND_SEND_MS) return;
  t = now;
  int i = __builtin_ctz(pet.boardKindsUnsent);
  pet.boardKindsUnsent &= ~(1UL << i);
  const Pet::BoardFish &k = pet.boardKinds[i];
  fishSend(k.dex, k.kg10, k.shiny);
}

void startFish() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) { sfxPlay(SFX_DENY); return; }
  fishStart(fish, esp_random());
  fishOpen = true;
  fishNewHi = false;
  fishBigNew = false;
  fishOverT = 0;
  fishLast = millis();
  fishTapT = fishBiteT = fishSoonT = fishStrainT = 0;
  fishTapX = fishTapY = -1;
  fishBotT = 0;
  tiltZero();
}

void closeFish() {
  fishOpen = false;
  introCard = -1;
  gBacklightFlashUntil = 0;
#if HAS_MUSIC
  musicTempo(1.0f);
#endif
}

// what happened: its sound (and through it its buzz), the backlight's flash, the times the screen's flashes follow
void fishEvents(uint32_t ev) {
  if (!ev) return;
  uint32_t now = millis();
  if (ev & FE_CAST) sfxPlay(SFX_FISH_CAST);
  if (ev & FE_SPLASH) sfxPlay(SFX_FISH_PLIP);
  if (ev & FE_NIBBLE) sfxPlay(SFX_FISH_NIBBLE);
  if (ev & FE_BITE) {
    sfxPlay(SFX_FISH_BITE);
    fishBiteT = now | 1;
    gBacklightFlashUntil = now + 160;  // the Knomi's backlight flashes (Fedor: "If thats doable, sure!")
  }
  if (ev & FE_HOOK) sfxPlay(SFX_FISH_HOOK);
  if (ev & (FE_TOO_SOON | FE_TOO_SLOW | FE_SLIP)) sfxPlay(SFX_DENY);
  if (ev & FE_TOO_SOON) fishSoonT = now | 1;
  if (ev & FE_REEL) {
    fishTapT = now | 1;
    if (!(ev & (FE_RED | FE_SNAP | FE_LANDED))) sfxPlay(SFX_FISH_REEL);
  }
  if (ev & FE_WARN) sfxPlay(SFX_FISH_WARN);
  if (ev & FE_RED) {
    sfxPlay(SFX_FISH_STRAIN);
    fishStrainT = now;
  }
  if (ev & FE_BLUE) sfxPlay(SFX_FISH_SLACK);
  if (ev & FE_SNAP) sfxPlay(SFX_FISH_SNAP);
  if (ev & FE_LANDED) sfxPlay(fish.target == FISH_GIANT ? SFX_MEDAL : SFX_FISH_LANDED);
  if (ev & FE_WEIGH) {
    uint16_t big = pet.fishBig;  // the heaviest before this one: ever, and earlier this game
    for (int i = 0; i < fish.cast; i++) big = fish.slot[i] > 0 && fish.slotKg10[i] > big ? fish.slotKg10[i] : big;
    fishBigNew = !pet.isEgg() && fish.slotKg10[fish.cast] > big;
    sfxPlay(SFX_FISH_SCALE);
#if HAS_MUSIC
    voiceSay(fish.slot[fish.cast], VOICE_WIN);  // its own cry as it goes back in
#endif
  }
  if (ev & FE_END) {
    fishNewHi = fish.total > pet.fishHi;
    bool big = false;  // the heaviest single fish, kept (fishResult() saves it)
    for (int i = 0; i < FISH_CASTS; i++)
      if (fish.slot[i] > 0) big |= pet.fishBiggest(fish.slotKg10[i], fish.slot[i], fish.slotShiny[i]);
    pet.fishResult((uint16_t)(fish.total > 65535 ? 65535 : fish.total));  // the reward and record only at the end
    sfxPlay(fishNewHi || fishGoal(fish.total) == 3 ? SFX_MEDAL : SFX_PLAY);
    fishOverT = now | 1;
    Serial.printf("reel fishing: %u.%u kg\n", (unsigned)(fish.total / 10), (unsigned)(fish.total % 10));
    (void)big;
    fishReport();  // V2: the biggest since the leaderboard started over (the relay keeps the heaviest)
  }
}

// a finger down on the screen: aiming, a cast to where it is; otherwise a strike, a reel, on from the weigh-in (or,
// while waiting, too soon). The end's buttons act on the lift (v2GameEnd())
void fishTouchDown(int16_t x, int16_t y) {
  if (fishOverT) return;
  fishTapX = x, fishTapY = y;
  fishEvents(fish.phase == FP_AIM ? fishCastAt(fish, x) : fishTap(fish));
}

// the Knomi's button, or Space on a computer: the card's READY, GO!, then a cast at the aim ring, a strike, a reel
void fishButton() {
  if (!fishOpen || fishOverT) return;
  v2PlayInputAt = millis();
  if (introUp()) {
    introDismiss(0, -1);
    return;
  }
  fishTapX = fishTapY = -1;
  fishEvents(fishTap(fish));
}

// FISHBOT: casts by the heaviest fish, strikes at once, reels by eye (a tap when the notch sinks to the green's lower
// half), moves on from the weigh-in: the careful bot of test/test_fishing.cpp
void fishBotStep(uint32_t now) {
  if (now - fishBotT < 150) return;
  if (fish.phase == FP_AIM && fish.t > 0.8f) {
    int best = -1;
    for (int i = 0; i < FISH_BLOBS; i++)
      if (fish.b[i].on && fish.b[i].gone <= 0 && (best < 0 || fish.b[i].kg10 > fish.b[best].kg10)) best = i;
    fishTouchDown(best >= 0 ? (int16_t)fish.b[best].x : 300, 300);
  } else if (fish.phase == FP_BITE && fish.t > 0.12f) {
    fishTouchDown(300, 300);
  } else if (fish.phase == FP_REEL) {
    const FishClassDef &c = FISH_CLASS[fish.b[fish.target].cls];
    if (fish.T > (c.lo + c.hi - c.pull) * 0.5f) return;
    fishTouchDown(260, 330);
  } else if (fish.phase == FP_WEIGH && fish.t > FISH_WEIGH_TAP_S) {
    fishTouchDown(300, 300);
  } else {
    return;
  }
  fishBotT = now;
}

void renderFish() {
  if (pet.ceremony) {
    closeFish();
    return;
  }
  uint32_t now = millis();
  float dt = (now - fishLast) / 1000.0f;
  fishLast = now;
  if (dt > 0.1f) dt = 0.1f;  // a stall (a flash save) mustn't make the fish leap ahead
  if (!introPaused() && !fishOverT) {
    if (fish.phase == FP_AIM && !wasPressed) {  // tilting or the arrow keys move the aim ring
      fish.aimX += playerTilt() * 220 * dt;
      fish.aimX = fish.aimX < FISH_CAST_X0 ? FISH_CAST_X0 : fish.aimX > FISH_CAST_X1 ? FISH_CAST_X1 : fish.aimX;
    }
    if (fishBot) fishBotStep(now);
    fishEvents(fishStep(fish, dt));
    if (fish.phase == FP_REEL && fish.zone == 2 && now - fishStrainT > 350) {  // too tight: the warning again and
      sfxPlay(SFX_FISH_STRAIN);                                               // again, the Knomi's backlight pulsing
      fishStrainT = now;
      gBacklightFlashUntil = now + 90;
    }
    if (fish.phase >= FP_FLY && fish.phase <= FP_REEL) lastInteract = now;  // a cast out keeps the screen awake
  }
#if HAS_MUSIC
  musicTempo(fish.phase == FP_REEL && fish.target >= 0 ? FISH_CLASS[fish.b[fish.target].cls].pace * 60 / 150.0f : 1.0f);
#endif
  fsGame(now);
  drawIntroCard();
  gfx->flush();
}

// ---------- Pinball ----------
// The round screen is the table (pinball.h has its rules and physics, pinball_v2.h draws it; the plan is
// docs/PINBALL.md). Hold the left or right half of the screen to raise that flipper (on a computer the Left and Right
// arrows; the Knomi's button, or Space, raises both). Into the tall grass and a wild Pokemon jumps out into the ring
// in the middle of the table: each hit of the ball on it is your Pokemon's move. Three balls; the score is the record.
void pinEvents(uint32_t ev);
void startPinball() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || !pmd.loaded) { sfxPlay(SFX_DENY); return; }
  pinStart(pin, esp_random());
  pinOpen = true;
  pinNewHi = false;
  pinOverT = 0;
  pinLast = millis();
  pinBotHeld[0] = pinBotHeld[1] = 0;
  pinBtnHeld = false;
}

void closePinball() {
  pinOpen = false;
  introCard = -1;
  gBacklightFlashUntil = 0;
}

// into the grass (or the cave): a wild one of your level or near it, as a zone's Search picks it, from the zones that
// fit: the Forest's or the Field's out of the grass, the Cave's out of the cave. Each hit of the ball on it is the
// stronger of your Pokemon's two moves, its damage worked out as a battle would (type and all), but between two and
// five hits to knock it out, so it's a battle the time can hold
void pinBattleSetup() {
  uint8_t lvl = btlCapLevel(pet.level()), foeLvl = btlWildLevel(lvl, random(4));
  // who lives there (Fedor: "cave pokemon for the cave and forest/field pokemon for the grass patch"): the meadow's
  // grass, the Forest's or the Field's; the night's cave, the Cave's, but not Diglett's line (the bumpers' own)
  int16_t dex = 0;
  for (int k = 0; k < 6 && (!dex || dex == 50 || dex == 51); k++)
    dex = pet.pickZoneSpecies(pin.day ? (random(2) ? Z_FOREST : Z_FIELD) : Z_CAVE, foeLvl);
  if (dex == 50 || dex == 51) dex = 41;  // (Zubat, if the cave kept offering Diglett)
  BtlFighter me = petFighter(lvl), foe = btlMakeWild(dex, foeLvl, btlWildGene(random(16)));
  BtlMoves mv = btlMovesFor(me.dex, lvl, dex);
  uint16_t dmg = 0;
  uint8_t move = mv.ids[0];
  for (uint8_t i = 0; i < mv.count; i++) {
    const BtlMove &m = MOVE_TBL[mv.ids[i]];
    uint16_t d = btlDamage(me.level, m, me.atk, foe.def, DEX_TBL[me.dex].type, DEX_TBL[foe.dex].type, 92);
    if (d > dmg) dmg = d, move = mv.ids[i];
  }
  uint16_t lo = (foe.hp + 4) / 5, hi = (foe.hp + 1) / 2;
  dmg = dmg < lo ? lo : dmg > hi ? hi : dmg;
  pinBattleStart(pin, dex, foe.hp, dmg, move);
}

// what happened: its sound (and through it its buzz), the backlight's flash
void pinEvents(uint32_t ev) {
  if (!ev) return;
  uint32_t now = millis();
  if (ev & PE_FLIP) sfxPlay(SFX_TAP);
  if (ev & (PE_BUMP | PE_BTL_HIT)) sfxPlay(SFX_PLAY);
  if (ev & PE_SLING) sfxPlay(SFX_FISH_NIBBLE);
  if (ev & (PE_RAMP_IN | PE_BATTLE)) sfxPlay(SFX_FISH_CAST);
  if (ev & (PE_RAMP | PE_ORBIT)) sfxPlay(SFX_LEVEL);
  if (ev & PE_DROP) sfxPlay(SFX_FISH_PLIP);
  if (ev & PE_BERRY) sfxPlay(SFX_EAT);
  if (ev & (PE_BERRIES | PE_BTL_WON)) sfxPlay(SFX_MEDAL);
  if (ev & PE_DIG_UP) sfxPlay(SFX_FISH_BITE);
  if (ev & PE_DIG_HIT) sfxPlay(SFX_FISH_LANDED);
  if (ev & PE_DUG_HEAD) sfxPlay(SFX_PLAY);
  if (ev & PE_DIG_EVOLVE) sfxPlay(SFX_EVOLVE);    // Diglett evolving
  if (ev & PE_DIG_EVOLVED) sfxPlay(SFX_MEDAL);   // ...into Dugtrio
  if (ev & (PE_DIG_GONE | PE_BTL_GONE | PE_LOST)) sfxPlay(SFX_DENY);
  if (ev & PE_GRASS) {
    sfxPlay(SFX_FISH_BITE);
    gBacklightFlashUntil = now + 160;  // the Knomi's backlight flashes, as at a bite
  }
  if (ev & PE_BATTLE) pinBattleSetup();
  if (ev & PE_BALL) sfxPlay(SFX_TAP);
  if (ev & PE_END) {
    pinNewHi = pin.score > pet.pinHi;
    pet.pinResult(pin.score);  // the reward and record only at the end
    scoreReport(6);  // V2: the leaderboard
    sfxPlay(pinNewHi ? SFX_MEDAL : SFX_PLAY);
    pinOverT = now | 1;
    Serial.printf("pinball: %lu\n", (unsigned long)pin.score);
  }
}

// the Knomi's button (Space on a computer), down or up: the card's READY, GO!, both flippers
void pinButton(bool down) {
  pinBtnHeld = down;
  if (!pinOpen || pinOverT || !down) return;
  v2PlayInputAt = millis();
  if (introUp()) {
    introDismiss(0, -1);
    return;
  }
}

// PINBOT: flicks a flipper (up for a quarter second) when the ball is out on it, misses now and then as a person
// would: test/test_pinball.cpp's bot
void pinBotStep(bool held[2]) {
  for (int k = 0; k < 2; k++) {
    float px = k ? 465 - PB_FLIP_LX : PB_FLIP_LX, out = k ? px - pin.x : pin.x - px;
    bool near = pin.phase == PIN_PLAY && !pin.onTrack && out > 22 && out < 80 && pin.y > 340 && pin.y < PB_FLIP_Y + 30;
    const float dt = 0.04f;
    float &h = pinBotHeld[k];
    if (h > 0) h += dt;
    if (h > 0.25f) h = -0.2f;
    else if (h < 0) h = h + dt >= 0 ? 0 : h + dt;
    else if (near) h = random(100) < 30 ? -0.4f : dt;
    held[k] = held[k] || h > 0;
  }
}

// the flippers, from what's held: a finger on either half, the arrow keys, the button
void pinInput(uint32_t now) {
  bool held[2] = { false, false };
  if (wasPressed && !introUp() && !swallowGesture) held[tXl < CX ? 0 : 1] = true;
#ifdef BOARD_HOST
  bool keys[2] = { hostArrowLeft(), hostArrowRight() };
  for (int k = 0; k < 2; k++) held[k] = held[k] || keys[k];
#endif
  held[0] = held[0] || pinBtnHeld, held[1] = held[1] || pinBtnHeld;
  if (pinBot) pinBotStep(held);
  if (held[0] || held[1]) v2PlayInputAt = now;
  pinEvents(pinHold(pin, 0, held[0]) | pinHold(pin, 1, held[1]));
}

void renderPinball() {
  if (pet.ceremony) {
    closePinball();
    return;
  }
#ifdef BOARD_WS21
  ws21ProfStart();
#endif
  uint32_t now = millis();
  float dt = (now - pinLast) / 1000.0f;
  pinLast = now;
  if (dt > 0.1f) dt = 0.1f;  // a stall (a flash save) mustn't make the ball leap ahead
  if (!introPaused() && !pinOverT) {
    pinInput(now);
    pinEvents(pinStep(pin, dt));
    if (pin.phase != PIN_END) lastInteract = now;  // a ball in play keeps the screen awake
  }
#if HAS_MUSIC
  musicTempo(pin.btlOn && pin.wildMax && pin.outT <= 0 ? 1.12f : 1.0f);  // its song a little faster in a battle
#endif
#ifdef BOARD_WS21
  ws21ProfMark(0);  // the physics
#endif
  // V2: the table not painted yet in this game's look: painted once its card has landed (Fedor, 2026-11-25: "speed up
  // the time between hitting play and the game starting. Especially on the knomi"). Painted at once, it held the first
  // frame ~0.65 s on the Knomi, half the games, the card not dropping in at all; till then, the floor's colour
  if (introCardDropping() && !pbPicsReady(pin)) pbWaiting(pin);
  else pinDraw(pin, playKeysUi);
  if (pinOverT) {  // the end: the score, the record, the joy, as every game shows it
    char big[16], rec[32];
    snprintf(big, sizeof(big), "%lu", (unsigned long)pin.score);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), (unsigned)pet.pinHi);
    v2GameResult(gameLabel(GAME_PINBALL), nullptr, big, pinNewHi && pin.score > 0, rec, pin.score >= 4000 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  }
  drawIntroCard();
#ifdef BOARD_WS21
  ws21ProfMark(8);
#endif
  gfx->flush();
#ifdef BOARD_WS21
  ws21ProfMark(9);
#endif
}

// ---------- BerryMatch ----------
// A match-3 on the round screen (berrymatch.h has its rules, berrymatch_v2.h draws it): tap a piece, then one beside
// it, and the two swap; three or more of a kind in a line are caught, and four or five leave a ball that catches
// more. BM_MOVES swaps a game; the score is the record. A piece acts as it's touched (matchTouchDown()). On a computer
// the mouse taps as a finger does, and the arrow keys move a cursor: Space picks, then an arrow swaps that way.
void startMatch() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) { sfxPlay(SFX_DENY); return; }
  bmStart(bm, esp_random());
  bmOpen = true;
  bmNewHi = false;
  bmOverT = 0;
  bmLast = millis();
  bmBotT = 0;
  bmPetStart(bmLast);  // yours at the board's edge (berrymatch_v2.h)
}

void closeMatch() {
  bmOpen = false;
  introCard = -1;
}

// what happened: its sound, a word over the board for a moment, the end (its reward and record)
void bmEvents(uint32_t ev) {
  if (!ev) return;
  if (ev & (BE_PICK | BE_UNPICK)) sfxPlay(SFX_TAP);
  if (ev & BE_SWAP) sfxPlay(SFX_FISH_REEL);
  if (ev & BE_BACK) sfxPlay(SFX_DENY);
  if (ev & BE_MASTER) sfxPlay(SFX_EVOLVE);  // (the loudest of what a pop can be)
  else if (ev & BE_FIRE) sfxPlay(SFX_FISH_CAST);
  else if (ev & BE_BALL) sfxPlay(SFX_FISH_HOOK);
  else if (ev & BE_CHAIN) sfxPlay(SFX_LEVEL);
  else if (ev & BE_POP) sfxPlay(SFX_PLAY);
  if (ev & BE_SHUFFLE) {
    sfxPlay(SFX_SHAKE1);
    bmSay(S_BM_SHUFFLE);
  }
  if (ev & BE_LAST) bmSay(S_BM_LAST);
  if (ev & BE_EARN) bmEarn(bm.gain);  // moves earned: a ball made, a long chain
  if (ev & (BE_BALL | BE_FIRE | BE_EARN) || ((ev & BE_CHAIN) && bm.chain >= 3)) bmPetCheer(millis());  // yours hops
  if (ev & BE_END) {
    bmNewHi = bm.score > pet.matchHi;
    pet.matchResult(bm.score);  // the reward and record only at the end
    scoreReport(GAME_MATCH);  // V2: the leaderboard
    sfxPlay(bmNewHi ? SFX_MEDAL : SFX_PLAY);
    bmOverT = millis() | 1;
    Serial.printf("berrymatch: %lu\n", (unsigned long)bm.score);
  }
}

// a finger down on the board: that square tapped (off the board: the piece picked is put down)
uint32_t bmDownEv = 0;  // ...what it did, for the drag (matchDrag())
void matchTouchDown(int16_t x, int16_t y) {
  if (!bmOpen || bmOverT) return;
  v2PlayInputAt = millis();
  bmDownEv = bmTapAt(bm, x, y);  // (a near miss beside the piece picked still swaps: berrymatch.h)
  bmEvents(bmDownEv);
}

// the finger lifted: a drag that began on the board swaps its piece that way and is no swipe out of the game (only a
// long one straight up is: bmDrag())
bool matchDrag(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  if (!bmOpen || bmOverT) return false;
  uint32_t ev = 0;
  bool mine = bmDrag(bm, bmDownEv, x0, y0, x1, y1, ev);
  bmDownEv = 0;
  if (ev) v2PlayInputAt = millis();
  bmEvents(ev);
  return mine;
}

// the Knomi's button (Space on a computer): the card's READY, GO!; then, on a computer, Space picks under the cursor
void matchButton() {
  if (!bmOpen || bmOverT) return;
  v2PlayInputAt = millis();
  if (introUp()) {
    introDismiss(0, -1);
    return;
  }
#ifdef BOARD_HOST
  bmEvents(bmKeyPick(bm));
#endif
}

// BMBOT: picks a swap that works (the hint), then swaps it a moment later, as a player would (testing, screenshots)
void bmBotStep(uint32_t now) {
  if (bm.phase != BMP_PLAY || now - bmBotT < 650) return;
  bmBotT = now;
  if (bm.hint[0] < 0) bmFindHint(bm);
  if (bm.hint[0] < 0) return;
  if (bm.selX == bm.hint[0] && bm.selY == bm.hint[1]) bmEvents(bmTap(bm, bm.hint[2], bm.hint[3]));
  else bmEvents(bmTap(bm, bm.hint[0], bm.hint[1]));
}

void renderMatch() {
  if (pet.ceremony) {
    closeMatch();
    return;
  }
  uint32_t now = millis();
  float dt = (now - bmLast) / 1000.0f;
  bmLast = now;
  if (dt > 0.1f) dt = 0.1f;  // a stall (a flash save) mustn't skip a move
  if (!introPaused() && !bmOverT) {
#ifdef BOARD_HOST
    {  // the arrow keys: a step on the press, then on as it's held
      static bool keyWas = false;
      static uint32_t keyT = 0;
      int8_t kx, ky;
      bool key = hostArrowDir(&kx, &ky);
      if (key && (!keyWas || now - keyT > 260)) {
        keyT = now;
        wakeUI();
        bmEvents(bmKey(bm, kx, ky));
      }
      keyWas = key;
    }
#endif
    if (bmBot) bmBotStep(now);
    bmEvents(bmStep(bm, dt));
    if (bm.phase != BMP_PLAY && bm.phase != BMP_END) lastInteract = now;  // the board moving keeps the screen awake
  }
  bmDraw(bm, now);
  if (bmOverT) {  // the end: the score, the record, the joy, as every game shows it
    char big[16], rec[32];
    snprintf(big, sizeof(big), "%lu", (unsigned long)bm.score);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), (unsigned)pet.matchHi);
    v2GameResult(gameLabel(GAME_MATCH), nullptr, big, bmNewHi && bm.score > 0, rec, bm.score >= 2000 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  }
  drawIntroCard();
  gfx->flush();
}

// ---------- Pic Snap ----------
// A camera on Knomi Island (picsnap.h has its rules, picsnap_v2.h draws it): ten places, a wild Pokemon in each, the
// camera drifting and its lens hunting for focus on its own; a tap anywhere (the button, Space) takes the photo, scored
// for focus and for the Pokemon in the middle. The roll's total is the record. On a computer the mouse taps as a
// finger does.
void startSnap() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) { sfxPlay(SFX_DENY); return; }
  if (!psAllocAll()) { sfxPlay(SFX_DENY); return; }  // (no room for its pictures)
  psStart(ps, esp_random());
  psOpen = true;
  psNewHi = false;
  psOverT = 0;
  psLast = millis();
  psCapture = false;
  psFreeze = 0;
  psPrepFor = -1;
  psMonDex = 0;
  psHoldShown = -1;
  // the first place is made ready under the card, a little a frame (renderSnap()): all at once here, the screen
  // stopped before the card was even up. Once the card has landed, the frames aren't drawn again and it's made faster
}

void closeSnap() {
  psOpen = false;
  introCard = -1;
  psFreeAll();
  psPrepFor = -1;
}

// its pictures are still in memory (the host test: they go when it closes)
bool snapPicturesHeld() { return psPhoto || psLay[0] || psFar; }
// the Pokemon whose sprite is loaded, 0 for none (the host test: it's the place's own)
int16_t snapMonLoaded() { return psMon.loaded ? psMonDex : 0; }

// the place now in the roll made ready all at once (ms 0), or as far as ms allows; its Pokemon too, once it's known
bool snapReady(uint32_t ms) {
  if (ps.phase != PSP_LOAD) return false;
  psPrepWork(psPlace(ps), ms);
  if (!psPrepDone) return false;
  psLoadMon(ps);
  psAimed(ps, psResX, psResY);
  return true;
}

// PSPLACE: that place (and that Pokemon) now, in this photo's stead (testing, pictures)
void snapPlace(uint8_t place, int16_t dex) {
  for (int i = 0; i < PS_SHOTS; i++)
    if (ps.order[i] == place) {
      ps.order[i] = ps.order[ps.shot];
      break;
    }
  ps.order[ps.shot] = place;
  psBeginPlace(ps);
  if (dex >= 1 && dex <= DEX_COUNT) ps.dex = dex;
  snapReady(0);
  snapEvents(psReady(ps));
}

// what happened: its sound, the end (its reward and record)
void snapEvents(uint32_t ev) {
  if (!ev) return;
  if (ev & PSE_IN) {
#if HAS_MUSIC
    voiceSay(ps.dex, VOICE_PET);  // its cry, as it shows up
#endif
  }
  if (ev & PSE_SNAP) {
    sfxPlay(SFX_SHUTTER);
    psCapture = true;
  }
  if (ev & PSE_PERFECT) sfxPlay(SFX_MEDAL);
  else if (ev & PSE_GOOD) sfxPlay(SFX_LEVEL);
  if (ev & PSE_AWAY) sfxPlay(SFX_DENY);
  if (ev & PSE_END) {
    psNewHi = ps.score > pet.snapHi;
    pet.snapResult(ps.score);  // the reward and record only at the end
    scoreReport(GAME_SNAP);  // V2: the leaderboard
    sfxPlay(psNewHi ? SFX_MEDAL : SFX_PLAY);
    Serial.printf("picsnap: %u\n", (unsigned)ps.score);
  }
}

// a finger down anywhere: the photo (on the print: on to the next place; at the roll's end: the score)
void snapTouchDown() {
  if (!psOpen || psOverT) return;
  v2PlayInputAt = millis();
  if (ps.phase == PSP_END) {
    if (ps.t > 0.6f) psOverT = millis() | 1;
    return;
  }
  snapEvents(psSnap(ps));
}

// the Knomi's button (Space on a computer): the card's READY, GO!; then the shutter, as a tap
void snapButton() {
  if (!psOpen || psOverT) return;
  if (introUp()) {
    introDismiss(0, -1);
    return;
  }
  snapTouchDown();
}

#define PS_ROLL_S 4.0f  // the roll at the end, before the score comes up over it
// The first place being made ready, and nothing on the screen moving: under the how-to card once it has landed and is
// kept (the place isn't there yet, the card stands still), or after it, the bar between two of its steps. Then the
// screen isn't drawn again (what's on the panel is right), and the frame's time all goes on the making (Fedor,
// 2026-11-25: "Getting into Pic Snap takes long enough to think the game froze"; on the Knomi each frame under the card
// took ~110 ms to draw again the same and left 40 for the making: the place was ready 4 s after PLAY, 1.8 s of it work).
static int32_t snapHoldKey() {
  if (ps.phase != PSP_LOAD || ps.shot != 0 || psOverT || wasPressed) return -1;
  if (psPrepFor == (int8_t)psPlace(ps) && psPrepDone) return -1;  // (ready: its place is drawn)
  if (introCard >= 0) {
    if (introAwayT || !gCardStillOn || cardStill.g != introCard || cardStill.failed || !cardStill.runs) return -1;
    int cx, cy;
    introCardPos(millis(), cx, cy);
    return cx == CX && cy == CY ? 1 : -1;
  }
  return 2 + psPrepPct(psPlace(ps)) / 4;  // (the bar: drawn again as it grows a step)
}
#define PS_HOLD_MS 80  // the making, a held frame (a frame is due each 85 ms in a game: the loop reads the finger between)

void renderSnap() {
  if (pet.ceremony) {
    closeSnap();
    return;
  }
  const int32_t holdDrawn = snapHoldKey();
  if (holdDrawn >= 0 && holdDrawn == psHoldShown) {
    snapReady(PS_HOLD_MS);
    return;
  }
#ifdef BOARD_WS21
  ws21ProfStart();
#endif
  uint32_t now = millis();
  float dt = (now - psLast) / 1000.0f;
  // each photo's aiming, timed for the console: its frames, their time, the slowest (how smooth it is on a board)
  static uint32_t aimFrames = 0, aimMs = 0, aimMax = 0;
  if (ps.phase == PSP_AIM && !introPaused()) {
    uint32_t gap = now - psLast;
    aimFrames++, aimMs += gap, aimMax = gap > aimMax ? gap : aimMax;
  } else if (aimFrames) {
    Serial.printf("picsnap: aiming %lu frames, %lu ms each, the slowest %lu ms\n", (unsigned long)aimFrames,
                  (unsigned long)(aimMs / aimFrames), (unsigned long)aimMax);
    aimFrames = aimMs = aimMax = 0;
  }
  psLast = now;
  if (dt > 0.1f) dt = 0.1f;  // a stall (a flash save) mustn't skip the moment
  if (!introPaused() && !psOverT) {
    // the place shows once it's ready and its own Pokemon loaded (snapReady()). Made ready while the print was up, with
    // a finger down on the frame the print went (a tap on it), nothing had loaded its Pokemon, and the last place's
    // showed there (Fedor, 2026-11-27: "Seeing the wrong pokemon in Pic Snap. Pikachu flying, gastly at the beach and in
    // the water"; since 2.2.18, when no making ready went on under a finger)
    if (ps.phase == PSP_LOAD && psPrepFor == psPlace(ps) && psPrepDone && snapReady(0)) snapEvents(psReady(ps));
    if (psFreeze && (ps.phase == PSP_IN || ps.phase == PSP_AIM || ps.phase == PSP_OUT)) {  // PSHOLD: the lens and the
      float f = ps.f, wx = ps.wx, wy = ps.wy;                                                // camera still, the Pokemon
      snapEvents(psStep(ps, dt));                                                              // there as long as it's held
      if (ps.phase == PSP_AIM) ps.t = 0;
      ps.f = ps.fa = ps.fb = f, ps.wx = wx, ps.wy = wy;
    } else {
      snapEvents(psStep(ps, dt));
    }
    if (psBot && psBotWants(ps)) snapEvents(psSnap(ps));
    if (ps.phase == PSP_END && ps.t > PS_ROLL_S) psOverT = now | 1;
    lastInteract = now;  // the camera moving keeps the screen awake
  }
#ifdef BOARD_WS21
  ws21ProfMark(0);  // the game's step
#endif
  psDraw(ps, now, psCapture, playKeysUi);
  psCapture = false;
#ifdef BOARD_WS21
  ws21ProfMark(6);  // (the rest of the drawing: the print, the photo, the roll)
#endif
  // the next place made ready while the print (or IT GOT AWAY!) is up, a little a frame. None while a finger is down:
  // the frames stay quick enough to follow it, or a swipe (the card's, up to quit) ended between two of them and was
  // only a tap (the XL, 2026-11-23)
  if (!wasPressed) {
    if (ps.phase == PSP_LOAD) snapReady(introUp() ? 40 : 80);  // (the card gone: nothing else to show yet)
    else if ((ps.phase == PSP_PRINT || ps.phase == PSP_AWAY) && ps.shot + 1 < PS_SHOTS) psPrepWork(ps.order[ps.shot + 1], 40);
  }
#ifdef BOARD_WS21
  ws21ProfMark(7);  // the next place made ready
#endif
  if (psOverT) {  // the end: the score, the record, the joy, as every game shows it
    char big[16], rec[32];
    snprintf(big, sizeof(big), "%u", (unsigned)ps.score);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), (unsigned)pet.snapHi);
    v2GameResult(gameLabel(GAME_SNAP), nullptr, big, psNewHi && ps.score > 0, rec, ps.score >= 600 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  }
  drawIntroCard();
#ifdef BOARD_WS21
  ws21ProfMark(8);
#endif
  gfx->flush();
#ifdef BOARD_WS21
  ws21ProfMark(9);
#endif
  // what this frame showed, for the frames held after it: the bar as drawn (the making went on after it), else the card
  // as it's now kept (it's kept as this frame drew it)
  psHoldShown = holdDrawn >= 2 ? holdDrawn : snapHoldKey();
}

// ---------- Rush Defend ----------
// Wild Pokemon rush out of the tall grass in waves (rushdefend.h has the rules, rushdefend_v2.h draws it); yours walks
// along the bottom, its back to you, steered like Berry Drop (tilting, a finger held to one side, the arrow keys), and
// attacks by itself, straight up, the first one in its way past the reach line. Each that crosses the ridge near the
// bottom takes a heart; the third gone ends it. Knock-outs fill a meter; full, a tap on its badge (the Knomi's button,
// Space) lets yours' special move go across the whole field.
// yours' special: the strongest of its moves at its level of its own type (Fedor picked it from the mockups: Ember for
// Charmander), or its strongest if it has none of its type
uint8_t rushSpecialMove(int16_t dex) {
  BtlMoves mv = btlMovesFor(dex, btlCapLevel(pet.level()), dex);
  uint8_t best = mv.ids[0];
  const uint8_t own = DEX_TBL[dex].type;
  for (uint8_t i = 0; i < mv.count; i++) {
    const BtlMove &a = MOVE_TBL[mv.ids[i]], &b = MOVE_TBL[best];
    bool aOwn = a.type == own, bOwn = b.type == own;
    if ((aOwn && !bOwn) || (aOwn == bOwn && a.power > b.power)) best = mv.ids[i];
  }
  return best;
}
void startRush() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || !pmd.loaded) { sfxPlay(SFX_DENY); return; }
  int16_t me = pet.speciesId;
  rdSpMove = rushSpecialMove(me);
  rdStart(rd, esp_random(), me, MOVE_TBL[rdSpMove].type, rdTypesMode);
  rdOpen = true;
  rdNewHi = false;
  rdOverT = 0;
  rdLast = millis();
  rdBotState = RdBot();
  rdBotRnd = esp_random() | 1;
  rdSayT = 0;
  rdWordsN = 0;
  rdUseShown = false;
  // the sprites of the lines in play load under the how-to card, one a frame once it's landed (renderRush())
}

void closeRush() {
  rdOpen = false;
  introCard = -1;
  rdSpritesFree();
  gBacklightFlashUntil = 0;
}

// a word over the field for a moment (WAVE 3, A BIG ONE!, RATTATA GOT PAST!, WAVE 2 CLEAR!, its move's name), one at
// a time: a more pressing one takes its place, a less pressing one waits its turn (up to three; before, it was dropped,
// and a wave's clear under another wasn't said: Fedor, "It should say that every time")
static void rushSay(const char *s, uint8_t col, uint8_t rank, uint32_t ms = 1300) {
  uint32_t now = millis();
  if (rdSayT && (int32_t)(now - rdSayT) < (int32_t)rdSayMs && rank < rdSayRank) {
    if (rdWordsN < 3) {
      RdWord &w = rdWords[rdWordsN++];
      snprintf(w.text, sizeof(w.text), "%s", s);
      w.col = col, w.rank = rank, w.ms = ms;
    }
    return;
  }
  snprintf(rdSayBuf, sizeof(rdSayBuf), "%s", s);
  rdSayT = now | 1;
  rdSayMs = ms;
  rdSayCol = col;
  rdSayRank = rank;
}
// the word's moment over: the next one waiting
static void rushSayNext() {
  if (!rdWordsN) return;
  RdWord w = rdWords[0];
  for (int i = 1; i < rdWordsN; i++) rdWords[i - 1] = rdWords[i];
  rdWordsN--;
  rdSayT = 0;
  rushSay(w.text, w.col, w.rank, w.ms);
}

// what happened: its sound (and through it its buzz), its word, the backlight's flash, the sprites to load
void rdEvents(uint32_t ev) {
  if (!ev) return;
  uint32_t now = millis();
  char b[64];
  if (ev & (RDE_WAVE | RDE_LINES)) rdSpritesTrim(rd);  // (room for a wave's big one and a new line: loaded one a frame)
  if (ev & RDE_WAVE) {
    snprintf(b, sizeof(b), T(S_RD_WAVE_FMT), (unsigned)rd.wave);
    rushSay(b, 0, 1);
    sfxPlay(SFX_LEVEL);
  }
  if (ev & RDE_CLEAR) {  // every wave's end, by its number; the medal's sound only with its bonus (none got past)
    snprintf(b, sizeof(b), T(S_RD_CLEAR_FMT), (unsigned)rd.clearWave);
    rushSay(b, 3, 2);
    sfxPlay(rd.clearBonus ? SFX_MEDAL : SFX_LEVEL);
  }
  if (ev & RDE_BIG) {
    rushSay(T(S_RD_BIG), 0, 3);
    sfxPlay(SFX_FISH_BITE);
    gBacklightFlashUntil = now + 160;  // the Knomi's backlight flashes, as at a bite
  }
  if (ev & RDE_READY) {  // its move's name drops in from the top, then into its button (rdReadyFx()), with a fanfare
    rdReadySub = rdUseShown ? S_RD_READY : playKeysUi ? S_RD_USE_KEYS : S_RD_USE;
    rdUseShown = true;
    sfxPlay(SFX_RD_READY);
    gBacklightFlashUntil = now + 200;
  }
  if (ev & RDE_NUDGE) sfxPlay(SFX_RD_NUDGE);  // one kept, and one near the ridge: its button jumps (rdDraw())
  if (ev & RDE_SPECIAL) {
    snprintf(b, sizeof(b), "%s!", MOVE_TBL[rdSpMove].name);
    rushSay(b, 0, 5, 1100);
    sfxPlay(SFX_EVOLVE);
    gBacklightFlashUntil = now + 220;
  }
  if (ev & RDE_PAST) {
    snprintf(b, sizeof(b), T(S_RD_PAST_FMT), dexName(rd.pastDex));
    rushSay(b, 2, 6);
    sfxPlay(SFX_DENY);
    gBacklightFlashUntil = now + 120;
  }
  if (ev & RDE_KO) {
    if (!(ev & RDE_READY)) sfxPlay(SFX_PLAY);  // (the fanfare's enough)
  } else if (ev & RDE_HIT) sfxPlay(ev & RDE_SUPER ? SFX_FISH_HOOK : SFX_TAP);
  if (ev & RDE_END) {
    rdNewHi = rd.score > pet.rushHi;
    pet.rushResult(rd.score, rd.meDex, rd.wave);  // the reward, the record and the board's best only at the end
    scoreReport(GAME_RUSH);  // V2: the leaderboard
    sfxPlay(rdNewHi ? SFX_MEDAL : SFX_BYE);
    rdOverT = now | 1;
    Serial.printf("rushdefend: %lu (wave %u, %.0f s, %u knocked out, %u specials)\n", (unsigned long)rd.score,
                  (unsigned)rd.wave, rd.t, (unsigned)rd.kos, (unsigned)rd.specials);
  }
}

// the special, if it's ready (a tap on its button, the Knomi's button, Space)
void rushSpecial() {
  if (!rdOpen || rdOverT || introUp()) return;
  v2PlayInputAt = millis();
  rdEvents(rdSpecial(rd));
}
// a finger down: on the special's button once it's full, the special; anywhere else (the bar still filling too) it
// steers (renderRush(): playerTilt())
void rushTouchDown(int16_t x, int16_t y) {
  rdBtnTouch = false;
  if (!rdOpen || rdOverT) return;
  if (rd.charges && rdBtnHit(rdBtnAt, x, y)) {
    rdBtnTouch = true;
    rushSpecial();
  }
}
// the Knomi's button (Space on a computer): the card's READY, GO!; then the special
void rushButton() {
  if (!rdOpen || rdOverT) return;
  if (introUp()) {
    introDismiss(0, -1);
    return;
  }
  rushSpecial();
}

void renderRush() {
  if (pet.ceremony) {
    closeRush();
    return;
  }
  rdSpritesFrame();  // (one sprite may be unpacked this frame)
  uint32_t now = millis();
  float dt = (now - rdLast) / 1000.0f;
  rdLast = now;
  if (dt > 0.1f) dt = 0.1f;  // a stall (a flash save) mustn't make them leap ahead
  if (!introPaused() && !rdOverT) {
    if (!wasPressed) rdBtnTouch = false;
    float tilt = wasPressed && rdBtnTouch ? 0 : playerTilt();  // (a finger that let the special go doesn't steer)
    if (rdBot) {
      if (rdBotSpecial(rd)) rdEvents(rdSpecial(rd));
      tilt = rdBotTilt(rd, rdBotState, dt, rdBotRnd);
    }
    rdEvents(rdStep(rd, dt, tilt, tiltBySensor && !rdBot && !(wasPressed && rdBtnTouch)));
    if (rd.phase == RDP_PLAY) lastInteract = now;  // a wave coming keeps the screen awake
  }
#if HAS_MUSIC
  musicTempo(1.0f + (rd.wave > 12 ? 12 : rd.wave) * 0.015f);  // its song a little faster each wave
#endif
  if (!introCardDropping()) rdSpritesWarmOne(rd);  // the sprites in play, one a frame: under the landed card, at a wave's start
  if (introCardDropping() && !rdPicsReady()) {
    rdWaiting();  // (the scene painted once the card has landed: painted at once, it held the card's first frame)
  } else {
    const char *say = nullptr;
    float k = 0;
    // (signed: a word said this frame has a time a millisecond past the frame's now; unsigned, that was a wrap-around,
    // its time over at once, and a word was shown or not by chance: "It stops saying 'wave clear'")
    int32_t said = rdSayT ? (int32_t)(now - rdSayT) : 0;
    if (rdSayT && said >= (int32_t)rdSayMs) rdSayT = 0, rushSayNext(), said = 0;
    if (rdSayT) say = rdSayBuf, k = (said < 0 ? 0 : said) / (float)rdSayMs;
    rdDraw(rd, pmd, now, say, k, rdSayCol, MOVE_TBL[rdSpMove].name, T(rdReadySub), rdBtnAt);
  }
  if (rdOverT) {  // the end: the score, the record, the joy, as every game shows it
    char big[16], rec[32], top[24];
    snprintf(big, sizeof(big), "%lu", (unsigned long)rd.score);
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), (unsigned)pet.rushHi);
    snprintf(top, sizeof(top), T(S_RD_WAVE_FMT), (unsigned)rd.wave);
    v2GameResult(gameLabel(GAME_RUSH), top, big, rdNewHi && rd.score > 0, rec, rd.score >= 2500 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  }
  drawIntroCard();
  gfx->flush();
}

// ---------- PikaSurf ----------
// Yours surfs down the screen near the top, the water rushing up past it; rocks come up in three lanes
// and Pikachu rides alongside until he pulls ahead (surf.h). Steered like Berry Drop: tilting, the arrow
// keys, or a finger held where it should go. One rock and it's over, as in Rock Hopper.
void startSurf() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || !pmd.loaded) { sfxPlay(SFX_DENY); return; }
  surfStart(surf, esp_random());
  surfPika.load(25, false);  // without his sprite he still surfs, unseen
  surfOpen = true;
  surfNewHi = false;
  surfOverT = 0;
  surfLast = millis();
  tiltZero();
  uint8_t fit = pmdFitScale(pmd, PMD_IDLE, 80, 80);  // a big one must not hide what is coming
  surfScale = fit > 3 ? 3 : fit;
}

void closeSurf() {
  surfOpen = false;
  surfDuel = false;
  introCard = -1;
  surfBot = false;
  surfPika.unload();
}

void surfTap() {
  if (surfDuel) {
    if (surfDuelDoneT && millis() - surfDuelDoneT > 1200) surfDuelEnd();  // time to read who won
    return;
  }
  if (surfOverT && millis() - surfOverT > 800) {  // time to read the result
    closeSurf();
    gameEndToMenu(4);
  }
}

// ---- PikaSurf against a buddy
void surfDuelStart() {
  startSurf();
  if (!surfOpen) {
    buddyNetSend(buddyMsg(BM_LEAVE));
    buddyEndSession();
    return;
  }
  surfStart(surf, bsId);                // the same course on both boards
  surf.pikaY = SURF_PIKA_GONE_Y + 100;  // no Pikachu: the buddy rides alongside
  surfPika.unload();
  surfPika.load(bPeers[bCur].dex, bPeers[bCur].shiny);
  surfDuel = true;
  surfTheirDone = false;
  surfTheir10 = 0;
  surfDuelT = surfTheirMsgT = millis();
  surfSendT = surfTheirCrashT = surfDuelDoneT = 0;
  surfTheirX = surfTheirShownX = SURF_CX + SURF_PIKA_DX;
  surfAcc = 0;
  buddyReadyStart(CARD_DUEL);
  Serial.printf("buddy: pikasurf vs #%d\n", bPeers[bCur].dex);
}

void surfDuelSend() {
  BuddyMsg m = buddyMsg(BM_SURF);
  m.kind = BK_SURF;
  m.hp = (uint16_t)surf.x;
  float t10 = surf.t * 10;
  m.atk = t10 > 65000 ? 65000 : (uint16_t)t10;
  m.move = surf.dead ? 1 : 0;
  buddyNetSend(m);
}

// their time now: as they last said, and on from there while they're still surfing
float surfTheirT(uint32_t now) {
  float t = surfTheir10 / 10.0f;
  if (!surfTheirDone && now - surfDuelT >= SURF_DUEL_READY_MS) t += (now - surfTheirMsgT) / 1000.0f;
  return t;
}

void surfDuelHandle(const BuddyMsg &m) {
  if (!surfOpen || !surfDuel) return;
  if (m.atk) bReadyTheirs = true;  // their clock runs: they're surfing
  surfTheirMsgT = millis();
  surfTheirX = m.hp;
  surfTheir10 = m.atk;
  if (m.move && !surfTheirDone) {
    surfTheirDone = true;
    surfTheirCrashT = millis();
    if (!surf.dead) sfxPlay(SFX_HEART);  // they're out: you've won once you crash
    Serial.printf("buddy: pikasurf, they crashed at %.1f s\n", m.atk / 10.0f);
  }
}

// sends where you are; false when they've been silent too long (they've gone: the duel closes)
bool surfDuelTick(uint32_t now) {
  if (!buddyGameReady()) surfDuelT = now;  // "get ready" counts from when both have pressed Ready, GO!
  if (now - surfSendT >= SURF_DUEL_SEND_MS && (!surfDuelDoneT || now - surfDuelDoneT < 3000)) {  // (V2: its end waits, quiet)
    surfSendT = now;
    surfDuelSend();
  }
  if (now - surfTheirMsgT > SURF_DUEL_GONE_MS && !surfDuelDoneT) {
    Serial.printf("buddy: pikasurf, nothing from them for %lu ms\n", (unsigned long)(now - surfTheirMsgT));
    buddySetNote(S_BUDDY_LEFT_FMT);
    closeSurf();
    buddyEndSession();
    return false;
  }
  return true;
}

// both have crashed: who lasted longer, and the reward of any game with a buddy
void surfDuelFinish() {
  surfDuelDoneT = millis();
  uint16_t mine10 = (uint16_t)(surf.t * 10);
  int out = surfDuelOutcome(mine10, surfTheir10);
  uint8_t a = surf.t / 4 > 10 ? 10 : (uint8_t)(surf.t / 4);  // as many points as the other games give
  uint8_t b = out > 0 ? (a ? a - 1 : 0) : out < 0 ? a + 1 : a;
  if (out > 0 && !a) a = 1;
  pet.showdownResult(a, b);
  sfxPlay(out > 0 ? SFX_MEDAL : SFX_LEVEL);
  Serial.printf("buddy: pikasurf over, %.1f s against %.1f s\n", surf.t, surfTheir10 / 10.0f);
}

// done: back to Play together, where the next game can be picked (home if the buddy has gone)
void surfDuelEnd() {
  closeSurf();
  buddyEndSession();
  bool back = bPeers[bCur].on && !pet.isEgg() && !pet.sleeping && !pet.ceremony && !choiceKind;
  if (back) openPlayMenu();
  Serial.printf("buddy: pikasurf done, back to %s\n", back ? "Play together" : "home");
}

// the words over a duel: getting ready; their crash; yours, while they surf on; and who won
void drawSurfDuelText(uint32_t now) {
  char b[72];  // the waiting line in Japanese, with a long name, takes 54
  snprintf(b, sizeof(b), "%us", (unsigned)surf.t);
  if (!surfDuelDoneT) {
    surfText(b, 4, 22, UI_WHITE);
    snprintf(b, sizeof(b), "%s %us", buddyName(), (unsigned)surfTheirT(now));
    surfText(b, 2, 58, UI_WHITE);
  }
  if (!buddyGameReady()) {
    if (introCard < 0) surfText(T(S_BUDDY_WAITING), 3, 240, UI_WHITE);  // their Ready, GO! still to come
  } else if (now - surfDuelT < SURF_DUEL_READY_MS) {
    surfText(T(S_SD_READY), 3, 240, UI_WHITE);
  } else if (surfDuelDoneT) {  // who won, and both times
    int out = surfDuelOutcome((uint16_t)(surf.t * 10), surfTheir10);
    if (out > 0) strlcpy(b, T(S_SD_WIN), sizeof(b));
    else if (out < 0) snprintf(b, sizeof(b), T(S_SD_LOSE_FMT), buddyName());
    else strlcpy(b, T(S_SD_DRAW), sizeof(b));
    surfText(b, 3, 206, out > 0 ? UI_BAR_WARN : UI_WHITE);
    snprintf(b, sizeof(b), "%s %us", T(S_SD_YOU_LBL), (unsigned)surf.t);
    surfText(b, 2, 250, UI_WHITE);
    snprintf(b, sizeof(b), "%s %us", buddyName(), (unsigned)(surfTheir10 / 10));
    surfText(b, 2, 276, UI_WHITE);
  } else if (surf.dead) {  // out first: you lose, and wait for them to finish
    surfText(T(S_DUEL_LOSE), 4, 200, UI_WHITE);
    snprintf(b, sizeof(b), T(S_DUEL_WAIT_FMT), buddyName());
    gfx->setTextColor(C565(0x0c, 0x24, 0x48));
    drawWrapped(b, 2, 320, 254, 22, true);  // its shadow, then the words
    gfx->setTextColor(UI_WHITE);
    drawWrappedAt(b, 2, 320, CX - 2, 252, 22, true);
  } else if (surfTheirDone && now - surfTheirCrashT < 2500) {  // they're out: you've won once you crash
    snprintf(b, sizeof(b), T(S_DUEL_CRASHED_FMT), buddyName());
    surfText(b, 2, 250, UI_BAR_WARN);
  }
}

// the water, rushing up: deep blue, broad swells, and streaks of foam at the water's speed
void drawSurfWater(float dist, bool night) {
  (void)night;
  v2SurfWater(dist, v2HourTod());  // V2: bands, crests and specks, graded by the hour
}

// the foam a board leaves behind it, up the screen: a V opening from its tail
void drawSurfWake(int x, int tailY, uint32_t now, bool night) {
  uint16_t foam = night ? C565(0xc8, 0xdc, 0xf0) : UI_WHITE;
  for (int i = 0; i < 6; i++) {
    int dy = 6 + i * 11, dx = 4 + i * 6, w = i < 3 ? 6 : 4;
    int wob = ((now / 80 + i) & 1) * 2;
    gRect(SNAP2(x - dx - w - wob), SNAP2(tailY - dy), w, 4, foam);
    gRect(SNAP2(x + dx + wob), SNAP2(tailY - dy), w, 4, foam);
  }
}

// a rock: foam piling up under it where the water hits, and parting along its sides
void drawSurfRock(int x, int y, bool night) {
  uint16_t foam = night ? C565(0xc8, 0xdc, 0xf0) : UI_WHITE;
  gFillCircle(x, y + 10, 34, foam);
  for (int i = 0; i < 3; i++) {  // spray thrown up and out on either side
    gRect(SNAP2(x - 38 - i * 6), SNAP2(y - 6 - i * 10), 4, 4, foam);
    gRect(SNAP2(x + 34 + i * 6), SNAP2(y - 6 - i * 10), 4, 4, foam);
  }
  drawMap(SPR_SURF_ROCK, 14, x - 35, y - 38, 5, false);
}

// a rider on its board, the board's middle at (x, y); feet on the board, looking down the screen
void drawSurfRider(PmdMon &m, const char *const *board, int bs, int x, int y, uint8_t act, uint8_t scale, uint32_t now, bool night) {
  drawSurfWake(x, y - 12 * bs, now, night);
  drawMap(board, 24, x - 12 * bs, y - 12 * bs, bs, false);
  if (!m.loaded) return;
  if (!m.has(act)) act = PMD_IDLE;
  gPmdForceScale = scale;
  drawPmdActM(m, act, x, y + 2 * bs, now, true, false, scale);  // feet just past the middle: the nose shows ahead
  gPmdForceScale = 0;
}

// text with a dark shadow: it reads on the water, day or night
void surfText(const char *s, uint8_t size, int y, uint16_t color) {
  setSize(size);
  gfx->setTextColor(C565(0x0c, 0x24, 0x48));
  setCur(centerX(s, size) + 2, y + 2);
  printT(s);
  gfx->setTextColor(color);
  setCur(centerX(s, size), y);
  printT(s);
}

void renderSurf() {
  if (pet.ceremony || !pmd.loaded) {
    if (surfDuel) buddyNetSend(buddyMsg(BM_LEAVE));
    closeSurf();
    return;
  }
  uint32_t now = millis();
  if (surfDuel && !surfDuelTick(now)) return;  // they've gone

  if (introPaused() || (surfDuel && now - surfDuelT < SURF_DUEL_READY_MS)) {
    surfLast = now;  // under its card (or while getting ready) the water waits
  } else if (!surf.dead) {
    float tilt = surfBot ? surfBotTilt(surf) : playerTilt();
    surfAcc += (now - surfLast) / 1000.0f;
    if (surfAcc > 0.12f) surfAcc = 0.12f;  // a stall (a flash save) must not crash you
    surfLast = now;
    while (surfAcc >= SURF_FIXED_DT && !surf.dead) {
      surfStep(surf, SURF_FIXED_DT, tilt, !surfBot && tiltBySensor);  // (a gentle tilt settles it in the open lane)
      surfAcc -= SURF_FIXED_DT;
    }
    if (surf.dead && surfDuel) {
      sfxPlay(SFX_DENY);
      surfDuelSend();  // they hear it at once
      Serial.printf("pikasurf duel: crashed at %.1f s\n", surf.t);
    } else if (surf.dead) {
      uint16_t secs = (uint16_t)surf.t;
      surfNewHi = secs > pet.surfHi;
      pet.surfResult(secs);  // the reward and record only when it really ends
      scoreReport(4);  // V2: the leaderboard
      sfxPlay(surfNewHi ? SFX_MEDAL : SFX_DENY);
      surfOverT = millis();
      Serial.printf("pikasurf: %u s\n", secs);
    }
  }
  if (surfDuel && surf.dead && surfTheirDone && !surfDuelDoneT) surfDuelFinish();

  int hh = sceneHour();
  bool night = hh < 6 || hh >= 20;
  drawSurfWater(surf.dist, night);
  for (auto &r : surf.rows)
    if (r.on)
      for (int i = 0; i < 3; i++)
        if (r.lanes >> i & 1) {
          if (i != 1) drawSurfRock(surfEdgeRockX(r, i), (int)r.y, night);  // (an outer lane's: its partner by the edge)
          drawSurfRock(surfRockX(r, i), (int)r.y, night);
        }
  if (surfDuel && !surfDuelDoneT) {  // the buddy: level with yours while you both surf, falling behind once they've crashed
    float want = surfTheirX;  // where they are, but never hidden right behind yours: alongside, as Pikachu rides
    if (fabsf(want - surf.x) < 70) want = surf.x + (surf.x < SURF_CX ? 70 : -70);
    float step = 600.0f * 0.04f, d = want - surfTheirShownX;
    surfTheirShownX += d > step ? step : d < -step ? -step : d;
    int ty = SURF_PET_Y + (int)(surfDistAt(surfTheirT(now)) - surfDistAt(surf.t));
    if (ty > -70 && ty < 540)
      drawSurfRider(surfPika, SPR_SURF_BOARD_P, 3, (int)surfTheirShownX, ty, surfTheirDone ? PMD_HURT : PMD_IDLE, 2, now, night);
  } else if (surf.pikaY < SURF_PIKA_GONE_Y) {
    drawSurfRider(surfPika, SPR_SURF_BOARD_P, 3, (int)surf.pikaX, (int)surf.pikaY, PMD_IDLE, 2, now, night);
  }
  if (!surfDuel || !surfDuelDoneT)  // V2: at a duel's end the two stand face to face instead (v2SurfDuelResult())
  drawSurfRider(pmd, SPR_SURF_BOARD, 4, (int)surf.x, SURF_PET_Y, surf.dead ? PMD_HURT : PMD_IDLE, surfScale, now, night);

  char b[24];
  if (surfDuel) {
    if (surfDuelDoneT) v2SurfDuelResult();  // V2: as the other games with a buddy end, PLAY AGAIN! and the X
    else
    drawSurfDuelText(now);
    drawIntroCard();
    gfx->flush();
    return;
  }
  snprintf(b, sizeof(b), "%us", (unsigned)surf.t);
  if (surfOverT) {  // V2: the result in a panel over the dimmed water
    char rec[24];
    snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.surfHi);
    v2GameResult(gameLabel(4), nullptr, b, surfNewHi, rec, surf.t >= 30 ? T(S_GREAT_JOY) : T(S_PLUS_JOY));
  } else
  if (surfOverT) {  // the result over the water, under yours
    surfText(b, 5, 214, UI_WHITE);
    if (surfNewHi) {
      surfText(T(S_NEW_RECORD), 2, 264, UI_BAR_WARN);
    } else {
      snprintf(b, sizeof(b), T(S_RECORD_FMT), pet.surfHi);
      surfText(b, 2, 264, UI_WHITE);
    }
    surfText(surf.t >= 30 ? T(S_GREAT_JOY) : T(S_PLUS_JOY), 2, 290, UI_WHITE);
  } else {
    surfText(b, 4, 22, UI_WHITE);
    snprintf(b, sizeof(b), T(S_REC_FMT), pet.surfHi);
    surfText(b, 2, 58, UI_WHITE);
    if (surf.t < 3) surfText(T(S_TILT_HINT), 2, 250, UI_WHITE);
  }
  drawIntroCard();  // its how-to-play card, while it is up
  gfx->flush();
}

// ---------- pet card (vertical swipe) ----------

// x where the card's bars start. It was fixed at 150, which was plenty
// for 3-character Latin labels but not for the wider Japanese ones:
// こうげき ran into the bar. It is computed from the longest label
// so the four bars stay aligned in any language, with the
// original value as a floor (so nothing changes in Latin languages).
// Requires text size 2 to be already set, because textW() needs it.
static int statBarX() {
  const StrId ids[] = { S_STAT_HP, S_STAT_ATK, S_STAT_DEF, S_STAT_SPE, S_STAT_WGT, S_VIN };
  int width = 0;
  for (StrId id : ids) {
    int w = textW(T(id), 2);
    if (w > width) width = w;
  }
  int x = 96 + width + 12;   // 12 px of space between label and bar
  return x < 150 ? 150 : x;
}

void drawCardStat(int y, const char *label, uint16_t val, uint16_t maxBar, uint16_t color) {
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(96, y);
  printT(label);
  char num[8];
  snprintf(num, sizeof(num), "%u", val);
  setCur(330, y);
  printT(num);
  int bx = statBarX();
  int bw = 310 - bx;   // the bar always ends at 310, leaving space before the number
  int fw = (int)val * bw / maxBar;
  if (fw > bw) fw = bw;
  gFillRR(bx, y + 2, bw, 11, 3, UI_TRACK);
  if (fw > 2) gFillRR(bx, y + 2, fw, 11, 3, color);
}

// ---------- the time screen (swipe down) ----------
// Network time (the Knomi on Wi-Fi) and the computer's clock (Mac, Windows, the web) only show the
// time: there is nothing to set. Without network time (a Knomi off Wi-Fi, the Waveshare board) the
// user sets their LOCAL time by eye, and the firmware uses it as is. Setting it never applies time
// away, and the game's day (Pet::advanceDay) won't move on faster than the hours it lives.

// network time now for the console (the Waveshare board has none)
uint32_t clockUtcNow() {
#ifdef BOARD_KNOMI_V2
  return clockUtc();
#else
  return 0;
#endif
}

// a clock the user can't set here: shown, not edited
bool clockLocked() {
#ifdef BOARD_HOST
  return true;  // the computer's own clock: the system sets it
#else
  return clockFromNetwork();
#endif
}

// copies the current time into the editor. The clock comes first: lastSeenEpoch is only recorded every 30 s.
void clockLoadNow() {
  uint32_t e = rtcEpoch();
  if (!e) e = pet.lastSeenEpoch;
  clockH = (e / 3600) % 24;
  clockM = (e / 60) % 60;
  clockEdited = false;
}

void openClock() {
  clockLoadNow();
  clockPage = 0;
  tzPickOpen = false;
  soundOpen = false;
  clockOpen = true;
}

// The new time goes on whichever day is nearer to the clock's: after a night unplugged (a Knomi
// without Wi-Fi wakes on the time it was saved at), 9 PM -> 8 AM means the next morning.
void applyClock() {
  uint32_t base = rtcEpoch() ? rtcEpoch() : pet.lastSeenEpoch;
  uint32_t e = (base / 86400) * 86400 + (uint32_t)clockH * 3600 + (uint32_t)clockM * 60;
  if (e + 43200 < base) e += 86400;
  else if (e > base + 43200) e -= 86400;
  rtcSetEpoch(e);
  pet.setClock(e);
  clockOpen = false;
}

// The classic font for a moment, in every language: the CJK one has no big sizes, so big digits
// would come out small. Returns whether to put the language's font back (classicFontEnd).
bool classicFontBegin() {
  bool cjk = gCjkFont;
  if (cjk) {
    gfx->setFont();
    gfx->setUTF8Print(false);
    gFontAscent = 0;
    gCjkFont = false;
  }
  return cjk;
}
void classicFontEnd(bool cjk) {
  if (cjk) applyLangFont();
}

// the big h:mm and AM/PM of the time screens (shown in 12-hour format; inside it is still 24). size: the digits'
// (the ink is 7 rows of it from y down), AM/PM at 4 with their bottoms level
void drawBigTimeAt(int h24, int m, int size, int y) {
  bool cjk = classicFontBegin();
  char t[8];
  snprintf(t, sizeof(t), "%d:%02d", clock12Hour(h24), m);
  // centred as one group, whatever the digits: "4:27 PM" and "12:05 AM" alike. The widths leave out the
  // blank column after the last letter, so what shows is what's centred
  {  // V2: even sizes, so each font pixel lands whole on the Knomi (7 and 3 were soft)
    int tw = textW(t, size) - size, aw = textW("AM", 4) - 4, gap = size * 3 / 2;
    int x0 = CX - (tw + gap + aw) / 2;
    if (t[0] == '1') x0 -= size / 2;
    setSize(size);
    setCur(x0, y);
    printT(t);
    setSize(4);
    setCur(x0 + tw + gap, y + (size - 4) * 8);
    printT(h24 < 12 ? "AM" : "PM");
  }
  classicFontEnd(cjk);
}

#ifdef BOARD_KNOMI_V2
// ---- the time zone picker (the Knomi's: network time is UTC). The preview shows the time in each
// city, so the right one is simply the one that shows the time on the wall.
// "UTC-5", "UTC+5:30": the offset of local time from UTC, in seconds
void fmtUtcOffset(char *b, size_t n, int32_t off) {
  int32_t a = off < 0 ? -off : off;
  if (a % 3600) snprintf(b, n, "UTC%c%d:%02d", off < 0 ? '-' : '+', (int)(a / 3600), (int)(a % 3600 / 60));
  else snprintf(b, n, "UTC%c%d", off < 0 ? '-' : '+', (int)(a / 3600));
}

void tzPickerOpen() {
  int i = clockTzIndex();
  tzPickIdx = i >= 0 ? i : TIME_ZONE_DEFAULT;
  tzPickOpen = true;
}

void renderTzPicker() {
  v2TzPicker();
  gfx->flush();
  return;
}

void tzPickStep(int d) {
  int i = tzPickIdx + d;
  if (i < 0 || i >= TIME_ZONE_COUNT) return;
  tzPickIdx = i;
  sfxPlay(SFX_TAP);
}

void tzPickerTap(int16_t x, int16_t y) {
  if (closeHit(x, y)) {  // back to the time, nothing changed
    sfxPlay(SFX_TAP);
    tzPickOpen = false;
    return;
  }
  if (int d = pageArrowAt(x, y, tzPickIdx, TIME_ZONE_COUNT, TZ_ARROW_Y)) {
    tzPickStep(d);
    return;
  }
  if (y >= 340 && y <= 388 && x >= 133 && x <= 333) {
    sfxPlay(SFX_TAP);
    clockSetTz(tzPickIdx);
    pet.setClock(rtcEpoch());  // the hours move, no time passes; the day waits its 12 hours as always
    clockLoadNow();
    tzPickOpen = false;
  }
}

#endif

// language pills centered on y; fills the active one
#define LANG_PILL_Y 296
#define LANG_PILL_H 30
#if HAS_MUSIC
#define LANG_PILL_X 185          // language pill (cycles through LANG_COUNT on tap): in the middle without SND's
#else
#define LANG_PILL_X 336          // language pill (cycles through LANG_COUNT on tap)
#endif
#define LANG_PILL_W 96
static const char *const LANG_CODES[LANG_COUNT] = { "ES", "EN", "FR", "DE", "IT", "PT", "JA", "KO" };

#ifdef BOARD_KNOMI_V2

// password keyboard key at those coordinates, -1 if none
int wifiKeyAt(int16_t x, int16_t y) {
  return v2KbAtZ(wifiKbLayer, x, y);  // V2: the key's character, or one of its own codes (as zoomed, if it is)
}

#define WIFI_ROWS 5
static_assert(WIFI_ROWS == V2_SLIDE_WIFI_ROWS, "slide_v2.h counts the Wi-Fi list's pages with this");
#define WIFI_ROW_Y 88
#define WIFI_ROW_H 48

void settingsTap(int16_t x, int16_t y) {
  switch (wifiSetupState()) {
    case WS_OFF:
      if (x >= 96 && x <= 370 && y >= SET_WIFI_BTN_Y && y <= SET_WIFI_BTN_Y + SET_BTN_H) {
        sfxPlay(SFX_TAP);
        wifiListPage = 0;
        wifiSetupStart();
      } else if (x >= 96 && x <= 370 && y >= UPD_BTN_Y && y <= UPD_BTN_Y + SET_BTN_H) {
        sfxPlay(SFX_TAP);
        if (otaState() == OTA_AVAILABLE) startUpdate(false);
        else checkUpdate();
      } else if (x >= 96 && x <= 370 && y >= AUTO_ROW_Y && y <= AUTO_ROW_Y + AUTO_ROW_H) {
        sfxPlay(SFX_TAP);
        autoUpdateSet(!autoUpdate);
        screenKeyValid = false;
      }
      break;
    case WS_LIST: {
      if (int a = pageArrowAt(x, y, wifiListPage, (wifiSetupNetCount() + WIFI_ROWS - 1) / WIFI_ROWS, V2_PAGE_ARROW_Y)) {
        sfxPlay(SFX_TAP);  // V2: the side buttons turn the list's pages
        wifiListPage += a;
        break;
      }
      int pages = (wifiSetupNetCount() + WIFI_ROWS - 1) / WIFI_ROWS;
      if (y >= WIFI_ROW_Y && y < WIFI_ROW_Y + WIFI_ROWS * WIFI_ROW_H) {
        sfxPlay(SFX_TAP);
        wifiKbLayer = 0;
        v2KbZoomX = -1;  // V2: the whole keyboard first
        wifiSetupPick(wifiListPage * WIFI_ROWS + (y - WIFI_ROW_Y) / WIFI_ROW_H);
      } else if (y >= 334 && y <= 376) {
        if (x < 170) { if (wifiListPage > 0) wifiListPage--; }
        else if (x > 296) { if (wifiListPage + 1 < pages) wifiListPage++; }
        else { wifiListPage = 0; wifiSetupRescan(); }
      } else if (y > 376) {
        wifiSetupStop();
      }
      break;
    }
    case WS_PASS: {
      v2WifiKbTap(x, y);  // V2: its own keys
      break;
    }
    default: break;
  }
}

void renderWifiList() {
  setSize(2);
  gfx->setTextColor(UI_INK);
  setCur(centerX("Wi-Fi", 2), 56);
  printT("Wi-Fi");
  int n = wifiSetupNetCount();
  int pages = (n + WIFI_ROWS - 1) / WIFI_ROWS;
  if (pages == 0) pages = 1;
  if (wifiListPage >= pages) wifiListPage = pages - 1;
  for (int r = 0; r < WIFI_ROWS; r++) {
    int idx = wifiListPage * WIFI_ROWS + r;
    if (idx >= n) break;
    int y = WIFI_ROW_Y + r * WIFI_ROW_H;
    gFillRR(62, y, 342, WIFI_ROW_H - 6, 8, UI_WHITE);
    gDrawRR(62, y, 342, WIFI_ROW_H - 6, 8, UI_INK);
    char line[28];
    strlcpy(line, wifiSetupNet(idx), sizeof(line));
    gfx->setTextColor(UI_INK);
    setCur(centerX(line, 2), y + 13);
    printT(line);
  }
  // pages and rescan
  gfx->setTextColor(UI_INK);
  gFillRR(96, 334, 70, 40, 10, wifiListPage > 0 ? UI_WHITE : UI_BG_DAY);
  gDrawRR(96, 334, 70, 40, 10, UI_INK);
  setCur(125, 347);
  printT("<");
  gFillRR(176, 334, 114, 40, 10, UI_WHITE);
  gDrawRR(176, 334, 114, 40, 10, UI_INK);
  setCur(centerX("SCAN", 2), 347);
  printT("SCAN");
  gFillRR(300, 334, 70, 40, 10, wifiListPage + 1 < pages ? UI_WHITE : UI_BG_DAY);
  gDrawRR(300, 334, 70, 40, 10, UI_INK);
  setCur(329, 347);
  printT(">");
  gFillRR(150, 384, 166, 40, 10, UI_TRACK);
  setCur(centerX(T(S_CANCEL), 2), 396);
  printT(T(S_CANCEL));
}

void renderWifiKeyboard() {
  gfx->setTextColor(UI_INK);
  setSize(2);
  char title[28];
  snprintf(title, sizeof(title), "< %.24s", wifiSetupSsid());
  setCur(centerX(title, 2), 54);
  printT(title);
  gFillRR(58, 84, 350, 40, 8, UI_WHITE);
  gDrawRR(58, 84, 350, 40, 8, UI_INK);
  // the typed text is visible: on such a small screen, getting it right without seeing it is impossible. Only the end.
  const char *pass = wifiSetupPass();
  size_t len = strlen(pass);
  setCur(68, 98);
  printT(len ? (len > 27 ? pass + len - 27 : pass) : "_");

  bool ready = wifiSetupCanSubmit();
  for (int i = 0; i < 30; i++) {
    int x = KB_X + (i % KB_COLS) * KB_W, y = KB_Y + (i / KB_COLS) * KB_H;
    char c = i < KB_CHAR_KEYS ? kbLayerChar(wifiKbLayer, i) : 0;
    if (i < KB_CHAR_KEYS && !c) continue;
    uint16_t bg = i < KB_CHAR_KEYS ? UI_WHITE : (i == 29 ? (ready ? UI_BAR_OK : UI_TRACK) : UI_BAR_WARN);
    if (i == wifiKbHover) bg = TYPE_ACCENT[TY_WATER];
    gFillRR(x, y, KB_W - 6, KB_H - 6, 6, bg);
    gDrawRR(x, y, KB_W - 6, KB_H - 6, 6, UI_INK);
    gfx->setTextColor(UI_INK);
    if (i < KB_CHAR_KEYS && c != ' ') {
      setCur(x + KB_W / 2 - 9, y + KB_H / 2 - 10);
      printT(c);
    } else {
      const char *lab = i < KB_CHAR_KEYS ? "sp" : i == KB_CHAR_KEYS ? KB_LAYER_NEXT[wifiKbLayer] : i == 28 ? "<-" : "OK";
      setCur(x + (KB_W - 6 - (int)strlen(lab) * 12) / 2, y + KB_H / 2 - 10);
      printT(lab);
    }
  }

  // the key under the finger, large and above the field: the finger covers the real one
  if (wifiKbHover >= 0) {
    char big[4] = "";
    if (wifiKbHover < KB_CHAR_KEYS) {
      char c = kbLayerChar(wifiKbLayer, wifiKbHover);
      if (c == ' ') strlcpy(big, "sp", sizeof(big));
      else if (c) big[0] = c;
    } else {
      strlcpy(big, wifiKbHover == KB_CHAR_KEYS ? KB_LAYER_NEXT[wifiKbLayer] : wifiKbHover == 28 ? "<-" : "OK", sizeof(big));
    }
    if (big[0]) {
      gFillRR(CX - 62, 34, 124, 92, 14, TYPE_ACCENT[TY_WATER]);
      gfx->setTextColor(UI_WHITE);
      setSize(6);
      setCur(CX - (int)strlen(big) * 18, 54);
      printT(big);
    }
  }
}

// ---------- Wi-Fi updates (ota_update.h) ----------
// Before a restart: the XL's backlight off, so the panel's picture with no signal, from the restart to the new
// start's first frame, isn't seen. (Not held off through it with gpio_hold_en: a start that doesn't let go of the
// line, an older firmware, a rollback, stayed dark. Fedor, 2026-12-12: "Clean, but it's dark now".) Elsewhere nothing
void boardBeforeRestart() {
#ifdef BOARD_WS21
  panel->setBrightness(0);
  delay(20);  // (a whole PWM period at 0)
#endif
}
// the auto-update switch, read at start and saved when it's changed (by the settings page or an app)
void holidaysLoad() {
  Preferences p;
  p.begin("opts", true);
  holidaysOn = p.getBool("hol", true);
  p.end();
}
void holidaysSet(bool on) {
  holidaysOn = on;
  Preferences p;
  p.begin("opts", false);
  p.putBool("hol", on);
  p.end();
}
void autoUpdateLoad() {
  Preferences p;
  p.begin("opts", true);
  autoUpdate = p.getBool("aupd", true);
  p.end();
}
void autoUpdateSet(bool on) {
  autoUpdate = on;
  Preferences p;
  p.begin("opts", false);
  p.putBool("aupd", on);
  p.end();
}
void checkUpdate() {
  otaChecking = true;
  renderSettings();  // the check blocks: show it's working first
  otaCheck(FW_VERSION);
  otaChecking = false;
  screenKeyValid = false;
}

// the screen while installing: the loop is held until it restarts
void drawUpdateProgress(uint8_t pct) {
  static int8_t shown = -1;
#ifdef BOARD_WS21
  // The XL, all through an update (ota_update.cpp otaWritingFlash()): while the flash is written its screen can't be
  // refilled, and the panel's picture breaks up, whatever is drawn (Fedor's video, 2026-11-30: the update's screen torn
  // into copies of itself; 2026-12-12, a screen alike on every row, then one all one colour: "It was fine until about
  // half way, then the screen got all jumbled up", "Now it got jumbled at the very end. But the green bar filled it
  // fine", "Right as it turned all green"). So: the whole screen filling green from the left while it downloads
  // (nothing is written then), and from the first write (otaFlashTouched()) the backlight off, through the restart
  // (boardBeforeRestart()) to the new start's first frame. A write that fails puts it back (startUpdate()). The panel's
  // rows are made whole for the fill (ws21PlainScreen())
  if (otaWritingFlash() != gWs21Plain) {
    shown = -1;
    ws21PlainScreen(otaWritingFlash());
  }
  if (gWs21Plain) {
    if (otaFlashTouched()) {
      if (shown != 101) {
        shown = 101;
        panel->setBrightness(0);
        gBacklightNow = 0;
      }
      return;
    }
    if (pct == shown) return;
    shown = pct;
    const int x = SNAP2(LCD_WIDTH * pct / 100);
    if (x > 0) gRect(0, 0, x, LCD_HEIGHT, UI_BAR_OK);
    if (x < LCD_WIDTH) gRect(x, 0, LCD_WIDTH - x, LCD_HEIGHT, UI_BG_DAY);
    gfx->flush();
    return;
  }
#endif
  if (pct == shown) return;
  shown = pct;
  gfx->fillScreen(UI_BG_DAY);  // to the edge: no black ring
  char b[32];
  snprintf(b, sizeof(b), T(S_UPD_BUSY_FMT), pct);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(b, 2), 200);
  printT(b);
  gFillRR(93, 236, 280, 24, 12, UI_TRACK);
  if (pct) gFillRR(93, 236, 280 * pct / 100 < 24 ? 24 : 280 * pct / 100, 24, 12, UI_BAR_OK);
  gfx->flush();
}

// byItself: auto-update, with nobody there: the screen stays as dim as it was, and a failure makes no sound
void startUpdate(bool byItself) {
  if (otaState() != OTA_AVAILABLE) return;
  pet.flushSave();  // the save is never touched by an update, but nothing is left pending either
  if (!byItself) wakeUI();
  if (!otaInstall(drawUpdateProgress)) {  // on success it restarts and doesn't come back
#ifdef BOARD_WS21
    ws21PlainScreen(false);  // (a write that failed: the game's own screen back, turned as it was)
    gBacklightNow = -1;      // (and the backlight, if the writing had turned it off: updateBrightness())
#endif
    if (!byItself) sfxPlay(SFX_DENY);
    screenKeyValid = false;
  }
}

void renderSettings() {
  gfx->fillScreen(UI_BG_DAY);  // to the edge: no black ring
  gfx->setTextColor(UI_INK);
  WifiSetupState ws = wifiSetupState();
  if (ws != WS_OFF) {  // V2: the list, the password's keyboard and how it's going, on the dimmed room
    v2WifiScreen(ws);
    gfx->flush();
    return;
  }
  if (ws == WS_LIST) { renderWifiList(); gfx->flush(); return; }
  if (ws == WS_PASS) { renderWifiKeyboard(); gfx->flush(); return; }
  if (ws != WS_OFF) {
    const char *msg = ws == WS_SCAN ? T(S_WIFI_SEARCH) : ws == WS_OK ? T(S_WIFI_SAVED)
                      : ws == WS_FAIL ? T(S_WIFI_KEPT) : T(S_WIFI_TRYING);
    gfx->setTextColor(ws == WS_OK ? UI_BAR_OK : ws == WS_FAIL ? UI_BAR_BAD : UI_INK);
    setSize(2);
    setCur(centerX(msg, 2), 224);
    printT(msg);
    gfx->flush();
    return;
  }

  v2Settings();  // V2: a panel on the dimmed room
  gfx->flush();
  return;
}
#endif

void renderClock() {
#if HAS_MUSIC
  if (soundOpen) {  // V2: the Sound page (sound_v2.h)
    v2SoundPage();
    gfx->flush();
    return;
  }
#endif
  if (clockPage == V2_ABOUT_PAGE) {  // V2: About, the last page (about_v2.h)
    v2About();
    gfx->flush();
    return;
  }
  if (clockPage == V2_CLOUD_PAGE) {  // the Save Code page (cloud_v2.h)
    v2CloudPage();
    gfx->flush();
    return;
  }
#ifdef BOARD_KNOMI_V2
  if (clockPage == V2_WIFI_PAGE) {
    renderSettings();
    return;
  }
#endif
#ifdef BOARD_KNOMI_V2
  if (tzPickOpen) {
    renderTzPicker();
    return;
  }
#endif
  v2Clock(LANG_CODES[gLang]);  // V2: the time in a panel on the dimmed room
  gfx->flush();
}

void clockTap(int16_t x, int16_t y) {
#ifdef BOARD_KNOMI_V2
  if (tzPickOpen && clockPage == 0) {
    tzPickerTap(x, y);
    return;
  }
#endif
  if (clockPage == V2_ABOUT_PAGE) {  // V2: About: its X, the coin, the links (about_v2.h)
    v2AboutTap(x, y);
    return;
  }
  if (closeHit(x, y) && wifiSetupState() == WS_OFF) {  // as swiping up does: nothing set
    sfxPlay(SFX_TAP);
    wifiSetupStop();
    clockOpen = false;
    return;
  }
  if (clockPage == V2_CLOUD_PAGE) {  // the Save Code page (cloud_v2.h)
    v2CloudPageTap(x, y);
    return;
  }
#ifdef BOARD_KNOMI_V2
  if (clockPage == V2_WIFI_PAGE) {
    settingsTap(x, y);
    return;
  }
#endif
  // (V1's time zone button, y 234-274, is gone: V2 draws it under the time and about_v2.h takes its taps. Its old
  // place, still asked first until 2026-11-22, took the taps on the Music slider and on half the Knomi's Sound row)
  if (clockPage == 0 && clockLocked()) {  // V2: the time zone, the sound and the language rows (about_v2.h)
    v2SettingsTap(x, y);
    return;
  }
  if (!clockLocked() && y >= 190 && y <= 248) {  // row of +/- buttons
    clockEdited = true;
    if (x >= 104 && x < 162) clockH = (clockH + 23) % 24;
    else if (x >= 170 && x < 228) clockH = (clockH + 1) % 24;
    else if (x >= 252 && x < 310) clockM = (clockM + 59) % 60;
    else if (x >= 318 && x < 376) clockM = (clockM + 1) % 60;
    return;
  }
  if (y >= LANG_PILL_Y && y <= LANG_PILL_Y + LANG_PILL_H) {
    if (x >= LANG_PILL_X && x < LANG_PILL_X + LANG_PILL_W) {  // cycles language
      setLang((Lang)((gLang + 1) % LANG_COUNT));
      applyLangFont();  // the font changes with the language
      sfxPlay(SFX_TAP);
      return;
    }
  }
  if (!clockLocked() && y >= 340 && y <= 388 && x >= 133 && x <= 333) { applyClock(); return; }
}

// temporary banner: new medal or streak milestone. It drops in from the top with a medal on a
// ribbon above it (a flame for a streak), settles with a little bounce, sparkles, and goes back up.
#define CELEB_X 73
#define CELEB_W 320
#define CELEB_TOP 104     // the ribbon's top
#define CELEB_BOX_Y 168
#define CELEB_BOX_H 96
#define CELEB_IN_MS 600
#define CELEB_OUT_MS 350

// how far above its place the banner is now (0 = in place), from how long it has left
int celebOffset() {
  uint32_t left = pet.celebrateLeft(), t = CELEBRATE_MS - left;
  int away = CELEB_BOX_Y + CELEB_BOX_H + 10;  // all of it off the top of the screen
  if (t < CELEB_IN_MS) {  // ease out with a small overshoot: it lands, not just stops
    float p = t / (float)CELEB_IN_MS - 1, e = 1 + 2.4f * p * p * p + 1.4f * p * p;
    return (int)(away * (1 - e));
  }
  if (left < CELEB_OUT_MS) {
    float p = 1 - left / (float)CELEB_OUT_MS;
    return (int)(away * p * p);
  }
  return 0;
}

// a five-pointed star, point up
void fillStar(int cx, int cy, int r, uint16_t c) {
  int16_t px[10], py[10];
  for (int i = 0; i < 10; i++) {
    float a = -1.5708f + i * 0.6283f, rr = (i & 1) ? r * 0.45f : r;
    px[i] = cx + (int)(cosf(a) * rr);
    py[i] = cy + (int)(sinf(a) * rr);
  }
  for (int i = 0; i < 10; i++) gTri(cx, cy, px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], c);
}

void drawCelebration() {
  lastCelebDraw = millis();
  const char *l1 = nullptr, *l2 = nullptr;
  // 32 and not 20: "%u にちれんぞく！" already exceeds 20 with a single digit, and snprintf
  // cut in the middle of a 3-byte character.
  char buf[32];
  bool medal = pet.showMedal();
  if (medal) {
    for (int i = 0; i < MED_COUNT; i++)
      if (pet.newMedal & (1UL << i)) { l2 = medalName(i); break; }
    l1 = T(S_MEDAL_BANNER);
  } else if (pet.showMilestone()) {
    snprintf(buf, sizeof(buf), T(S_STREAK_DAYS_FMT), pet.streak);
    l1 = T(S_GREAT);
    l2 = buf;
  }
  if (!l1 || !l2) return;
  v2MedalBanner(l1, l2, medal, -celebOffset());  // V2: a pixel medal on its ribbon, the news in a panel
}

// a tap on the banner: a medal opens the achievements at its page, to see it in green; either way
// the tap stops there instead of reaching the Pokemon underneath
bool celebrationTap(int16_t x, int16_t y) {
  if (!pet.showMedal() && !pet.showMilestone()) return false;
  int dy = -celebOffset();
  if (x < CELEB_X || x > CELEB_X + CELEB_W || y < CELEB_TOP + dy || y > CELEB_BOX_Y + CELEB_BOX_H + dy) return false;
  sfxPlay(SFX_TAP);
  if (pet.showMedal()) {
    for (int i = 0; i < MED_COUNT; i++)
      if (pet.newMedal & (1UL << i)) {
        cardOpen = cardAch = true;
        cardPage = achPageOf(i);
        achDetail = -1;
        cardPage = 0;
        achDetail = i;  // V2: straight to the new medal's card in the trophy room
        achGroup = v2TrophyGroup(i);  // (its X goes back to its group's shelf)
        break;
      }
  }
  pet.endCelebration();
  return true;
}

// how high a sprite reaches when drawn on groundY: the top of what it fills, at drawPmdActM's scale
int pmdTopY(const PmdMon &m, int groundY, uint8_t maxS) {
  const PmdAct &a = m.acts[PMD_IDLE];
  if (!a.frames) return groundY - 120;
  uint8_t s = pmdScale(m, maxS);
  while (s > 2 && a.h * s > 250) s--;
  s = pmdGridScale(s, maxS, false);  // (as drawPmdActM draws it)
  int top = a.h;
  for (int r = 0; r < a.h && top == a.h; r++)
    for (int c = 0; c < a.w; c++)
      if (a.data[r * a.w + c] != 0xFF) { top = r; break; }
  return groundY - ((a.base ? a.base : a.h) - top) * s;
}

// The achievements, off to the right of home: the pet's medals, the trainer's, the zones'. At most
// 6 a page in a 2x3 grid centred under the title, so none is cut off by the round screen.
#define ACH_PER_PAGE 6
// page p: its group (first medal, how many in all, title) and which of them it shows
static void achPage(uint8_t p, int &first, int &count, StrId &title, int &from, int &n) {
  static const struct { uint8_t first, count; StrId title; } G[4] = {
    { 0, MED_PET_COUNT, S_MEDALS_FMT },
    { MED_PET_COUNT, MED_FIRST_ZONE - MED_PET_COUNT, S_TRAINER_FMT },
    { MED_FIRST_ZONE, MED_FIRST_LV100 - MED_FIRST_ZONE, S_ZONE_MEDALS_FMT },
    { MED_FIRST_LV100, MED_COUNT - MED_FIRST_LV100, S_LV100_FMT } };
  for (int g = 0, page = 0; g < 4; g++) {
    int pages = (G[g].count + ACH_PER_PAGE - 1) / ACH_PER_PAGE;
    if (p < page + pages) {
      first = G[g].first;
      count = G[g].count;
      title = G[g].title;
      from = first + (p - page) * ACH_PER_PAGE;
      n = count - (from - first) < ACH_PER_PAGE ? count - (from - first) : ACH_PER_PAGE;
      return;
    }
    page += pages;
  }
  first = count = from = n = 0;
  title = S_MEDALS_FMT;
}

// the achievements page that shows medal i
uint8_t achPageOf(int i) {
  for (uint8_t p = 0; p < ACH_PAGES; p++) {
    int first, count, from, n;
    StrId title;
    achPage(p, first, count, title, from, n);
    if (i >= from && i < from + n) return p;
  }
  return 0;
}

int achMedalAt(int16_t x, int16_t y) {
  return v2TrophyAt(x, y);  // V2: the medals' things in the trophy room
}

void renderCard() {
  if (!cardAch) v2Card();  // V2: the card's pages on the dimmed room
  else if (achDetail >= 0) v2MedalCard(achDetail);  // a medal's card
  else if (achGroup >= 0) v2TrophyShelf(achGroup);    // a group of the room on its shelf
  else {
    cardPage = 0;  // the medals are all in one room
    v2TrophyRoom();
  }
  gfx->flush();
  return;
}

// ---------- keyboard for renaming ----------


// V2 (Fedor: "Clicking on the name on the main screen should just take you to the name change screen with the old name
// prefilled so you know what happened"): the name as it shows, already typed, its nick or its species' (one the
// keyboard can type: not a Japanese or Korean species name). OK on the species' own name keeps it without a nick, so
// the name still follows an evolution
void openKeyboard() {
  kbOpen = true;
  const char *now = pet.nick[0] || pet.isEgg() ? pet.nick : dexName(pet.speciesId);
  bool typable = strlen(now) < sizeof(nameBuf);
  for (const char *c = now; *c; c++) typable = typable && *c >= 32 && *c < 127;
  strncpy(nameBuf, typable ? now : "", sizeof(nameBuf) - 1);
  nameBuf[sizeof(nameBuf) - 1] = 0;
  nameLen = strlen(nameBuf);
  v2NameKbOpen();  // V2: capitals for an empty name's first letter
}

// the home's name under a tap: as wide as it's drawn (v2NameText(), size 4), a little round it
bool homeNameAt(int16_t x, int16_t y, int *box) {
  if (pet.isEgg()) return false;
  char name[28];
  snprintf(name, sizeof(name), "%s%s", pet.shiny ? "*" : "", pet.nick[0] ? pet.nick : dexName(v2ShownSpecies()));
  setSize(4);
  int w = textW(name, 4);
  if (w > 260) w = 260;
  int x0 = CX - w / 2 - 12, y0 = V2_NAME_Y - 8, bw = w + 24, bh = 46;
  if (box) {
    box[0] = x0;
    box[1] = y0;
    box[2] = bw;
    box[3] = bh;
  }
  return x >= x0 && x <= x0 + bw && y >= y0 && y <= y0 + bh;
}

void renderKeyboard() {
  v2NameKb();  // V2: as big as the screen allows, QWERTY
  gfx->flush();
  return;
}

void keyboardTap(int16_t x, int16_t y) {
  v2NameKbTap(x, y);  // V2: its own keys (and an X to leave without renaming)
  return;
  // filter BEFORE dividing: with x/y below KB_X/KB_Y the subtraction is negative
  // and integer division truncates toward zero (not toward -inf), so col/row
  // would come out 0 instead of negative and the filter below wouldn't catch it
}

// ---------- pokedex gallery ----------

#define GAL_X 73
#define GAL_Y 72
#define GAL_CLOSE_Y 432  // and the close button under them
#define GAL_CELL 80

// draws a thumbnail centered in its cell; sil=true paints it in ink
void drawThumb(const uint8_t *b, int x, int y, int s, bool sil) {
  uint8_t w = b[0], h = b[1], n = b[2];
  const uint8_t *pal = b + 3;
  const uint8_t *d = pal + n * 2;
  int ox = SNAP2(x + (GAL_CELL - w * s) / 2);
  int oy = SNAP2(y + (GAL_CELL - h * s) / 2);
  for (int r = 0; r < h; r++) {
    const uint8_t *row = d + r * w;
    forRuns(w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) {
              uint16_t col = sil ? INK_K : (uint16_t)(pal[k * 2] | (pal[k * 2 + 1] << 8));
              gRect(ox + c0 * s, oy + r * s, len * s, s, col);
            });
  }
}

// type, evolution and fun fact of an already-found species
void drawDexInfo(int16_t dex, bool withFact = true) {
  v2DexInfo(dex, withFact);  // V2: the type chip, then the next form and the fact in a panel
  return;
}

// a Pokedex entry's sprites: the regular one, and the shiny beside it when both are caught (a
// shiny alone takes galleryPmd's place)
void dexDetailLoad(int16_t dex) {
  dexPatSlot = -1;
  dexArtCount = 0;
  bool regular = pet.hasForm(dex, false), shiny = pet.hasForm(dex, true);
  galleryPmd.load(dex, shiny && !regular);
  if (regular && shiny) galleryShinyPmd.load(dex, true);
  else galleryShinyPmd.unload();
}

void galleryUnload() {
  galleryPmd.unload();
  galleryShinyPmd.unload();
}

// an entry's sprite, or both forms side by side, with each one's stars under it: as big as they fit,
// the group centred between the name and the type label
#define DEX_ART_TOP 96
#define DEX_ART_BOTTOM 246
#define DEX_STAR_R 9
#define DEX_ART_GAP 10
#define DEX_PAT_MS 1500  // a pat: two little hops and a heart that floats up (as long as the one at home)

// tapping an entry's sprite pats it: only to see, nothing changes
bool dexArtPet(int16_t x, int16_t y) {
  for (int i = 0; i < dexArtCount; i++) {
    const int16_t *b = dexArtBox[i];
    if (x >= b[0] - 14 && x <= b[2] + 14 && y >= b[1] - 14 && y <= b[3] + 14) {
      dexPatSlot = i;
      dexPatT = millis();
      sfxPlay(SFX_HEART);
#if HAS_MUSIC
      v2SayDex();  // V2: it says its name
#endif
      return true;
    }
  }
  return false;
}

// V2, the Lv 100 Club (champions_v2.h): with dex, each form's marks where its stars were (the sparkle, its stars, its
// level tag), and with buttons its SWAP or RAISE under it, the Pokemon a size smaller for them. shinyA: a lone form's
void drawDexArtEx(PmdMon &a, uint8_t starsA, PmdMon *b, uint8_t starsB, int16_t dex, bool shinyA, bool buttons) {
  PmdMon *m[2] = { &a, b };
  int n = b ? 2 : 1;
  if (dex) lvEntryNoButtons();
  int extra = dex && buttons ? lvEntryButtonsH(dex) : 0, artBottom = DEX_ART_BOTTOM - (extra ? 4 : 0);
  int starH = 2 * (DEX_STAR_R + 2), boxW = b ? 156 : 260;
  int boxH = artBottom - DEX_ART_TOP - starH - DEX_ART_GAP - extra;
  uint8_t s = b ? 4 : 5;
  for (int i = 0; i < n; i++) s = min(s, pmdFitScaleAll(*m[i], PMD_IDLE, boxW, boxH, s));
  int up = 0, down = 0;  // the most any of them reaches above and below its feet
  for (int i = 0; i < n; i++) {
    int top, bottom, left, right;
    if (!pmdBoxAll(*m[i], PMD_IDLE, top, bottom, left, right)) continue;
    const PmdAct &act = m[i]->acts[PMD_IDLE];
    int base = act.base ? act.base : act.h;
    up = max(up, (base - top) * s);
    down = max(down, (bottom + 1 - base) * s);
  }
  int groupH = up + down + DEX_ART_GAP + starH + extra;
  int ground = DEX_ART_TOP + (artBottom - DEX_ART_TOP - groupH) / 2 + up;
  int starY = ground + down + DEX_ART_GAP + starH / 2;
  uint32_t now = millis();
  uint32_t pat = now - dexPatT;
  dexArtCount = n;
  for (int i = 0; i < n; i++) {
    int x = b ? (i ? CX + 84 : CX - 84) : CX;
    {  // V2: what it draws centred, not its frame (Fedor: "The pokemon isnt centered"), as the grids do
      int t2, b2, l2, r2;
      if (pmdBoxAll(*m[i], PMD_IDLE, t2, b2, l2, r2)) x -= ((l2 + r2 + 1) - m[i]->acts[PMD_IDLE].w) * s / 2;
    }
    int hop = 0;
    bool patted = dexPatSlot == i && pat < DEX_PAT_MS;
    if (patted && pat < 700) hop = (int)(16 * fabsf(sinf(pat * 3.14159f / 350)));  // two hops
    int top = ground - up, half = 30;
    int t, bt, l, r;
    if (pmdBoxAll(*m[i], PMD_IDLE, t, bt, l, r)) half = (r - l + 1) * s / 2;
    int16_t *box = dexArtBox[i];
    box[0] = x - half;
    box[1] = top;
    box[2] = x + half;
    box[3] = ground + down;
    gPmdForceScale = s;
    uint8_t view = v2SpinAct(*m[i], now);  // V2: it turns round, standing still in each view
    drawPmdActM(*m[i], view, x, ground - hop, view == PMD_IDLE ? now : 0, true, false, 8);
    gPmdForceScale = 0;
    if (dex) lvEntryMarks(dex, i, b ? i == 1 : shinyA, b ? (i ? CX + 84 : CX - 84) : CX, starY, starH, buttons);
    else drawStars(x, starY, DEX_STAR_R, i ? starsB : starsA);
    if (patted) {  // the heart pops in beside its head and floats up, under the name
      int hs = pat < 120 ? 1 : 2, size = 32 * hs;
      int hx = min(x + half - size / 4, CX + 180 - size), hy = max(top + 30 - size / 2 - (int)(pat * 30 / DEX_PAT_MS), DEX_ART_TOP - 4);
      drawMap(SPR_HEART, 32, hx, hy, hs, false);
    }
  }
}
void drawDexArt(PmdMon &a, uint8_t starsA, PmdMon *b, uint8_t starsB) { drawDexArtEx(a, starsA, b, starsB, 0, false, false); }

// a Pokedex entry, full screen (the Pokedex and the zones' grids); galleryPmd holds its sprite
void renderDexDetail(int16_t dex) {
    v2MenuBackdrop();  // V2: the dimmed room, the number and the name on the board
    const DexEntry &d = DEX_TBL[dex];
    bool reg = pet.isRegistered(dex);
    (void)d;
    if (!reg || !lvEntryBoard(dex)) v2DexBoard(dex, reg);  // V2: gold, a form of it at 100 (champions_v2.h)
    // V2, the Lv 100 Club: each form's marks, and in the Pokedex (not a zone's grid) its SWAP or RAISE; while one's
    // question is up, it takes the fact's place
    bool buttons = galleryOpen && !zoneScreen;
    if (reg && galleryPmd.loaded && galleryShinyPmd.loaded) {  // both forms, side by side
      drawDexArtEx(galleryPmd, pet.starsOf(dex, false), &galleryShinyPmd, pet.starsOf(dex, true), dex, false, buttons);
    } else if (reg) {
      bool lone = !pet.hasForm(dex, false);
      uint8_t stars = pet.starsOf(dex, lone);
      if (galleryPmd.loaded) drawDexArtEx(galleryPmd, stars, nullptr, 0, dex, lone, buttons);
      else {
        if (const uint8_t *t = thumbs.get(dex)) drawThumbFit(t, CX, 158, 200, 120, 3, false, 0, nullptr);  // V2: centred
        drawStars(CX, 237, DEX_STAR_R, stars);
      }
    } else if (galleryPmd.loaded) {
      {  // V2: its silhouette centred on what it draws
        int t2, b2, l2, r2, sx = CX;
        if (pmdBoxAll(galleryPmd, PMD_IDLE, t2, b2, l2, r2))
          sx -= ((l2 + r2 + 1) - galleryPmd.acts[PMD_IDLE].w) * pmdScale(galleryPmd, 6) / 2;
        drawPmdActM(galleryPmd, PMD_IDLE, sx, 300, 0, true, true, 6);
      }
    } else if (const uint8_t *t = thumbs.get(dex)) {
      drawThumbFit(t, CX, 170, 220, 160, 4, true, 0, nullptr);  // V2: centred
    }
    if (reg && lvEntryAsking()) {  // V2: "Swap to SPARKY?" over the fact
      v2TypeChip(dex);
      lvEntryQuestion(dex);
      gfx->flush();
      return;
    }
    if (reg) drawDexInfo(dex);
    {
      int pos, n;
      v2DexEntryPos(dex, pos, n);
      drawPageArrows(pos, n, V2_PAGE_ARROW_Y);  // V2: on to the next entry, back to the last
    }
    drawCloseButton();  // a tap anywhere goes back too
    gfx->flush();
}

// a square of the Pokedex with the shiny form caught: a gold sparkle in its corner
void drawShinyMark(int x, int y, int cell) { drawSparkle(x + cell - 12, y + 12, 7); }

// ---------- the Pokedex grids: the Pokedex and each zone's, 3 x 3 ----------
// Big sprites, each fitted to its square. A shiny caught moves, with its sparkles, as on its own
// page; an entry with a 3-star form (either one) has three small gold stars under it.

// the page's shinies load their sprite (only when it changes: loading takes a moment); the rest unload
void dexGridSync(const int16_t *dex) {
  for (int i = 0; i < DEXG_PAGE; i++) {
    int16_t want = dex[i] && pet.isShinyRegistered(dex[i]) ? dex[i] : 0;
    if (dexGridPmdDex[i] == want) continue;
    dexGridPmd[i].unload();
    dexGridPmdDex[i] = want;
    if (want) dexGridPmd[i].load(want, true);
  }
}
void dexGridUnload() {
  const int16_t none[DEXG_PAGE] = { 0 };
  dexGridSync(none);
}

// either form has 3 stars: three small gold stars under it in the grids
bool dexHasGold(int16_t dex) {
  return (pet.hasForm(dex, false) && pet.starsOf(dex, false) >= 3) || (pet.hasForm(dex, true) && pet.starsOf(dex, true) >= 3);
}

// a thumbnail as big as it fits (up to maxS), what it fills centred on cx, cy, then lifted by up to
// lift where there is room; box gets what it covers
void drawThumbFit(const uint8_t *b, int cx, int cy, int maxW, int maxH, int maxS, bool sil, int lift, int *box) {
  uint8_t w = b[0], h = b[1], n = b[2];
  const uint8_t *pal = b + 3;
  const uint8_t *d = pal + n * 2;
  int l = w, r = -1, t = h, bt = -1;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (d[y * w + x] != 0xFF) {
        if (x < l) l = x;
        if (x > r) r = x;
        if (y < t) t = y;
        if (y > bt) bt = y;
      }
  if (r < 0) return;
  int bw = r - l + 1, bh = bt - t + 1;
  int s = min(maxW / bw, maxH / bh);
  if (s > maxS) s = maxS;
  if (s < 1) s = 1;
  if (s > 1) s &= ~1;  // (the pixel grid: 2, 4... even sizes, whole cells; 1 only for the labels' pictures, kept off screen)
  int ox = SNAP2(cx - bw * s / 2 - l * s), oy = SNAP2(cy - bh * s / 2 - t * s - min(lift, (maxH - bh * s) / 2));
  for (int y = t; y <= bt; y++) {
    const uint8_t *row = d + y * w;
    forRuns(w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) {
              uint16_t col = sil ? INK_K : (uint16_t)(pal[k * 2] | (pal[k * 2 + 1] << 8));
              gRect(ox + c0 * s, oy + y * s, len * s, s, col);
            });
  }
  if (box) {
    box[0] = ox + l * s;
    box[1] = oy + t * s;
    box[2] = ox + (r + 1) * s;
    box[3] = oy + (bt + 1) * s;
  }
}

// one square: slot is its place on the page (its animated shiny); true if it moves
bool drawDexCell(int16_t dex, int slot, int x, int y, int cell) {
  // the sprite lifted to leave room under it for the stars (3-star entries); a tall one fills the
  // square and the stars sit over its feet
  int cx = x + cell / 2, cy = y + cell / 2;
  bool reg = pet.isRegistered(dex);
  int maxW = cell - 6, maxH = cell - 4;
  PmdMon &m = dexGridPmd[slot];
  if (dexGridPmdDex[slot] == dex && m.loaded) {  // a shiny: its idle, sparkles and all
    int top, bottom, left, right;
    if (pmdBoxAll(m, PMD_IDLE, top, bottom, left, right)) {
      const PmdAct &a = m.acts[PMD_IDLE];
      uint8_t s = pmdFitScaleAll(m, PMD_IDLE, maxW, maxH, DEXG_SPRITE_S);
      int base = a.base ? a.base : a.h;
      int lift = min(DEXG_STARS_H / 2, (maxH - (bottom + 1 - top) * s) / 2);
      int ground = cy - lift + ((base - top) - (bottom + 1 - base)) * s / 2;
      int px = cx - ((left + right + 1) - a.w) * s / 2;
      gPmdForceScale = s;
      drawPmdActM(m, PMD_IDLE, px, ground, millis() + slot * 337, true, false, s);
      gPmdForceScale = 0;
      lvDexCellMarks(dex, x, y, cell);  // V2: its level tag, the shiny sparkle, its stars (champions_v2.h)
      return true;
    }
  }
  bool shiny = pet.isShinyRegistered(dex);
  const uint8_t *t = thumbs.getForm(dex, shiny);
  if (t) {
    int box[4];
    drawThumbFit(t, cx, cy, maxW, maxH, DEXG_SPRITE_S, !reg, DEXG_STARS_H / 2, box);
    if (shiny) drawSparkles(box[0], box[1], box[2], box[3], millis() + slot * 337);  // no sprite to move: still the sparkles
    lvDexCellMarks(dex, x, y, cell);  // V2: its level tag, the shiny sparkle, its stars (champions_v2.h)
    return shiny;
  }
  char num[6];
  snprintf(num, sizeof(num), "%d", dex);
  gfx->setTextColor(UI_TRACK);
  setSize(2);
  setCur(cx - textW(num, 2) / 2, cy - 8);
  printT(num);
  return false;
}

// "Page 1 of 17", small, under a grid
void drawDexGridPage(int page, int pages, int y) {
  char b[32];
  snprintf(b, sizeof(b), T(S_PAGE_OF_FMT), page + 1, pages);
  gfx->setTextColor(V2_ON_DARK);  // V2: on the dimmed room
  setSize(2);  // before measuring (CJK)
  setCur(centerX(b, 2), y);
  printT(b);
}

// a page arrow: a round grey button like the X, a white triangle pointing left (dir -1) or right (1)
void drawPageArrow(int cx, int cy, int dir) {
  v2PageArrow(cx, cy, dir);  // V2: a blue pixel button
  return;
}
bool pageArrowHit(int16_t x, int16_t y, int cx, int cy) {
  int dx = x - cx, dy = y - cy;
  return dx * dx + dy * dy <= (CLOSE_R + 14) * (CLOSE_R + 14);  // a little more than drawn
}
// how far from the middle the arrows at height cy go: PAGE_ARROW_INSET in from the round edge
int pageArrowDx(int cy) {
  int r = 231 - PAGE_ARROW_INSET, dy = cy - CY;
  return (int)sqrtf((float)(r * r - dy * dy));
}
// the arrows a grid shows: none past the first or the last page
void drawPageArrows(int page, int pages, int cy) {
  int dx = pageArrowDx(cy);
  if (page > 0) drawPageArrow(CX - dx, cy, -1);
  if (page < pages - 1) drawPageArrow(CX + dx, cy, 1);
}
// which arrow a tap is on: -1 back, 1 on, 0 neither (or one not shown)
int pageArrowAt(int16_t x, int16_t y, int page, int pages, int cy) {
  int dx = pageArrowDx(cy);
  if (page > 0 && pageArrowHit(x, y, CX - dx, cy)) return -1;
  if (page < pages - 1 && pageArrowHit(x, y, CX + dx, cy)) return 1;
  return 0;
}

// the square under a tap (its place on the page), or -1
int dexGridAt(int16_t x, int16_t y, int x0, int y0, int cell) {
  if (x < x0 || y < y0) return -1;  // filter before dividing
  int c = (x - x0) / cell, r = (y - y0) / cell;
  if (c >= DEXG_COLS || r >= DEXG_PAGE / DEXG_COLS) return -1;
  return r * DEXG_COLS + c;
}

void renderGallery() {
  if (galleryDetail) {  // detail view: always redrawn (animated)
    renderDexDetail(galleryDetail);
    return;
  }
  if (lvChampOpen()) {  // V2, the Lv 100 Club: a champion's card (it moves: always redrawn)
    lvChampCard();
    gfx->flush();
    return;
  }
  if (galleryPage >= DEX_PAGES) {  // ...the club's pages, after the 17 (its board's sheen moves: always redrawn)
    if (galleryPage >= lvDexPages()) galleryPage = lvDexPages() - 1;
    if (galleryPage >= DEX_PAGES) {
      dexGridUnload();
      lvClubGrid(galleryPage);
      gfx->flush();
      return;
    }
  }

  if (!galleryDirty && !galleryAnim) return;  // the grid is static, unless a shiny moves on it
  galleryDirty = false;

  int16_t dex[DEXG_PAGE];
  for (int i = 0; i < DEXG_PAGE; i++) {
    int d = galleryPage * DEXG_PAGE + i + 1;
    dex[i] = d <= 151 ? d : 0;
  }
  dexGridSync(dex);

  v2MenuBackdrop();  // V2: the dimmed room, the board, the squares in a light panel
  char count[12];
  snprintf(count, sizeof(count), "%u/151", pet.registeredCount());
  v2GridHead(T(S_DEX_TITLE), count, DEXG_X, DEXG_Y, DEXG_CELL, 3);

  galleryAnim = false;
  for (int i = 0; i < DEXG_PAGE && dex[i]; i++)
    if (drawDexCell(dex[i], i, DEXG_X + (i % DEXG_COLS) * DEXG_CELL, DEXG_Y + (i / DEXG_COLS) * DEXG_CELL, DEXG_CELL)) galleryAnim = true;
  drawDexGridPage(galleryPage, lvDexPages(), DEXG_PAGE_Y);  // V2: "Page 1 of 18" with the Lv 100 Club after the 17
  drawPageArrows(galleryPage, lvDexPages(), PAGE_ARROW_Y);
  drawCloseButtonAt(GAL_CLOSE_Y);
  gfx->flush();
}

void galleryTap(int16_t x, int16_t y) {
  if (galleryDetail) {
    if (lvEntryTap(galleryDetail, x, y)) return;  // V2: a form's SWAP or RAISE, and its question (champions_v2.h)
    if (v2DexEntryArrowTap(x, y)) {  // V2: the next entry or the last
      lvEntryReset();
      return;
    }
    if (dexArtPet(x, y)) return;  // its sprite: a pat, as at home
    galleryDetail = 0;            // anywhere else: back to the grid
    lvEntryReset();
    galleryUnload();
    galleryDirty = true;
    return;
  }
  if (lvChampTap(x, y)) {  // V2: a champion's card: SWAP and its question, or back to the club's page
    galleryDirty = true;
    return;
  }
  if (y < DEXG_Y - 6 || closeHitAt(x, y, GAL_CLOSE_Y)) {  // the close button (or the header) = exit
    sfxPlay(SFX_TAP);
    galleryOpen = false;
    galleryUnload();
    dexGridUnload();
    return;
  }
  if (int d = pageArrowAt(x, y, galleryPage, lvDexPages(), PAGE_ARROW_Y)) {  // a page on or back
    sfxPlay(SFX_TAP);
    galleryPage += d;
    galleryDirty = true;
    return;
  }
  if (galleryPage >= DEX_PAGES) {  // V2: the Lv 100 Club's page: a champion's card
    lvClubTap(galleryPage, x, y);
    return;
  }
  int i = dexGridAt(x, y, DEXG_X, DEXG_Y, DEXG_CELL);
  if (i < 0) return;
  int16_t dex = galleryPage * DEXG_PAGE + i + 1;
  if (dex > 151) return;
  galleryDetail = dex;
  dexDetailLoad(dex);
}

// ---------- choosing the next Pokemon ----------
// same grid as the Pokedex, but without gaps: only base forms already registered (the new one starts at level 1)

#define PICK_BTN_Y 316
#define PICK_BTN_H 56

void renderEggPick() {
  v2PickScreen();  // V2: the Pokedex's look, only the forms you can raise; the entry, CHOOSE, the question (starter_v2.h)
  gfx->flush();
  return;
}

void eggPickTap(int16_t x, int16_t y) {
  v2PickTap(x, y);  // V2 (starter_v2.h)
  return;
}

// ---------- buddy: another PokeKnomiGochi on the same wifi ----------
#define BUDDY_PILL_Y 116
#define BUDDY_PILL_H 32

// ---------- Party Boost: with a buddy or a visitor around, yours gets a small boost ----------

const char *buddyNameOf(int i) {
  const BuddyPeer &p = bPeers[i];
  return p.nick[0] ? p.nick : (buddyDexOk(p.dex) ? dexName(p.dex) : "?");
}
const char *buddyName() { return buddyNameOf(bCur); }

BuddyMsg buddyMsg(BuddyType type) {
  BuddyMsg m;
  buddyInit(m, type, buddyNetId(), type == BM_HELLO ? 0 : bPeers[bCur].id, bsId);
  return m;
}

void buddySetNote(uint8_t fmt) {
  snprintf(buddyNote, sizeof(buddyNote), T((StrId)fmt), buddyName());
  buddyNoteUntil = millis() + 3000;
}

void buddySendHello() {
  BuddyMsg m = buddyMsg(BM_HELLO);
  m.dex = pet.speciesId;
  m.level = btlCapLevel(pet.level());
  m.shiny = pet.shiny;
  strlcpy(m.nick, pet.nick, sizeof(m.nick));
  for (int16_t d = 1; d <= 151; d++)
    if (pet.isRegistered(d)) m.reg[(d - 1) >> 3] |= 1 << ((d - 1) & 7);
  BtlFighter f = petFighter(m.level);  // for the buddy's stats page (older versions ignore them)
  m.hp = f.maxHp;
  m.atk = f.atk;
  m.def = f.def;
  m.spe = f.spe;
  m.kind = BUDDY_FEAT_RAISED;  // 2.3.3: trades raised ones with their level (older versions ignore it)
  buddyNetSend(m);
}

void buddySendFighter(bool ack) {
  BuddyMsg m = buddyMsg(BM_FIGHTER);
  BtlFighter f = petFighter(btlCapLevel(pet.level()));
  m.ack = ack;
  m.dex = f.dex;
  m.level = f.level;
  m.shiny = pet.shiny;
  m.hp = f.maxHp;
  m.atk = f.atk;
  m.def = f.def;
  m.spe = f.spe;
  buddyNetSend(m);
}

void buddySendMove(uint8_t turn, uint8_t move, bool ack) {
  BuddyMsg m = buddyMsg(BM_MOVE);
  m.turn = turn;
  m.move = move;
  m.ack = ack;
  buddyNetSend(m);
}

void buddySendTrade(BuddyType type, int16_t dex, bool ack) {
  BuddyMsg m = buddyMsg(type);
  m.dex = dex;
  m.shiny = dex == trMine && trMineShiny;  // the form offered (older versions send 0: regular)
  m.level = dex == trMine ? pet.starsOf(trMine, trMineShiny) : 0;  // and its stars (older versions send 0)
  uint8_t rec[KEPT_REC];
  if (type == BM_OFFER && dex == trMine && trMineRaised && pet.keptRecord(trMine, trMineShiny, rec))
    buddyOfferPut(m, rec);  // 2.3.3: a raised one, its whole record with it (only to a buddy that takes them)
  m.ack = ack;
  buddyNetSend(m);
}

void buddyEndSession() {
  bsState = BS_IDLE;
  bsId = 0;
  if (choiceKind == 5) choiceKind = 0;
}

void buddyInvite(uint8_t kind) {
  bsKind = kind;
  bsId = esp_random() | 1;
  bsState = BS_INVITING;
  bsT = millis();
  bsResendT = 0;  // goes out on the next tick
  strlcpy(buddyNote, T(S_BUDDY_WAITING), sizeof(buddyNote));
  buddyNoteUntil = millis() + BUDDY_REPLY_MS;
}

void buddyStartSession() {
  bool inviter = bsState == BS_INVITING;  // the one who invited runs the showdown
  buddyNoteUntil = 0;
  if (!onMainScreen()) {  // something else opened while waiting
    buddyNetSend(buddyMsg(BM_LEAVE));
    buddyEndSession();
    return;
  }
  bsT = millis();
  bsResendT = 0;
  if (bsKind == BK_BATTLE) {
    bsState = BS_SYNC;
    return;
  }
  if (bsKind == BK_SHOWDOWN) {
    bsState = BS_PLAY;
    sdStart(inviter);
    return;
  }
  if (bsKind == BK_VOLLEY) {
    bsState = BS_PLAY;
    vbStart(inviter);
    return;
  }
  if (bsKind == BK_SURF) {
    bsState = BS_PLAY;
    surfDuelStart();
    return;
  }
  bsState = BS_TRADE;
  tradeOpen = true;
  trPhase = TR_PICK;
  trMine = trTheirs = 0;
  trMineShiny = trTheirsShiny = false;
  trTheirsStars = 0;
  trMineRaised = trTheirsRaised = trTheirsBlocked = false;
  trTheirsLevel = 0;
  trPage = 0;
  trTheirConfirm = false;
  trT = millis();
}

void buddyAcceptInvite() {
  choiceKind = 0;
  bsState = BS_INVITED;  // the one accepting is the guest, even after inviting each other at once
  buddyNetSend(buddyMsg(BM_ACCEPT));
  buddyStartSession();
}

void buddyDeclineInvite() {
  buddyNetSend(buddyMsg(BM_DECLINE));
  buddyEndSession();
}

// the buddy's data arrives: the battle begins. HP is that of a full battle on both boards.
void buddyStartBattle(const BuddyMsg &m) {
  bFoeShiny = m.shiny;
  wildPmd.load(m.dex, m.shiny);
  if (!wildPmd.loaded) {
    buddyNetSend(buddyMsg(BM_LEAVE));
    buddyEndSession();
    return;
  }
  gamesMenuOpen = false;
  bMe = petFighter(btlCapLevel(pet.level()));
  bFoe = BtlFighter();
  bFoe.dex = m.dex;
  bFoe.level = m.level;
  bFoe.hp = bFoe.maxHp = m.hp;
  bFoe.atk = m.atk;
  bFoe.def = m.def;
  bFoe.spe = m.spe;
  bMeMoves = btlMovesFor(bMe.dex, bMe.level, bFoe.dex);
  bFoeMoves = btlMovesFor(bFoe.dex, bFoe.level, bMe.dex);
  bShownMe = bMe.hp;
  bShownFoe = bFoe.hp;
  bWon = false;
  bGain = 0;
  bPvp = true;
  bPvpGone = false;
  bRng = bsId;
  bPvpTurn = 0;
  bPvpFoeTurn = -1;
  battleOpen = true;
  bsState = BS_BATTLE;
  wakeUI();
  battleSetPhase(BP_INTRO);
  sfxPlay(SFX_PLAY);
  Serial.printf("buddy: battle vs #%d Lv.%u\n", m.dex, m.level);
}

void buddyGoneFromBattle() {
  bPvpGone = true;
  battleSetPhase(BP_RAN);
}

void buddyBattleClosed() {
  if (bPhase != BP_END && !bPvpGone) buddyNetSend(buddyMsg(BM_LEAVE));
  bPvp = bPvpGone = false;
  buddyEndSession();
}

void tradeClose(bool notify) {
  if (notify) buddyNetSend(buddyMsg(BM_LEAVE));
  tradeOpen = false;
  buddyEndSession();
}

void buddyHandle(const BuddyMsg &m, uint32_t now) {
  if (m.type == BM_CLOUD) {  // save codes: another device is loading this game (the relay's, buddyParse checks)
    cloudNudged();
    return;
  }
  if (m.type == BM_BOARD) {  // V2: the relay's answer (buddyParse lets only its own through): a game's best three
    BoardTop b;
    if (boardFrom(m, b)) {
      gBoard[m.kind] = b;
      gBoardHave = true;
    }
    return;
  }
  if (m.type == BM_SCORE) {  // V2: the relay's answer (buddyParse lets only its own through): one of your bests is the
    if (pet.topScore()) {    // first on the leaderboard, so the golden cartridge, once (celebrated as any medal)
      wakeUI();
      Serial.printf("leaderboard: first in game %u\n", m.kind);
    }
    return;
  }
  if (m.type == BM_HELLO) {
    bool arrived = false;
    int i = buddyHello(bPeers, m, now, &arrived);
    if (i >= 0 && arrived) {
      if (!bPeers[bCur].on || bCur == i) buddySelect(i);
      sfxPlay(SFX_MEDAL);
      wakeUI();
      Serial.printf("buddy: arrives #%d Lv.%u (%d here)\n", m.dex, m.level, buddyCount(bPeers));
    }
    return;
  }
  int from = buddyFind(bPeers, m.from);
  if (from < 0) return;  // must say hello first
  if (from != bCur) {
    // another buddy: a free board takes its invitation; a busy one turns it down
    if (m.type == BM_INVITE && bsState == BS_IDLE) {
      buddySelect(from);
    } else {
      if (m.type == BM_INVITE) {
        BuddyMsg d;
        buddyInit(d, BM_DECLINE, buddyNetId(), m.from, m.session);
        buddyNetSend(d);
      }
      return;
    }
  }

  // V2: the buddy's PLAY AGAIN! (a new invitation) while our end of that game is on show: it goes, and they're
  // asked as any invitation asks (an older version, its end gone by itself, gets the same one resent)
  if (m.type == BM_INVITE && m.session != bsId && v2GameEnd() == V2_AGAIN_YB) v2BuddyGameClose(false);
  if (m.type == BM_INVITE) {
    if (bsState == BS_IDLE) {
      int from = buddyFind(bPeers, m.from);
      bool raisedOk = from >= 0 && (bPeers[from].feat & BUDDY_FEAT_RAISED) && pet.raisedTradeableCount() > 0;
      bool free = onMainScreen() && !pet.isEgg() && !pet.sleeping && !pet.ceremony && !choiceKind &&
                  (m.kind != BK_TRADE || pet.tradeableCount() > 0 || raisedOk);  // nothing to trade: no
      if (!free) {
        bsId = m.session;
        buddyNetSend(buddyMsg(BM_DECLINE));
        bsId = 0;
        return;
      }
      bsId = m.session;
      bsKind = m.kind;
      bsState = BS_INVITED;
      choiceKind = 5;
      choiceUntil = now + 12000;
      screenOff = false;
      wakeUI();
      sfxPlay(SFX_MEDAL);
    } else if (bsState == BS_INVITING && m.from < buddyNetId()) {
      bsId = m.session;  // they invited each other at once: the invitation from the lower id wins
      bsKind = m.kind;
      buddyAcceptInvite();
    } else if (m.session == bsId && bsState != BS_INVITED) {
      buddyNetSend(buddyMsg(BM_ACCEPT));  // the ACCEPT was lost
    }
    return;
  }
  if (m.session != bsId || bsState == BS_IDLE) return;

  switch (m.type) {
    case BM_ACCEPT:
      if (bsState == BS_INVITING) buddyStartSession();
      break;
    case BM_DECLINE:
      if (bsState == BS_INVITING) {
        buddySetNote(S_BUDDY_BUSY_FMT);
        buddyEndSession();
      }
      break;
    case BM_ROUND:
    case BM_ANSWER:
    case BM_RESULT:
      if (bsState == BS_INVITING && bsKind == BK_SHOWDOWN) buddyStartSession();  // the ACCEPT was lost
      bReadyTheirs = true;  // a round under way: they're playing
      sdHandle(m);
      break;
    case BM_VBALL:
    case BM_VMISS:
      if (bsState == BS_INVITING && bsKind == BK_VOLLEY) buddyStartSession();
      vbHandle(m);
      break;
    case BM_SURF:
      if (bsState == BS_INVITING && bsKind == BK_SURF) buddyStartSession();  // the ACCEPT was lost
      surfDuelHandle(m);
      break;
    case BM_READY:  // they've pressed Ready, GO! on their card
      if (bsState == BS_INVITING && m.kind == bsKind) buddyStartSession();  // the ACCEPT was lost
      bReadyTheirs = true;
      break;
    case BM_LEAVE:
      if (sdOpen || vbOpen || (surfOpen && surfDuel)) {
        buddySetNote(S_BUDDY_LEFT_FMT);
        if (sdOpen) sdClose();
        if (vbOpen) vbClose();
        if (surfOpen && surfDuel) {
          closeSurf();
          buddyEndSession();
        }
        break;
      }
      if (bPvp) {
        if (bPhase < BP_END) buddyGoneFromBattle();
      } else if (tradeOpen && trPhase != TR_DONE) {
        buddySetNote(S_BUDDY_LEFT_FMT);
        tradeClose(false);
      } else if (bsState != BS_TRADE) {
        buddySetNote(S_BUDDY_LEFT_FMT);
        buddyEndSession();
      }
      break;
    case BM_FIGHTER:
      if (bsState == BS_INVITING) buddyStartSession();
      if (!m.ack) buddySendFighter(true);
      if (bsState == BS_SYNC && bsKind == BK_BATTLE) buddyStartBattle(m);
      break;
    case BM_MOVE:
      if (!bPvp) break;
      if (m.turn == bPvpTurn) {
        bPvpFoeTurn = m.turn;
        bPvpFoeMove = m.move < bFoeMoves.count ? m.move : 0;
        if (!m.ack && bPhase == BP_WAIT) buddySendMove(bPvpTurn, bPvpMine, true);
      } else if (!m.ack && (uint8_t)(m.turn + 1) == bPvpTurn) {
        buddySendMove(m.turn, bPvpMinePrev, true);  // the buddy didn't receive the previous move
      }
      break;
    case BM_OFFER:
      if (bsState == BS_INVITING) buddyStartSession();
      if (!tradeOpen || !buddyRegHas(bPeers[bCur].reg, m.dex)) break;
      trTheirs = m.dex;
      trTheirsShiny = m.shiny != 0;
      trTheirsStars = m.level >= 1 && m.level <= 3 ? m.level : 0;
      trTheirsRaised = buddyOfferGet(m, trTheirsRec);  // 2.3.3: a raised one, with its record
      trTheirsLevel = 0;
      trTheirsBlocked = false;
      if (trTheirsRaised) {
        KeptMon k;
        if (!keptUnpack(trTheirsRec, k)) trTheirsRaised = false;
        else trTheirsLevel = k.level(), trTheirsStars = k.stars(), trTheirsBlocked = !pet.canTakeRaised(trTheirs, trTheirsShiny);
      } else if (m.turn == BUDDY_OFFER_RAISED) {
        trTheirsBlocked = true;  // a raised one whose record didn't come through: not taken as a form alone
      }
      if (!m.ack && trMine) buddySendTrade(BM_OFFER, trMine, true);
      if (trPhase == TR_WAIT) trPhase = TR_REVIEW;
      break;
    case BM_CONFIRM:
      if (!tradeOpen) break;
      trTheirConfirm = true;
      if (!m.ack && (trPhase == TR_WAITC || trPhase == TR_DONE)) buddySendTrade(BM_CONFIRM, trMine, true);
      break;
    default: break;
  }
}

void tradeFinish() {
  bool isNew = pet.tradeAway(trMine, trTheirs, trMineShiny, trTheirsShiny, trTheirsStars,  // yours leaves, theirs comes in
                             trTheirsRaised ? trTheirsRec : nullptr);                        // (a raised one at its level)
  Serial.printf("buddy: trade, gives #%d%s receives #%d%s new=%d\n", trMine, trMineShiny ? " shiny" : "", trTheirs,
                trTheirsShiny ? " shiny" : "", isNew);
  sfxPlay(SFX_MEDAL);
  trPhase = TR_DONE;
  trT = millis();
}

void buddyTick(uint32_t now) {
  if (buddyFake)  // never time out (until reboot: they only exist in test mode)
    for (BuddyPeer &p : bPeers) p.seen = now;
  if (!buddyNetUp()) {
    if (!buddyFake)
      for (BuddyPeer &p : bPeers) p.on = false;
  } else {
    if (now - buddyHelloT > BUDDY_HELLO_MS && !pet.isEgg() && !pet.ceremony && !pet.awaitingEggPick() && !pet.awaitingStarter()) {
      buddyHelloT = now;
      buddySendHello();
    }
    BuddyMsg m;
    for (int i = 0; i < 8 && buddyNetPoll(m); i++) buddyHandle(m, now);
    if (buddyNetRelayFresh()) {
      scoreReportAll();  // the relay keeps the leaderboard: each game's best, and the heaviest fish
      boardAsk(true);    // ...and sends its best three of each back, for the Games menu's leaderboard pages
    }
    fishKindsTick(now);                           // ...and each kind of fish's
    buddyReadyTick(now);
  }
  // touches and messages have already stamped bsT and trT with millis(): with the old now the subtraction would wrap around
  now = millis();

  for (int i = 0; i < BUDDY_MAX; i++) {
    if (buddyPeerGone(bPeers[i], now)) bPeers[i].on = false;
    if (!bPeers[i].on && buddyPmdDex[i]) {
      buddyPmd[i].unload();
      buddyPmdDex[i] = 0;
    }
    // the sprite is loaded outside the network code: if it doesn't fit, that buddy is simply not drawn
    if (bPeers[i].on && buddyPmdDex[i] != bPeers[i].dex) {
      buddyPmd[i].load(bPeers[i].dex, bPeers[i].shiny);
      buddyPmdDex[i] = bPeers[i].dex;
    }
  }
  pet.buddiesOnScreen(partyBuddies());
  if (!bPeers[bCur].on) {
    buddyNetSetPeer(0);
    buddyMenuOpen = playMenuOpen = false;
    if (sdOpen || vbOpen || (surfOpen && surfDuel)) {
      buddySetNote(S_BUDDY_LEFT_FMT);
      if (sdOpen) sdClose();
      if (vbOpen) vbClose();
      if (surfOpen && surfDuel) closeSurf();
    }
    if (bPvp && bPhase < BP_END) {
      if (bPhase != BP_RAN) buddyGoneFromBattle();
    } else if (tradeOpen && trPhase != TR_DONE) {
      tradeClose(false);
    } else if (bsState != BS_IDLE && !bPvp && !tradeOpen) {
      buddyEndSession();
    }
    // with nothing left in progress, the menu moves on to another buddy that is still here
    if (bsState == BS_IDLE && !bPvp && !tradeOpen)
      for (int i = 0; i < BUDDY_MAX; i++)
        if (bPeers[i].on) {
          buddySelect(i);
          break;
        }
    return;
  }

  if (bsState == BS_INVITED && choiceKind != 5) buddyDeclineInvite();  // time ran out
  sdTick(now);
  vbTick(now);

  if (bsState == BS_INVITING && now - bsT > BUDDY_REPLY_MS) {
    buddySetNote(S_BUDDY_BUSY_FMT);
    buddyEndSession();
  }
  if (bsState == BS_SYNC && now - bsT > BUDDY_REPLY_MS) buddyEndSession();
  if (tradeOpen && trPhase != TR_DONE && now - trT > 90000UL) tradeClose(true);  // nobody responds
  if (tradeOpen && trPhase == TR_WAITC && trTheirConfirm) tradeFinish();

  if (now - bsResendT < BUDDY_RESEND_MS) return;
  bsResendT = now;
  if (bsState == BS_INVITING) {
    BuddyMsg m = buddyMsg(BM_INVITE);
    m.kind = bsKind;
    buddyNetSend(m);
  } else if (bsState == BS_SYNC) {
    buddySendFighter(false);
  } else if (bPvp && bPhase == BP_WAIT) {
    buddySendMove(bPvpTurn, bPvpMine, false);
  } else if (tradeOpen && trPhase == TR_WAIT) {
    buddySendTrade(BM_OFFER, trMine, false);
  } else if (tradeOpen && trPhase == TR_WAITC) {
    buddySendTrade(BM_CONFIRM, trMine, false);
  }
}

bool buddyVisible() {
  return buddyCount(bPeers) && !pet.isEgg() && !pet.sleeping && !pet.ceremony;
}

// buddies on the main screen right now (0 = none): with 2 or more everyone stands in a row
// buddies standing on the main screen, for where everyone stands: they stay while yours sleeps
// (only tapping them and their notice wait until it wakes up: buddyVisible)
int partyBuddies() {
  bool shown = buddyCount(bPeers) && !pet.isEgg() && !pet.ceremony;
  return shown ? buddyCount(bPeers) : 0;
}

// others at home (the buddies, then the daily visitor): the balloons' count. With any, yours stands in the middle
// (partyAtHome, partyScale in buddy.h)
int partyOthers() {
  int n = partyBuddies();
  if (visitPhase == VP_ENTER || visitPhase == VP_HANG || visitPhase == VP_LEAVE) n++;
  return n;
}
// Round ten (Fedor: "showing one in full size on the left of your character and if there are more, we can make the
// balloons a button"): one other at most stands at home with yours, the first buddy (or the visitor, with none), at
// full size on its left (PARTY_ONE_X); with more around the balloons show how many, and open the yard where they all
// are (renderYard). Yours stands as it does with one other
int partyAtHome() { return partyOthers() ? 1 : 0; }

// Taking turns at home (Fedor, 2026-12-09: "when there is more than one visitor/friend, lets have them cycle on the
// homepage every few minutes. That way, its not just one."): with two or more around, the one beside yours hands over
// every HOME_TURN_MS, in the yard's order (the buddies, then the visitor): it walks off to the left and the next walks
// in from there, as the visitor comes and goes. One that leaves hands over at once, the next walking in; the visitor
// arriving with nobody else here walks in by itself, and its walk out at its hour's end keeps the spot till it's gone.
bool homeHere(int8_t w) {
  if (w >= 0) return w < BUDDY_MAX && bPeers[w].on && partyBuddies();
  return w == -1 && visitorHere();
}
int8_t homeAfter(int8_t w) {  // the next after w in the yard's order; w not there: the first; -2 nobody
  int8_t who[BUDDY_MAX + 1];
  int n = partyFriends(who);
  if (!n) return -2;
  for (int i = 0; i < n; i++)
    if (who[i] == w) return who[(i + 1) % n];
  return who[0];
}
void homeTick(uint32_t now) {
  if (homeWho == -1 && visitPhase == VP_LEAVE) return;  // the visitor walking out at its hour's end: let it go first
  if (homePhase == HOME_OUT) {
    if (now - homeT < HOME_WALK_MS) return;
    homeWho = homeAfter(homeWho);  // (by who is here now: one may have come or gone meanwhile)
    homePhase = homeWho == -2 ? HOME_STAY : HOME_IN;
    homeT = now;
    return;
  }
  if (!homeHere(homeWho)) {  // nobody yet, or it left: the next walks in (the visitor arriving alone: by itself)
    homeWho = homeAfter(homeWho);
    homePhase = homeWho == -2 || (homeWho == -1 && visitPhase == VP_ENTER) ? HOME_STAY : HOME_IN;
    homeT = now;
    return;
  }
  if (homePhase == HOME_IN) {
    if (now - homeT >= HOME_WALK_MS) homePhase = HOME_STAY, homeT = now;
    return;
  }
  if (homeWho == -1 && visitPhase != VP_HANG) return;  // (still walking in on its arrival)
  int8_t who[BUDDY_MAX + 1];
  if (partyFriends(who) >= 2 && now - homeT >= HOME_TURN_MS) homePhase = HOME_OUT, homeT = now;
}
// where the one at home stands now, and which way it walks (-1 off to the left, 1 in, 0 standing)
int homeX(uint32_t now, int *dir) {
  uint32_t t = now - homeT;
  float p = t >= HOME_WALK_MS ? 1.0f : (float)t / HOME_WALK_MS;
  *dir = homePhase == HOME_OUT ? -1 : homePhase == HOME_IN ? 1 : 0;
  int g = homeGuestX();
  if (homePhase == HOME_OUT) return g - (int)((g + 80) * p);
  if (homePhase == HOME_IN) return -80 + (int)((g + 80) * p);
  return g;
}

// the buddy the menu, battles and trades are about; direct messages go to it
void buddySelect(int i) {
  bCur = i;
  buddyNetSetPeer(bPeers[i].id);
}

void drawBuddyPet(uint32_t now) {
  int n = partyOthers();
  homeTick(now);
  if (!partyBuddies()) return;  // not standing on the main screen right now (no Pokemon yet, a farewell)
  int i = homeWho;  // the one whose turn it is, at full size on the left of yours (the rest are in the yard)
  if (i < 0 || !buddyPmd[i].loaded) return;
  uint8_t act = ((now + i * 1300) / 5000) % 2 && buddyPmd[i].has(PMD_HOP) ? PMD_HOP : PMD_IDLE;
  bool walk = v2Walking && buddyPmd[i].has(PMD_WALKD);  // V2: it walks beside yours, a little out of step
  if (walk) act = PMD_WALKD;
  int dir, bx = homeX(now, &dir), gy = v2GroundAt(bx);  // on the hill's curve (scene_v2.h)
  if (dir) {  // its turn starting or ending: walking in or off to the left
    walk = false;
    uint8_t w = dir < 0 ? PMD_WALKL : PMD_WALKR;
    act = buddyPmd[i].has(w) ? w : PMD_IDLE;
  }
  int gs = homeGuestScale();  // (half size beside a wide one of yours: homeSpotsFor; 0 no room, in the yard this turn)
  if (!gs) return;
  v2PetShadow(bx, gy - 4 + v2Bob, gs == 2 ? 18 : 30);
  if (!dir) V2_HOVER_RISE(bx - partyHalf(1), gy - partyTall(1), 2 * partyHalf(1), partyTall(1));  // under the mouse: it rises off its shadow (hover_v2.h)
  gPmdCeil = 112;
  if (gs == 2) gPmdForceScale = 2;
  drawPmdActM(buddyPmd[i], act, bx, gy + v2Bob, walk ? v2WalkT() + i * 300 : dir ? now - homeT : now, true, false, 4);
  gPmdForceScale = 0;
  gPmdCeil = -1;
  if (n == 1 && !dir && (now / 900) % 4 == 0) drawMap(SPR_HEART, 32, (homeGuestX() + homeMineX()) / 2 - 20, PET_GROUND - 150, 1, false);  // they get along
}

// Party Boost in wild battles and the dungeon (not between buddies: both sides would have it)
void partyBoostFighter(BtlFighter &f) {
  if (!partyBoostOn()) return;
  f.atk += PARTY_STAT_BONUS;
  f.def += PARTY_STAT_BONUS;
  f.spe += PARTY_STAT_BONUS;
}

// the buddy notice and, on top of everything, the notes about what happened
void drawBuddyTop() {
  char b[44];
  setSize(2);
  if (timeLeft(buddyNoteUntil)) {
    int w = textW(buddyNote, 2) + 24;
    gFillRR(CX - w / 2, BUDDY_PILL_Y, w, BUDDY_PILL_H, 12, UI_INK);
    gfx->setTextColor(UI_WHITE);
    setCur(centerX(buddyNote, 2), BUDDY_PILL_Y + 8);
    printT(buddyNote);
  } else if (partyPillShown()) {  // a buddy or a visitor around: the Party Boost button
    (void)b;  // V2: the round button, drawn behind the Pokemon by the home (v2PartyBadge)
  }
}

// the buddy under a touch on the main screen (its notice counts too), -1 if none
// the visitor under a tap at home, once it has arrived and stands with the others
bool visitorAt(int16_t x, int16_t y) {
  if (visitPhase != VP_HANG || pet.isEgg() || pet.sleeping || pet.ceremony || homeWho != -1 || homePhase != HOME_STAY ||
      !homeGuestScale()) return false;
  int gx = homeGuestX(), gy = v2GroundAt(gx);  // V2: standing on the hill's curve
  return abs(x - gx) < partyHalf(1) && y > gy - partyTall(1) && y < gy;
}

int buddyAt(int16_t x, int16_t y) {
  if (!partyBuddies() || !buddyVisible()) return -1;  // asleep: they are there, but not for playing
  int i = homeWho, gx = homeGuestX(), gy = v2GroundAt(gx);  // V2: on the hill's curve (the one whose turn it is)
  return i >= 0 && homeHere(i) && homePhase == HOME_STAY && homeGuestScale() && abs(x - gx) < partyHalf(1) && y > gy - partyTall(1) && y < gy ? i : -1;
}

// the buddy menu's rows: Battle, Trade, Play (the close button under them)
#define BUDDY_ROWS 3
#define BUDDY_ROW_Y 172
#define BUDDY_ROW_STEP 58
#define BUDDY_ROW_H 48
static const StrId BUDDY_ROW_LABEL[BUDDY_ROWS] = { S_BUDDY_BATTLE, S_BUDDY_TRADE, S_PLAY_BTN };
static const uint16_t BUDDY_ROW_COLOR[BUDDY_ROWS] = { UI_BAR_BAD, C565(0x1e, 0x7d, 0x3c), TYPE_ACCENT[TY_PSYCHIC] };

// a friend's stats (a buddy's, or the visitor's): sprite, level, and the bars of the stats pages
void drawFriendStatRow(int y, const char *label, uint16_t val, uint16_t color) {
  if (val) {
    drawCardStat(y, label, val, 260, color);
    return;
  }
  drawCardStat(y, label, 0, 260, color);  // an older version that doesn't send them: unknown
  gRect(330, y, 60, 16, UI_BG_DAY);
  gfx->setTextColor(UI_TRACK);
  setCur(330, y);
  printT("?");
}

void drawFriendStats(PmdMon &mon, const char *name, uint8_t level, const char *extra, uint16_t hp, uint16_t atk,
                     uint16_t def, uint16_t spe) {
  gfx->setTextColor(UI_INK);
  setSize(4);  // (the pixel grid: whole Knomi pixels; it was 3)
  setCur(centerX(name, 4), 40);
  printT(name);
  setSize(2);
  char b[40], lv[16];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), level);
  if (extra) snprintf(b, sizeof(b), "%s  %s", lv, extra);
  else snprintf(b, sizeof(b), "%s", lv);
  gfx->setTextColor(lerp565(UI_TRACK, UI_INK, 11, 16));
  setCur(centerX(b, 2), 78);
  printT(b);
  if (mon.loaded) drawPmdActM(mon, PMD_IDLE, CX, 190, millis(), true, false, 3);
  drawFriendStatRow(200, T(S_STAT_HP), hp, UI_BAR_OK);
  drawFriendStatRow(232, T(S_STAT_ATK), atk, UI_BAR_BAD);
  drawFriendStatRow(264, T(S_STAT_DEF), def, 0x4C98);
  drawFriendStatRow(296, T(S_STAT_SPE), spe, UI_BAR_WARN);
}

void drawPageDots(int pages, int cur) {  // as on the card
  v2PageOf(pages, cur);  // V2: above the X
  return;
}

// a buddy: page 0 its stats and Pokedex, page 1 Battle/Trade/Play
void renderBuddyMenu() {
  if (!bPeers[bCur].on) { buddyMenuOpen = false; return; }
  if (buddyPage == 0) {  // V2: its stats on the dimmed bedroom (Battle/Trade/Play is drawn over the home)
    int caught = 0;
    for (int d = 1; d <= 151; d++) caught += buddyRegHas(bPeers[bCur].reg, d);
    v2BuddyStats(caught);
    gfx->flush();
    return;
  }
  gfx->fillScreen(UI_BG_DAY);  // to the edge: no black ring
  char b[44];
  if (buddyPage == 0) {
    const BuddyPeer &p = bPeers[bCur];
    drawFriendStats(buddyPmd[bCur], buddyName(), p.level, p.shiny ? "*" : nullptr, p.hp, p.atk, p.def, p.spe);
    int caught = 0;
    for (int d = 1; d <= 151; d++) caught += buddyRegHas(p.reg, d);
    snprintf(b, sizeof(b), T(S_POKEDEX_FMT), caught);
    gfx->setTextColor(UI_INK);
    setCur(centerX(b, 2), 334);
    printT(b);
  } else {
    snprintf(b, sizeof(b), T(S_BUDDY_HERE_FMT), buddyName());
    gfx->setTextColor(UI_INK);
    setSize(2);
    setCur(centerX(b, 2), 66);
    printT(b);
    if (buddyPmd[bCur].loaded) drawPmdActM(buddyPmd[bCur], PMD_IDLE, CX, 160, millis(), true, false, 2);
    for (int i = 0; i < BUDDY_ROWS; i++) {
      int y = BUDDY_ROW_Y + i * BUDDY_ROW_STEP;
      bool off = i == 1 && !buddyTradeOk();  // Trade: nothing to trade on one side
      gFillRR(CX - 130, y, 260, BUDDY_ROW_H, 14, off ? UI_TRACK : BUDDY_ROW_COLOR[i]);
      gfx->setTextColor(off ? 0x8410 : UI_WHITE);
      setCur(centerX(T(BUDDY_ROW_LABEL[i]), 2), y + 17);
      printT(T(BUDDY_ROW_LABEL[i]));
    }
  }
  drawPageDots(2, buddyPage);
  drawCloseButton();
  gfx->flush();
}

// the candies left today, on the food menu's candy (icon at x, y, 54 px): a red badge, like an app's
// how many are left, on an icon's corner: a red badge with a white number (candies, Poke Balls)
void drawCountBadge(int cx, int cy, int n) {
  char b[8];
  snprintf(b, sizeof(b), "%d", n);
  setSize(2);
  int half = v2BadgeHalf(b, 13);  // (a pill for the tens: scene_v2.h)
  cx = v2BadgeMid(cx, 13, half);
  v2BadgeFill(cx, cy, 13, half, 0, UI_BAR_BAD);
  if (half) gDrawRR(cx - half, cy - 13, 2 * half + 1, 27, 13, UI_WHITE);
  else gDrawCircle(cx, cy, 13, UI_WHITE);
  gfx->setTextColor(UI_WHITE);
  v2BadgeNum(cx, cy, b);  // V2: centred on the disc (scene_v2.h)
}

// closing the buddy view: back to the yard if it came from there
void buddyMenuClose() {
  buddyMenuOpen = false;
  if (buddyFromParty && partyBoostOn()) partyOpen = true;
}

// the visitor counts once it has walked in, until it starts to leave
bool visitorHere() { return visitPhase == VP_ENTER || visitPhase == VP_HANG; }
bool partyBoostOn() { return (buddyCount(bPeers) > 0 || visitorHere()) && !pet.sleeping && !pet.isEgg(); }

// who is at home besides yours, as the yard has them: the buddies by slot, then the visitor (-1)
int partyFriends(int8_t *who) {
  int n = 0;
  for (int i = 0; i < BUDDY_MAX; i++)
    if (bPeers[i].on) who[n++] = i;
  if (visitorHere()) who[n++] = -1;
  return n;
}

// the green button at the top of the main screen, while there is a boost and no note over it
bool partyPillShown() {  // not over a note, nor the visitor's hello and goodbye
  return partyBoostOn() && !timeLeft(buddyNoteUntil) && visitPhase != VP_ANNOUNCE && visitPhase != VP_LEAVE;
}
bool partyPillAt(int16_t x, int16_t y) {
  // V2: the round button, and a little round it (V2_PB_*)
  int dx = x - homeBalloonsX(), dy = y - V2_PB_Y;  // (right of a wide one of yours: homeSpotsFor)
  return partyPillShown() && dx * dx + dy * dy <= (V2_PB_R + 8) * (V2_PB_R + 8);
}

// ---------- the yard: behind the balloons, everyone at home ----------
// Round ten (Fedor: "if there are more, we can make the balloons a button and have a visitors screen where all of them
// are playing together", then "overhead with them casually walking around"): the balloons open the home's yard from
// above, on the world's 4 px cells, in the place yours lives; everyone strolls about it, and now and then they pass
// that place's ball round (Fedor: "The cave can have a soccer ball, house can have a basketball, field can have a
// volleyball, forest can have a soccer ball too"). It took the place of the Party Boost list (the boost now sits
// under the sign); tapping one opens its page, as the list's rows did
static const char *const SPR_TG_BALL[12] = {  // a beach ball: red, blue and yellow panels round a white top, the
  "....kkkk....",                             // lower right in shade
  "..kkffwwkk..",
  ".kfffwwwrrk.",
  ".kwwwwrrrrk.",
  "kwwbwwrrrrrk",
  "kbbbbwrrrrrk",
  "kbbbbwwrrrRk",
  "kbbbbwwwrRRk",
  ".kbbbwwwsRk.",
  ".kbbbwwssRk.",
  "..kkbssskk..",
  "....kkkk....",
};
// each place's ball in the yard (the Beach has the beach ball): a soccer ball in the Forest and the Cave
static const char *const SPR_TG_SOCCER[11] = {
  "...kkkkk...",
  ".kkwwwwwkk.",
  ".kkkwwwkkk.",
  "kkkwwkwwkkk",
  "kwwwkkkwwwk",
  "kwwwkkkwwsk",
  "kwwwwwwwwsk",
  "kkkwwwwwskk",
  ".kkwwkwskk.",
  ".kkwkkkskk.",
  "...kkkkk...",
};
static const char *const SPR_TG_BASKET[11] = {  // a basketball at the Mansion
  "...kkkkk...",
  ".kkookookk.",
  ".kCookoOCk.",
  "kooCokoCoOk",
  "kooCokoCoOk",
  "kkkkkkkkkkk",
  "kooCokoCOOk",
  "kooCokoCOOk",
  ".kCookOOCk.",
  ".kkookOOkk.",
  "...kkkkk...",
};
static const char *const SPR_TG_VOLLEY[11] = {  // a volleyball in the Field: yellow, white and blue swirls
  "...kkkkk...",
  ".kkfffffkk.",
  ".kwwwffffk.",
  "kwwwwwffffk",
  "kwwwwwffffk",
  "kwwwvffffvk",
  "kwwvvvffvvk",
  "kwwvvvvvvvk",
  ".kwwvvvvvk.",
  ".kkwvvvvkk.",
  "...kkkkk...",
};
// the yard's painters, one a place (scYardTop), on whole 4 px cells
static void tgCells(int cx, int cy, int rx, int ry, uint32_t col) {  // (uint32_t: an Rgb, before its typedef in the prototypes)  // an ellipse of whole 4 px cells
  for (int y = (cy - ry) / 4 * 4; y <= cy + ry; y += 4)
    for (int x = (cx - rx) / 4 * 4; x <= cx + rx; x += 4) {
      float dx = (x + 2 - cx) / (float)rx, dy = (y + 2 - cy) / (float)ry;
      if (dx * dx + dy * dy <= 1) scCell(x, y, col);
    }
}
static void tgTree(int cx, int cy, int r) {  // a canopy from above, lit from the upper left, its shadow down right
  tgCells(cx + 10, cy + 10, r, r, 0x4F8A32);
  tgCells(cx, cy, r, r, 0x2F6A3A);
  tgCells(cx - 4, cy - 4, r - 6, r - 6, 0x3F8A4C);
  tgCells(cx - 10, cy - 10, r / 2, r / 2, 0x58B868);
  tgCells(cx - 14, cy - 14, r / 5, r / 5, 0x8CD08A);
}
static void scYardField(int tod) {
  scGradeTod = (uint8_t)tod;
  for (int y = 0; y < V2_W; y += 4)  // the lawn, mown in broad diagonal stripes
    for (int x = 0; x < V2_W; x += 4) scCell(x, y, ((x + y) / 56) % 2 ? 0x84C658 : 0x79BD4F);
  static const int16_t TUFT[14][2] = { { 100, 236 }, { 168, 300 }, { 288, 248 }, { 220, 352 }, { 120, 340 }, { 330, 320 },
                                       { 260, 196 }, { 196, 196 }, { 380, 252 }, { 80, 200 }, { 300, 360 }, { 150, 412 },
                                       { 232, 420 }, { 340, 140 } };
  for (auto &t : TUFT) {  // tufts: a little dark v
    scCell(t[0], t[1], 0x4F8A32);
    scCell(t[0] + 8, t[1], 0x4F8A32);
    scCell(t[0] + 4, t[1] + 4, 0x4F8A32);
  }
  for (float t = 0; t <= 1.0f; t += 0.01f) {  // the path from the door, worn edge first
    float u = 1 - t, x = u * u * 146 + 2 * u * t * 150 + t * t * 250, y = u * u * 164 + 2 * u * t * 330 + t * t * 480;
    tgCells((int)x, (int)y, 22, 22, 0xB89A5E);
  }
  for (float t = 0; t <= 1.0f; t += 0.01f) {
    float u = 1 - t, x = u * u * 146 + 2 * u * t * 150 + t * t * 250, y = u * u * 164 + 2 * u * t * 330 + t * t * 480;
    tgCells((int)x, (int)y, 16, 16, 0xD9B57E);
  }
  static const int16_t PEB[6][2] = { { 148, 200 }, { 156, 252 }, { 144, 300 }, { 168, 352 }, { 196, 400 }, { 220, 436 } };
  for (auto &q : PEB) scCell(q[0], q[1], 0xB8A890);
  // the house from above: its shadow, then the roof, lit on the north slope, the ridge across, a chimney, the step
  scRect(104, 88, 211, 167, 0x5E9A3E);
  scRect(92, 76, 199, 155, 0x1B1B25);
  scRect(96, 80, 195, 111, 0xF06A50);
  scRect(96, 116, 195, 151, 0xC8402C);
  scRect(96, 112, 195, 115, 0x8A2A1E);
  scRect(96, 92, 195, 95, 0xD85A42);
  scRect(96, 100, 195, 103, 0xD85A42);
  scRect(96, 128, 195, 131, 0xB03A28);
  scRect(96, 140, 195, 143, 0xB03A28);
  scRect(168, 84, 183, 99, 0x8A8FA6);
  scRect(172, 88, 179, 95, 0x2A2A34);
  scRect(136, 156, 155, 163, 0xC9B79A);
  // the fence along the top: its shadow, the rail, the posts
  scRect(236, 108, 407, 111, 0x5E9A3E);
  scRect(236, 100, 407, 103, 0xB38A58);
  for (int x = 236; x <= 400; x += 28) {
    scRect(x, 96, x + 7, 107, 0x9A6F43);
    scRect(x, 96, x + 7, 99, 0xB89068);
  }
  tgTree(418, 204, 32);  // (out at the edges: the lawn is for walking)
  tgTree(46, 304, 30);
  // the pond: a sandy shore, deeper water at the edge, glints and a lily pad with its flower
  tgCells(356, 404, 66, 42, 0xE2CF98);
  tgCells(356, 404, 58, 34, 0x4F93C4);
  tgCells(356, 408, 50, 26, 0x7CC4EA);
  scRect(324, 392, 343, 395, 0xD6F0FA);
  scRect(356, 416, 367, 419, 0xD6F0FA);
  tgCells(386, 408, 12, 8, 0x3C8A4C);
  scCell(388, 404, 0x7CC4EA);
  scCell(380, 404, 0xF08AA4);
  static const int16_t FL[6][2] = { { 284, 172 }, { 200, 232 }, { 108, 388 }, { 296, 292 }, { 248, 132 }, { 96, 180 } };
  for (auto &f : FL) {  // flowers: white, yellow, red
    scCell(f[0], f[1], 0xFFFFFF);
    scCell(f[0] + 8, f[1] + 4, 0xFFD95E);
    scCell(f[0] + 4, f[1] + 8, 0xE8503A);
  }
  scGradeTod = 0;
}
static uint32_t tgHash(int x, int y) {  // the same speckle every time
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
// the Forest: a sunny clearing ringed by pines from above, a fallen log, a stump, mushrooms and pink flowers
static void tgPine(int cx, int cy, int r) {
  tgCells(cx + 8, cy + 10, r, r, 0x23452A);  // its shadow
  for (int k = 0; k < 8; k++) {              // eight boughs round the edge
    float a = k * 0.7853982f + 0.39f;
    tgCells(cx + (int)(cosf(a) * r * 0.62f), cy + (int)(sinf(a) * r * 0.62f), r / 3 + 2, r / 3 + 2, 0x1F4A2A);
  }
  tgCells(cx, cy, r * 3 / 4, r * 3 / 4, 0x2F6A3A);
  for (int k = 0; k < 6; k++) {
    float a = k * 1.0471976f;
    tgCells(cx - 4 + (int)(cosf(a) * r * 0.36f), cy - 4 + (int)(sinf(a) * r * 0.36f), r / 5, r / 5, 0x3F8A4C);
  }
  tgCells(cx - 6, cy - 6, r / 5, r / 5, 0x6FB07A);
}
static void scYardForest(int tod) {
  scGradeTod = (uint8_t)tod;
  for (int y = 0; y < V2_W; y += 4)
    for (int x = 0; x < V2_W; x += 4) {
      float a = (x + 2 - 233) / 190.f, b = (y + 2 - 300) / 128.f, r = a * a + b * b;
      uint32_t h = tgHash(x / 4, y / 4);
      uint32_t col = r < 1 ? (h % 13 == 0 ? 0x79BD4F : 0x6DB673)             // the clearing, sunlit, a fleck of light here and there
                   : r < 1.18f ? (h % 3 ? 0x4F9A55 : 0x6DB673)                // its dappled edge
                   : h % 29 == 0 ? 0x7E5530 : h % 5 == 0 ? 0x2F5E36 : 0x3A7442;  // the floor under the pines, a leaf here and there
      scCell(x, y, col);
    }
  static const int16_t TUFT[8][2] = { { 196, 236 }, { 280, 380 }, { 150, 296 }, { 320, 300 }, { 236, 336 }, { 368, 352 },
                                      { 112, 260 }, { 268, 220 } };
  for (auto &t : TUFT) {
    scCell(t[0], t[1], 0x3F8A4C);
    scCell(t[0] + 8, t[1], 0x3F8A4C);
    scCell(t[0] + 4, t[1] + 4, 0x3F8A4C);
  }
  static const int16_t PINE[12][3] = { { 56, 168, 44 }, { 128, 100, 40 }, { 232, 84, 44 }, { 340, 100, 40 }, { 412, 168, 44 },
                                       { 448, 268, 36 }, { 20, 268, 36 }, { 48, 372, 40 }, { 420, 372, 40 }, { 120, 440, 34 },
                                       { 348, 440, 34 }, { 232, 470, 30 } };
  for (auto &q : PINE) tgPine(q[0], q[1], q[2]);
  // the fallen log: bark lit along the top, its cut end in rings
  scRect(296, 228, 375, 251, 0x1B1B25);
  scRect(300, 232, 371, 247, 0x7E5530);
  scRect(300, 232, 371, 235, 0x9A6F43);
  scRect(300, 244, 371, 247, 0x5E3A24);
  scRect(320, 236, 331, 239, 0x5E3A24);
  scRect(344, 240, 355, 243, 0x5E3A24);
  tgCells(376, 240, 14, 14, 0x1B1B25);
  tgCells(376, 240, 10, 10, 0xC9A26A);
  tgCells(376, 240, 6, 6, 0xA8804A);
  scCell(376, 240, 0x8A6236);
  // the stump
  tgCells(126, 350, 24, 20, 0x5E3A24);
  tgCells(124, 346, 20, 16, 0xC9A26A);
  tgCells(124, 346, 12, 10, 0xA8804A);
  tgCells(124, 346, 6, 4, 0xC9A26A);
  const ScKey mush[2] = { { 'r', 0xE8503A }, { 'w', 0xFFFFFF } };
  static const int16_t MU[5][2] = { { 280, 316 }, { 296, 324 }, { 180, 228 }, { 392, 300 }, { 160, 392 } };
  for (auto &q : MU) scSprite(SPR_V2_MUSH, 3, q[0], q[1], 4, mush, 2);
  static const int16_t PK[7][2] = { { 228, 268 }, { 240, 276 }, { 332, 344 }, { 344, 352 }, { 92, 300 }, { 196, 372 }, { 300, 196 } };
  for (auto &q : PK) scCell(q[0], q[1], SC_FOREST_PINK);
  scGradeTod = 0;
}
// the Beach: warm sand rippled by the wind, the sea along the bottom with its foam, two palms from above, a striped
// towel, shells, starfish and a crab
static void tgPalm(int cx, int cy) {
  for (int pass = 0; pass < 2; pass++)  // the fronds' shadow on the sand, then the fronds
    for (int k = 0; k < 6; k++) {
      float a = k * 1.0471976f + 0.3f;
      for (int t = 6; t <= 46; t += 4) {
        int w = t < 30 ? 8 : 6 - (t - 30) / 6;
        int x = cx + (int)(cosf(a) * t) + (pass ? 0 : 10), y = cy + (int)(sinf(a) * t) + (t * t) / 300 + (pass ? 0 : 12);
        tgCells(x, y, w, w, pass ? 0x58B868 : 0xCDB27A);
        if (pass && t > 10 && t < 40) scCell(x / 4 * 4, y / 4 * 4, 0x2F6A3A);
      }
    }
  tgCells(cx - 6, cy - 2, 6, 6, 0x7E5530);  // coconuts
  tgCells(cx + 6, cy - 4, 6, 6, 0x8A5A30);
  tgCells(cx, cy + 6, 6, 6, 0x6E4A24);
}
static int tgShore(int x) { return (376 + (int)(10 * sinf(x * 0.035f))) / 4 * 4; }
static void scYardBeach(int tod) {
  scGradeTod = (uint8_t)tod;
  scRect(0, 0, V2_W - 1, V2_W - 1, 0xE8D6A0);
  for (int y = 8; y < V2_W; y += 20)  // the wind's ripples
    for (int x = (y * 7) % 40; x < V2_W; x += 40) scRect(x, y, x + 15, y + 3, 0xDCC68E);
  for (int x = 0; x < V2_W; x += 4) {  // the wet sand, the foam, shallow water, then deeper
    int sy = tgShore(x);
    scRect(x, sy - 16, x + 3, sy - 1, 0xD2B880);
    scRect(x, sy, x + 3, sy + 3, 0xFFFFFF);
    scRect(x, sy + 4, x + 3, sy + 27, 0x7CC4EA);
    scRect(x, sy + 28, x + 3, V2_W - 1, SC_SEA);
  }
  static const int16_t GL[6][2] = { { 120, 420 }, { 300, 432 }, { 200, 448 }, { 360, 412 }, { 80, 404 }, { 260, 404 } };
  for (auto &g : GL) scRect(g[0], g[1], g[0] + 15, g[1] + 3, SC_SEA_HI);
  tgPalm(72, 224);
  tgPalm(404, 244);
  for (int x = 128; x < 200; x += 12) scRect(x, 276, x + 11, 323, (x / 12) % 2 ? 0xE8503A : 0xFFFFFF);  // the towel
  scRect(128, 272, 199, 275, 0xC8402C);
  scRect(128, 324, 199, 327, 0xC8402C);
  const ScKey shell[3] = { { 'p', 0xF08AA4 }, { 'w', 0xFFFFFF }, { 'o', 0xF5863D } };
  scSprite(SPR_V2_STARFISH, 4, 300, 212, 4, shell, 3);
  scSprite(SPR_V2_SHELL, 3, 340, 324, 4, shell, 3);
  scSprite(SPR_V2_STARFISH, 4, 96, 332, 4, shell, 3);
  scSprite(SPR_V2_SHELL, 3, 260, 348, 4, shell, 3);
  const ScKey crab[3] = { { 'r', 0xE86F5F }, { 'w', 0xFFFFFF }, { 'k', 0x1B1B25 } };
  scSprite(SPR_V2_CRAB, 6, 380, 340, 4, crab, 3);
  scGradeTod = 0;
}
// the Cave: a rocky floor walled in round the edge, a dark pool, stalagmites, glowing crystals and glints
static void tgRock(int cx, int cy, int r) {
  tgCells(cx + 6, cy + 8, r, r * 3 / 4, 0x2A2538);
  tgCells(cx, cy, r + 4, r * 3 / 4 + 4, 0x1B1B25);
  tgCells(cx, cy, r, r * 3 / 4, 0x6A6080);
  tgCells(cx - 4, cy - 4, r * 2 / 3, r / 2, 0x8A80A2);
  tgCells(cx - 6, cy - 6, r / 4, r / 5, 0xB4AACA);
}
static void scYardCave(int) {
  for (int y = 0; y < V2_W; y += 4)
    for (int x = 0; x < V2_W; x += 4) {
      int dx = x + 2 - 233, dy = y + 2 - 240;
      float d = sqrtf((float)(dx * dx + dy * dy));
      int jag = (int)(tgHash((int)(atan2f((float)dy, (float)dx) * 9) + 40, 7) % 18);
      uint32_t h = tgHash(x / 8, y / 8);
      uint32_t col = d > 214 + jag ? 0x201C2C : d > 198 + jag ? 0x2F2A3F : d > 194 + jag ? 0x494258
                   : h % 4 == 0 ? 0x544C68 : h % 7 == 0 ? 0x665C7C : 0x5C536E;
      scCell(x, y, col);
    }
  static const int16_t CRACK[3][4] = { { 180, 260, 8, 1 }, { 280, 220, 7, -1 }, { 220, 340, 6, 1 } };
  for (auto &c : CRACK)
    for (int k = 0; k < c[2]; k++) scCell(c[0] + k * 4, c[1] + ((k / 2) % 2) * 4 * c[3], 0x3A3450);
  tgCells(334, 372, 66, 38, 0x3A3450);  // the pool
  tgCells(334, 374, 58, 30, 0x243452);
  scCell(312, 364, 0x8FF0E0);
  scRect(340, 380, 351, 383, 0x3A5A7A);
  scCell(360, 368, 0x3FB8A8);
  tgRock(104, 236, 26);
  tgRock(372, 226, 24);
  tgRock(156, 372, 22);
  tgRock(300, 176, 16);
  static const int16_t CR[4][2] = { { 52, 300 }, { 396, 296 }, { 248, 128 }, { 72, 196 } };
  for (auto &c : CR) {
    tgCells(c[0] + 10, c[1] + 20, 30, 16, 0x6A7894);  // its glow on the floor, then a cluster of three
    scSprite(SPR_V2_CRYSTAL, 6, c[0] - 16, c[1] + 8, 4, SC_CRYSTAL_KEYS, 2);
    scSprite(SPR_V2_CRYSTAL, 6, c[0] + 16, c[1] + 12, 4, SC_CRYSTAL_KEYS, 2);
    scSprite(SPR_V2_CRYSTAL, 6, c[0], c[1], 4, SC_CRYSTAL_KEYS, 2);
  }
  static const int16_t GLINT[6][2] = { { 200, 220 }, { 280, 300 }, { 140, 300 }, { 252, 384 }, { 320, 248 }, { 180, 332 } };
  for (int k = 0; k < 6; k++) scCell(GLINT[k][0], GLINT[k][1], k % 2 ? 0x8FF0E0 : 0x3FB8A8);
}
// the Mansion: its slate roof and two turrets from above under the night, a gravel drive to its door with a lamp
// either side, a fenced graveyard, a bare tree and will-o'-wisps
static void scYardMansion(int) {
  for (int y = 0; y < V2_W; y += 4)
    for (int x = 0; x < V2_W; x += 4) {
      uint32_t h = tgHash(x / 8, y / 8);
      scCell(x, y, h % 5 == 0 ? 0x23263A : h % 7 == 0 ? 0x34384E : 0x2A2E42);
    }
  for (int y = 176; y < V2_W; y += 4) {  // the drive, widening toward you
    int w = 20 + (y - 176) / 12;
    scRect(233 - w - 4, y, 233 + w + 3, y + 3, 0x3A3A50);
    scRect(233 - w, y, 233 + w - 1, y + 3, (y / 4) % 5 ? 0x4A4A62 : 0x56566E);
  }
  // the roof: inked round, lit along its left by the moon, its ridge across, a chimney; the turrets as cones
  scRect(124, 84, 343, 179, 0x0D0B20);
  scRect(128, 88, 339, 175, 0x3D3262);
  for (int y = 96; y < 176; y += 12) scRect(128, y, 339, y + 1, 0x342A55);
  scRect(128, 128, 339, 131, 0x2C2448);
  scRect(128, 88, 135, 175, 0x5A4C8A);
  scRect(196, 96, 211, 111, 0x342A55);
  scRect(200, 100, 207, 107, 0x141024);
  for (int t = 0; t < 2; t++) {
    int cx = t ? 332 : 136, cy = 100;
    tgCells(cx, cy, 30, 30, 0x0D0B20);
    tgCells(cx, cy, 26, 26, 0x2C2448);
    tgCells(cx - 2, cy - 2, 18, 18, 0x3D3262);
    tgCells(cx - 4, cy - 4, 10, 10, 0x4E4280);
    tgCells(cx - 4, cy - 4, 4, 4, 0x7A6AA8);
  }
  for (int t = 0; t < 2; t++) {  // the lamps by the door, and their light on the drive
    int lx = t ? 264 : 196;
    tgCells(lx + 2, 196, 18, 12, 0x4A4234);
    scRect(lx, 188, lx + 7, 195, 0x0D0B20);
    scRect(lx + 2, 190, lx + 5, 193, 0xF0C04A);
  }
  // the graveyard: its iron fence, then the stones in two rows
  const ScKey stone[2] = { { 'o', 0x0D0B20 }, { 's', 0x5A5F7C } };
  scRect(320, 200, 427, 203, 0x0D0B20);
  scRect(320, 324, 427, 327, 0x0D0B20);
  scRect(320, 200, 323, 327, 0x0D0B20);
  for (int x = 320; x <= 424; x += 16) {
    scRect(x, 196, x + 3, 203, 0x0D0B20);
    scRect(x, 320, x + 3, 331, 0x0D0B20);
  }
  static const int16_t ST[5][2] = { { 336, 216 }, { 376, 220 }, { 336, 268 }, { 376, 272 }, { 404, 244 } };
  for (int i = 0; i < 5; i++) {
    scRect(ST[i][0] + 4, ST[i][1] + 28, ST[i][0] + 27, ST[i][1] + 31, 0x141626);
    scSprite(i == 2 ? SPR_V2_CROSS : SPR_V2_TOMB, 7, ST[i][0], ST[i][1], 4, stone, 2);
  }
  // the bare tree, as the home's (Fedor: from above, its boughs looked like a spider)
  tgCells(76, 280, 26, 8, 0x1A1C2C);
  const ScKey bare[1] = { { '1', 0x5A3E2A } };
  scSprite(SPR_V2_BARE, 11, 52, 236, 4, bare, 1);
  static const int16_t WISP[3][2] = { { 140, 332 }, { 300, 368 }, { 188, 236 } };
  for (auto &w : WISP) {
    tgCells(w[0], w[1], 12, 10, 0x3E2E5A);
    scRect(w[0] - 4, w[1] - 4, w[0] + 3, w[1] + 3, 0xB070F0);
    scCell(w[0] - 4, w[1] - 4, 0xE0B8FF);
  }
}
static void scYardTop(int key) {  // key: zone * 4 + the time of day (the Cave and the Mansion look the same at every hour)
  scScreen();
  int zone = key / 4, tod = key % 4;
  if (zone == Z_FOREST) scYardForest(tod);
  else if (zone == Z_BEACH) scYardBeach(tod);
  else if (zone == Z_CAVE) scYardCave(tod);
  else if (zone == Z_MANSION) scYardMansion(tod);
  else scYardField(tod);
}
struct TgWalker { float x, y; int16_t tx, ty; uint32_t rest; uint8_t act; };
static TgWalker tgW[6];
static int tgN = -1;
static uint32_t tgLast = 0, tgRng = 0x2545F491;
static uint32_t tgRand() { tgRng = tgRng * 1664525u + 1013904223u; return tgRng >> 8; }
static uint8_t tgZone = Z_FIELD;
// the ball game: every few seconds whoever is nearest goes to the ball and passes it round, everyone taking turns, a
// few passes, then it lies where it stopped. Each ball plays its own way (TB_*)
enum { TB_ROLL, TB_LOB, TB_BOUNCE, TB_VOLLEY, TB_DROP, TB_STILL = 255 };
static float tbX = -1, tbY, tbZ, tbSX, tbSY, tbSZ, tbEX, tbEY, tbEZ;  // on the ground at (x, y), z up; a flight's ends
static uint32_t tbT0, tbDur, tbNext, tbHold, tbHad[6], tbKick[6];
static uint8_t tbFl = TB_STILL, tbLeft;  // the flight under way; the passes left in this game
static int8_t tbBy = -1, tbTo = -1;  // who plays it next, and to whom
// the game over, their thanks: as the last pass lands everyone stops and turns to you, and one after the other each hops
// and two hearts pop up over its head and float up (Fedor 2026-12-15: "when they stop actually throwing the ball, lets
// have some hearts pop up above the pokemon as if they are having fun and thanking us")
#define YARD_BOARD_TEXT_MAX 290  // the yard's green board: its text no wider (the board's top corners at y 69 inside the rim)
#define TB_CHEER_GAP 200  // ms: the next one's after the one before
#define TB_HEART_GAP 450  // its second heart after its first
#define TB_HEART_MS 1200  // a heart's time up
static uint32_t tbCheerT = 0;  // when the last pass lands (0: no game ending)
static bool tbCheered = false;  // ...and it has: the hearts are up
// a heart in the yard on the world's 4 px grid, its middle at cx and its point at bottom: Berry Drop's life heart
// (36 x 32), or a smaller one as it pops in and out (20 x 20)
static void yardHeart(int cx, int bottom, bool small) {
  static const char *const SMALL[5] = { ".k.k.", "krkrk", "krrrk", ".krk.", "..k.." };
  const char *const *art = small ? SMALL : V2_LIFE_HEART;
  int w = small ? 5 : 9, h = small ? 5 : 8, x0 = SNAP4(cx - w * 2 + 2), y0 = SNAP4(bottom - h * 4 + 2);
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) {
      char ch = art[r][c];
      if (ch == '.') continue;
      gRect(x0 + c * 4, y0 + r * 4, 4, 4, ch == 'k' ? UI_INK : ch == 'w' ? UI_WHITE : ch == 'R' ? C565(0xb5, 0x32, 0x24) : UI_BAR_BAD);
    }
}
static uint8_t tbStyle() { return tgZone == Z_BEACH ? TB_LOB : tgZone == Z_MANSION ? TB_BOUNCE : tgZone == Z_FIELD ? TB_VOLLEY : TB_ROLL; }
static int tbHeldZ() { return tbStyle() == TB_VOLLEY ? 40 : tbStyle() == TB_BOUNCE ? 28 : 0; }  // where it's played: head, chest, feet
static bool tgOut(int x, int y, int cx, int cy, int rx, int ry) {  // clear of an ellipse
  float a = (x - cx) / (float)rx, b = (y - cy) / (float)ry;
  return a * a + b * b >= 1;
}
static bool tgFree(int x, int y) {  // where feet may go, clear of the place's things
  int dx = x - 233, dy = y - 233;
  if (dx * dx + dy * dy > 180 * 180 || y < 196 || y > 392) return false;
  switch (tgZone) {
    case Z_FOREST:  // in the clearing, round the log and the stump
      return !tgOut(x, y, 233, 300, 154, 98) && tgOut(x, y, 338, 240, 64, 34) && tgOut(x, y, 126, 350, 44, 38);
    case Z_BEACH:  // on the dry sand, round the palms
      return y <= 340 && tgOut(x, y, 72, 228, 62, 54) && tgOut(x, y, 404, 248, 60, 54);
    case Z_CAVE:  // inside the walls, round the pool, the rocks and the crystals
      return dx * dx + (y - 240) * (y - 240) < 168 * 168 && tgOut(x, y, 334, 372, 94, 62) && tgOut(x, y, 104, 236, 50, 42) &&
             tgOut(x, y, 372, 226, 48, 42) && tgOut(x, y, 156, 372, 46, 40) && tgOut(x, y, 62, 322, 54, 42) && tgOut(x, y, 406, 318, 54, 42);
    case Z_MANSION:  // on the lawn and the drive, outside the graveyard, round the tree
      return y >= 236 && !(x > 300 && y < 352) && tgOut(x, y, 72, 266, 52, 44);
    default:  // the Field: on the lawn, not in front of the house, round the trees and the pond
      return !(x < 214 && y < 216) && tgOut(x, y, 356, 404, 96, 70) && tgOut(x, y, 418, 204, 62, 62) && tgOut(x, y, 46, 304, 58, 58);
  }
}
static void tgPick(int i, int m, bool place) {  // the roomiest of a few free spots: farthest from the others and their goals
  int bx = 233, by = 300, best = -1;
  for (int tries = 0; tries < 40; tries++) {
    int x = 56 + tgRand() % 355, y = 196 + tgRand() % 197;
    if (!tgFree(x, y)) continue;
    int room = 1 << 30;
    for (int j = 0; j < m; j++) {
      if (j == i) continue;
      int a = (x - tgW[j].tx) * (x - tgW[j].tx) + (y - tgW[j].ty) * (y - tgW[j].ty);
      if (a < room) room = a;
      if (!place) {
        int b = (x - (int)tgW[j].x) * (x - (int)tgW[j].x) + (y - (int)tgW[j].y) * (y - (int)tgW[j].y);
        if (b < room) room = b;
      }
    }
    if (tbX >= 0) {  // and the ball
      int c = (x - (int)tbX) * (x - (int)tbX) + (y - (int)tbY) * (y - (int)tbY);
      if (c < room) room = c;
    }
    if (room > best) best = room, bx = x, by = y;
  }
  tgW[i].tx = bx, tgW[i].ty = by;
  if (place) tgW[i].x = bx, tgW[i].y = by;
}
static uint8_t tgWalkAct(PmdMon &m, float dx, float dy) {  // the walk facing where it goes, as near as it has
  static const uint8_t DIR8[8] = { PMD_WALKR, PMD_WALKDR, PMD_WALKD, PMD_WALKDL, PMD_WALKL, PMD_WALKUL, PMD_WALKU, PMD_WALKUR };
  int s = (int)lroundf(atan2f(dy, dx) / 0.7853982f);
  uint8_t a = DIR8[(s % 8 + 8) % 8];
  if (m.has(a)) return a;
  if (fabsf(dx) > fabsf(dy)) {
    a = dx < 0 ? PMD_WALKL : PMD_WALKR;
    if (m.has(a)) return a;
  }
  a = dy < 0 ? PMD_WALKU : PMD_WALKD;
  if (m.has(a)) return a;
  return m.has(PMD_WALKD) ? PMD_WALKD : PMD_IDLE;
}
static void tbFly(float ex, float ey, float ez, uint8_t fl, uint32_t now) {  // the ball sets off from where it is
  static const float SPD[4] = { 0.17f, 0.11f, 0.18f, 0.13f };  // px a ms: roll, lob, bounce, volley
  float d = sqrtf((ex - tbX) * (ex - tbX) + (ey - tbY) * (ey - tbY));
  tbSX = tbX, tbSY = tbY, tbSZ = tbZ, tbEX = ex, tbEY = ey, tbEZ = ez, tbFl = fl, tbT0 = now;
  tbDur = fl == TB_DROP ? 700 : 300 + (uint32_t)(d / SPD[fl]);
}
static bool tbStep(uint32_t now) {  // along its flight; true the moment it gets there
  if (tbFl == TB_STILL) return false;
  float f = (now - tbT0) / (float)tbDur;
  if (f > 1) f = 1;
  float g = f, z = 0, d = sqrtf((tbEX - tbSX) * (tbEX - tbSX) + (tbEY - tbSY) * (tbEY - tbSY));
  switch (tbFl) {
    case TB_ROLL:  // a low kick: one skip, then it rolls to a stop
      g = 1 - (1 - f) * (1 - f);
      z = tbSZ * (1 - f) + (f < 0.4f ? 14 * sinf(3.14159f * f / 0.4f) : f < 0.65f ? 5 * sinf(3.14159f * (f - 0.4f) / 0.25f) : 0);
      break;
    case TB_LOB:  // high and floaty, then one little bounce
      if (f < 0.8f) {
        float u = f / 0.8f;
        g = 0.88f * u, z = tbSZ * (1 - u) + (50 + d * 0.2f) * 4 * u * (1 - u);
      } else {
        float v = (f - 0.8f) / 0.2f;
        g = 0.88f + 0.12f * v, z = 48 * v * (1 - v);
      }
      break;
    case TB_BOUNCE:  // a bounce pass, chest to chest
      if (f < 0.5f) { float u = f / 0.5f; z = tbSZ * (1 - u) + 16 * u * (1 - u); }
      else { float v = (f - 0.5f) / 0.5f; z = tbEZ * v + 40 * v * (1 - v); }
      break;
    case TB_VOLLEY:  // up high, and played before it lands
      z = tbSZ * (1 - f) + tbEZ * f + fminf(100, 60 + d * 0.2f) * 4 * f * (1 - f);
      break;
    default:  // TB_DROP: it falls, bounces twice and lies there
      if (f < 0.45f) { float u = f / 0.45f; z = tbSZ * (1 - u * u); }
      else if (f < 0.78f) { float v = (f - 0.45f) / 0.33f; z = tbSZ * 1.4f * v * (1 - v); }
      else { float w = (f - 0.78f) / 0.22f; z = tbSZ * 0.48f * w * (1 - w); }
  }
  tbX = tbSX + (tbEX - tbSX) * g, tbY = tbSY + (tbEY - tbSY) * g, tbZ = z;
  if (f < 1) return false;
  tbZ = tbFl == TB_DROP ? 0 : tbEZ;
  tbFl = TB_STILL;
  return true;
}
static void tbSpot(int to, float &px, float &py) {  // where to stand to play it on to 'to': just behind the ball
  float bx = tbFl == TB_STILL ? tbX : tbEX, by = tbFl == TB_STILL ? tbY : tbEY;
  float vx = tgW[to].x - bx, vy = tgW[to].y - by, l = sqrtf(vx * vx + vy * vy);
  if (l < 1) vx = 1, vy = 0, l = 1;
  px = bx - vx / l * 30, py = by - vy / l * 22;
}
static int tbChoose(int a, int b, int m) {  // whose turn: not a (who'll have it), nor b (who passed it) if there's anyone else;
  int best = -1;                            // the one who's waited longest, give or take
  uint32_t bs = 0xFFFFFFFF;
  for (int j = 0; j < m; j++) {
    if (j == a || (j == b && m > 2)) continue;
    uint32_t s = tbHad[j] + tgRand() % 1500;
    if (s < bs) bs = s, best = j;
  }
  return best;
}
static void tbOpen(int i, int m, uint32_t now) {  // the one it's for gets into space (90 to 170 px from the ball, away
  float bx = tbFl == TB_STILL ? tbX : tbEX, by = tbFl == TB_STILL ? tbY : tbEY;  // from the rest), then watches for it
  float d0 = sqrtf((tgW[i].x - bx) * (tgW[i].x - bx) + (tgW[i].y - by) * (tgW[i].y - by));
  tgW[i].rest = now + 60000;
  tgW[i].act = PMD_IDLE;
  tgW[i].tx = (int16_t)tgW[i].x, tgW[i].ty = (int16_t)tgW[i].y;
  if (d0 >= 90 && d0 <= 170) return;
  int best = -1;
  for (int tries = 0; tries < 40; tries++) {
    int x = 56 + tgRand() % 355, y = 196 + tgRand() % 197;
    float d = sqrtf((x - bx) * (x - bx) + (y - by) * (y - by));
    if (d < 90 || d > 170 || !tgFree(x, y)) continue;
    int room = 1 << 30;
    for (int j = 0; j < m; j++) {
      if (j == i) continue;
      int a = (x - (int)tgW[j].x) * (x - (int)tgW[j].x) + (y - (int)tgW[j].y) * (y - (int)tgW[j].y);
      if (a < room) room = a;
    }
    if (room > best) best = room, tgW[i].tx = x, tgW[i].ty = y;
  }
}
static void tbPass(int m, uint32_t now) {  // tbBy plays it to tbTo: it lands just in front of them
  int by = tbBy, to = tbTo;
  float ux = tbX - tgW[to].x, uy = tbY - tgW[to].y, l = sqrtf(ux * ux + uy * uy);
  if (l < 1) ux = 1, uy = 0, l = 1;
  float ex = tgW[to].x + ux / l * 30, ey = tgW[to].y + uy / l * 22, cx = ex - 233, cy = ey - 233, r = sqrtf(cx * cx + cy * cy);
  if (r > 170) ex = 233 + cx * 170 / r, ey = 233 + cy * 170 / r;
  tbFly(ex, ey, tbHeldZ(), tbStyle(), now);
  tbKick[by] = tbHad[by] = now;
  tgW[by].rest = now + 900 + tgRand() % 900;  // a moment watching it go, then off for a stroll
  tgW[by].act = PMD_IDLE;
  tgPick(by, m, false);
  if (--tbLeft) {
    tbBy = to;
    tbTo = tbChoose(to, by, m);
    tbOpen(tbTo, m, now);
  } else {  // the last pass: it lands, and they leave it there
    tgW[to].rest = now + tbDur + 800;
    tgPick(to, m, false);
    tbBy = tbTo = -1;
    tbNext = now + tbDur + 4000 + tgRand() % 4000;
    tbCheerT = (now + tbDur) | 1, tbCheered = false;  // (their thanks as it lands)
  }
}
void renderYard() {
  uint32_t now = millis();
  int8_t who[BUDDY_MAX + 1];
  int n = partyFriends(who), m = n + 1 > 6 ? 6 : n + 1;
  PmdMon *mon[6];
  mon[0] = &pmd;
  for (int r = 0; r < m - 1; r++) mon[r + 1] = who[r] < 0 ? &visitPmd : &buddyPmd[who[r]];
  uint8_t zone = v2HomeZone();
  if (zone >= ZONE_COUNT) zone = Z_FIELD;  // (the Meadow, with no Pokemon yet: there's no party then)
  if (tgN != m || tgZone != zone) {  // a new crowd, or somewhere else: everyone somewhere free
    tgN = m;
    tgZone = zone;
    tgLast = now;
    tbFl = TB_STILL, tbBy = tbTo = -1, tbZ = 0, tbNext = now + 1500;  // the ball first, near the middle (on the Beach
    tbX = zone == Z_BEACH ? 232 : 233, tbY = zone == Z_BEACH ? 336 : 330;  // by the towel), and everyone round it
    for (int i = 0; i < 6; i++) tbHad[i] = tbKick[i] = 0;
    tbCheerT = 0, tbCheered = false;
    for (int i = 0; i < m; i++) tgW[i].tx = tgW[i].ty = -999;
    for (int i = 0; i < m; i++) {
      tgPick(i, m, true);
      tgW[i].rest = now + 400 + tgRand() % 2400;
      tgW[i].act = PMD_IDLE;
    }
  }
  uint32_t dt = now - tgLast;
  if (dt > 120) dt = 120;
  tgLast = now;
  uint8_t fl = tbFl;
  if (tbStep(now) && fl != TB_DROP) {  // the ball got there: played on, held a moment, or (missed) it drops
    bool there = false;
    if (tbBy >= 0) {
      float px, py;
      tbSpot(tbTo, px, py);
      there = (tgW[tbBy].x - px) * (tgW[tbBy].x - px) + (tgW[tbBy].y - py) * (tgW[tbBy].y - py) < 10 * 10;
    }
    uint8_t st = tbStyle();
    if (st == TB_VOLLEY || st == TB_BOUNCE) {
      if (there) tbHold = now + (st == TB_BOUNCE ? 350 : 0);
      else tbFly(tbX, tbY, 0, TB_DROP, now);
    } else tbHold = now + 150;
  }
  if (tbCheerT && !tbCheered && (int32_t)(now - tbCheerT) >= 0) {  // the last pass down: everyone stops and turns to you,
    tbCheered = true;                                                // each its hop as its first heart pops (as it plays the ball)
    uint32_t end = tbCheerT + (m - 1) * TB_CHEER_GAP + TB_HEART_GAP + TB_HEART_MS;
    for (int i = 0; i < m; i++) {
      tgW[i].rest = end, tgW[i].act = PMD_IDLE;
      tbKick[i] = tbCheerT + i * TB_CHEER_GAP;
    }
  }
  if (tbBy < 0 && tbFl == TB_STILL && m >= 2 && (int32_t)(now - tbNext) >= 0) {  // a game: the nearest goes for the ball
    int k = 0;
    float kd = 1e9f;
    for (int j = 0; j < m; j++) {
      float a = tgW[j].x - tbX, b = tgW[j].y - tbY;
      if (a * a + b * b < kd) kd = a * a + b * b, k = j;
    }
    tbBy = k;
    tbTo = tbChoose(k, -1, m);
    tbLeft = 4 + tgRand() % 4;
    tbOpen(tbTo, m, now);
  }
  for (int i = 0; i < m; i++) {  // a stroll, a rest, another stroll: about 40 px a second
    TgWalker &w = tgW[i];
    if (i == tbBy) {  // off to the ball, at a trot; there, it's played on when it's down (or held a moment)
      float px, py;
      tbSpot(tbTo, px, py);
      float dx = px - w.x, dy = py - w.y, d = sqrtf(dx * dx + dy * dy);
      if (d < 3) {
        w.act = PMD_IDLE;
        float ox = tgW[tbTo].tx - tgW[tbTo].x, oy = tgW[tbTo].ty - tgW[tbTo].y;
        if (tbFl == TB_STILL && (int32_t)(now - tbHold) >= 0 && ox * ox + oy * oy < 9) tbPass(m, now);  // (once they're open)
      } else {
        float step = 0.075f * dt;
        if (step > d) step = d;
        w.x += dx / d * step, w.y += dy / d * step;
        w.act = mon[i]->loaded ? tgWalkAct(*mon[i], dx, dy) : PMD_IDLE;
      }
      continue;
    }
    if (i == tbTo) {  // getting into space for it, then watching for it
      float dx = w.tx - w.x, dy = w.ty - w.y, d = sqrtf(dx * dx + dy * dy);
      if (d < 3) {
        w.x = w.tx, w.y = w.ty, w.act = PMD_IDLE;
      } else {
        float step = 0.06f * dt;
        if (step > d) step = d;
        w.x += dx / d * step, w.y += dy / d * step;
        w.act = mon[i]->loaded ? tgWalkAct(*mon[i], dx, dy) : PMD_IDLE;
      }
      continue;
    }
    if ((int32_t)(now - w.rest) < 0) continue;
    float dx = w.tx - w.x, dy = w.ty - w.y, d = sqrtf(dx * dx + dy * dy);
    if (d < 3) {
      w.act = PMD_IDLE;
      w.rest = now + 1500 + tgRand() % 3500;
      tgPick(i, m, false);
      continue;
    }
    float step = 0.04f * dt;
    if (step > d) step = d;
    float nx = w.x + dx / d * step, ny = w.y + dy / d * step;
    bool bump = false;  // about to walk into someone: stop, and go somewhere else after a moment
    for (int j = 0; j < m && !bump; j++) {
      if (j == i) continue;
      float ax = nx - tgW[j].x, ay = (ny - tgW[j].y) * 1.6f, bx = w.x - tgW[j].x, by = (w.y - tgW[j].y) * 1.6f;
      bump = ax * ax + ay * ay < 68 * 68 && ax * ax + ay * ay < bx * bx + by * by;
    }
    if (!bump && tbFl == TB_STILL && tbZ < 1) {  // and round the ball lying there
      float ax = nx - tbX, ay = (ny - tbY) * 1.6f, bx = w.x - tbX, by = (w.y - tbY) * 1.6f;
      bump = ax * ax + ay * ay < 40 * 40 && ax * ax + ay * ay < bx * bx + by * by;
    }
    if (bump) {
      w.act = PMD_IDLE;
      w.rest = now + 700 + tgRand() % 1200;
      tgPick(i, m, false);
      continue;
    }
    w.x = nx, w.y = ny;
    w.act = mon[i]->loaded ? tgWalkAct(*mon[i], dx, dy) : PMD_IDLE;
  }
  int tod = zone == Z_CAVE || zone == Z_MANSION ? 0 : v2HourTod();
  v2Cached(920 + zone * 4 + tod, scYardTop, zone * 4 + tod);
  const char *const *bm = zone == Z_BEACH ? SPR_TG_BALL : zone == Z_MANSION ? SPR_TG_BASKET : zone == Z_FIELD ? SPR_TG_VOLLEY : SPR_TG_SOCCER;
  int bn = zone == Z_BEACH ? 12 : 11, sr = bn * 2 - 6 - (int)tbZ / 10;
  v2PetShadow(SNAP4((int)tbX + 2), (int)tbY - 4, sr < 8 ? 8 : sr);  // the ball's shadow, smaller the higher it is
  int order[7];  // everyone and the ball (m), nearest last; the ball over everyone while it's up high
  for (int i = 0; i <= m; i++) order[i] = i;
  auto key = [&](int i) { return i == m ? (tbZ > 30 ? 1e9f : tbY) : tgW[i].y; };
  for (int i = 1; i <= m; i++)
    for (int k = i; k > 0 && key(order[k - 1]) > key(order[k]); k--) { int t = order[k]; order[k] = order[k - 1]; order[k - 1] = t; }
  for (int q = 0; q <= m; q++) {
    int i = order[q];
    if (i == m) {
      drawMap(bm, bn, SNAP4((int)tbX - bn * 2 + 2), SNAP4((int)tbY - bn * 4 - (int)tbZ + 2), 4, false);
      continue;
    }
    if (!mon[i]->loaded) continue;
    int x = (int)tgW[i].x, y = (int)tgW[i].y;
    uint8_t act = tgW[i].act;
    uint32_t t = now + i * 137;
    if (now - tbKick[i] < 450 && mon[i]->has(PMD_HOP)) act = PMD_HOP, t = now - tbKick[i];  // a little hop as it plays it
    v2PetShadow(SNAP4(x + 2), y - 4, 26);
    gPmdCeil = 72;
    drawPmdActM(*mon[i], act, x, y, t, true, false, 4);
    gPmdCeil = -1;
  }
  if (tbCheered) {  // their hearts, over everyone (under the sign): two each, popping in small, up, and out small
    bool any = false;
    for (int i = 0; i < m; i++) {
      if (!mon[i]->loaded) continue;
      const PmdAct &a = mon[i]->acts[PMD_IDLE];
      int head = (int)tgW[i].y - (a.base > a.top ? a.base - a.top : a.h) * 4;
      if (head < 72) head = 72;  // (a tall one stands lower, its head under the yard's ceiling)
      for (int k = 0; k < 2; k++) {
        int32_t u = (int32_t)(now - tbCheerT) - i * TB_CHEER_GAP - k * TB_HEART_GAP;
        if (u >= TB_HEART_MS) continue;
        any = true;
        if (u < 0) continue;
        int x = (int)tgW[i].x + (k ? 16 : -16) + (int)(5 * sinf(u / 170.0f + k * 2.5f));  // (swaying a little as it goes)
        yardHeart(x, head - 4 - (int)(u * 48 / TB_HEART_MS), u < 90 || u > TB_HEART_MS - 90);
      }
    }
    if (!any) tbCheerT = 0, tbCheered = false;
  }
  // the sign, and hung under it the Party Boost, its two lines taking turns. Here yours rests and recharges (Pet::tick),
  // so its first line says that, not the energy drain's -25% (Fedor 2026-12-17: "mention in that green bar that your
  // pokemon feels energized"); with its name, or without when that's wider than the board fits under the rim
  char b[48];
  int r = v2Sign(T(S_PLAYING_TOGETHER));
  setSize(2);
  if ((now / 3000) % 2) {
    snprintf(b, sizeof(b), T(S_YARD_ENERGIZED_FMT), pet.nick[0] ? pet.nick : dexName(pet.speciesId));
    if (textW(b, 2) > YARD_BOARD_TEXT_MAX) snprintf(b, sizeof(b), "%s", T(S_YARD_ENERGIZED));
  } else snprintf(b, sizeof(b), "%s %s %s +%d", T(S_STAT_ATK), T(S_STAT_DEF), T(S_STAT_SPE), PARTY_STAT_BONUS);
  int w = textW(b, 2) + 28, top = V2_BOARD_Y + 38;
  const uint16_t rope = C565(0x3a, 0x24, 0x14);
  int half = r - 3 - CX < w / 2 ? r - 3 - CX : w / 2;  // the ropes, inside the narrower of the two
  gRect(SNAP2(CX - half + 14), V2_BOARD_Y + 28, 2, 10, rope);
  gRect(SNAP2(CX + half - 16), V2_BOARD_Y + 28, 2, 10, rope);
  v2SignIn(b, top, C565(0x3c, 0x8a, 0x4c), C565(0x58, 0xb8, 0x68));  // (green: the boost's colour on the list it replaced)
  v2CloseX();
}
// who is under a touch in the yard: 0 yours, 1.. the friends as partyFriends() lists them, -1 nobody; the front one
// wins. box (if given): its box, x y w h
int yardAt(int16_t x, int16_t y, int *box) {
  int8_t who[BUDDY_MAX + 1];
  int n = partyFriends(who), m = n + 1 > 6 ? 6 : n + 1, best = -1;
  if (tgN != m) return -1;  // (not drawn yet)
  for (int i = 0; i < m; i++) {
    PmdMon &mon = i == 0 ? pmd : who[i - 1] < 0 ? visitPmd : buddyPmd[who[i - 1]];
    if (!mon.loaded) continue;
    const PmdAct &a = mon.acts[PMD_IDLE];
    int half = a.w * 2, tall = (a.base > a.top ? a.base - a.top : a.h) * 4;
    if (half > 64) half = 64;
    if (half < 32) half = 32;
    if (tall > 150) tall = 150;
    int fx = (int)tgW[i].x, fy = (int)tgW[i].y;
    if (abs(x - fx) >= half || y <= fy - tall || y >= fy + 8) continue;
    if (best < 0 || tgW[i].y > tgW[best].y) {
      best = i;
      if (box) box[0] = fx - half, box[1] = fy - tall, box[2] = 2 * half, box[3] = tall + 8;
    }
  }
  return best;
}
int yardAt(int16_t x, int16_t y) { return yardAt(x, y, nullptr); }

void renderParty() {
  int8_t who[BUDDY_MAX + 1];
  int n = partyFriends(who);
  if (!n) { partyOpen = false; return; }  // everyone left
  if (partyVisitor && !visitorHere()) {  // it left meanwhile
    partyVisitor = false;
    if (partyVisitorOnly) {
      partyOpen = partyVisitorOnly = false;
      return;
    }
  }
  if (partyVisitor) {  // the visitor's stats: a wild one of its level, and how long it stays
    uint8_t lvl = btlCapLevel(pet.level());
    BtlFighter f = btlMakeWild(visitDex, lvl, btlWildGene(8));
    char m[24];
    snprintf(m, sizeof(m), T(S_VISIT_MIN_FMT), (unsigned)(pet.visitMin ? pet.visitMin : 1));
    v2VisitorStats(lvl, f.maxHp, f.atk, f.def, f.spe);  // V2: as a buddy's stats page
    gfx->flush();
    return;
  }
  renderYard();
  gfx->flush();
}

void partyTap(int16_t x, int16_t y) {
  if (partyVisitor) {  // the visitor's stats: the close button goes back to the list (home, if tapped there)
    if (closeHit(x, y)) {
      sfxPlay(SFX_TAP);
      partyVisitor = false;
      if (partyVisitorOnly) partyOpen = partyVisitorOnly = false;
    }
    return;
  }
  if (closeHit(x, y)) {
    sfxPlay(SFX_TAP);
    partyOpen = false;
    return;
  }
  int r = yardAt(x, y) - 1;
  if (r >= 0) {  // a friend: its stats first (a buddy's, then a swipe to Battle/Trade/Play); yours: nothing
    int8_t who[BUDDY_MAX + 1];
    partyFriends(who);
    sfxPlay(SFX_TAP);
    if (who[r] < 0) {
      partyVisitor = true;
      return;
    }
    partyOpen = false;
    if (bsState == BS_IDLE) buddySelect(who[r]);
    buddyPage = 0;
    buddyFromParty = true;
    buddyMenuOpen = true;
  }
}

// both have something to trade: a Pokemon other than the one each is raising
bool buddyTradeOk() {
  bool raisedOk = (bPeers[bCur].feat & BUDDY_FEAT_RAISED) && pet.raisedTradeableCount() > 0;  // (2.3.3)
  return (pet.tradeableCount() > 0 || raisedOk) && buddyTradeable(bPeers[bCur]) > 0;
}

void buddyMenuTap(int16_t x, int16_t y) {
  if (int a = pageArrowAt(x, y, buddyPage, 2, V2_PAGE_ARROW_Y)) {  // V2: the side buttons turn its pages, as a swipe would
    sfxPlay(SFX_TAP);
    onSwipe(a < 0 ? 1 : -1);
    return;
  }
  if (closeHit(x, y)) {
    sfxPlay(SFX_TAP);
    buddyMenuClose();
    return;
  }
  int row = (y - BUDDY_ROW_Y) / BUDDY_ROW_STEP;
  if (buddyPage == 0 || abs(x - CX) > 130 || y < BUDDY_ROW_Y || row >= BUDDY_ROWS) return;  // its stats: nothing to tap
  if (row == 1 && !buddyTradeOk()) {  // greyed out: the menu stays
    sfxPlay(SFX_DENY);
    Serial.println("buddy: nothing to trade");
    return;
  }
  buddyMenuOpen = false;
  sfxPlay(SFX_TAP);
  if (row == 0) buddyInvite(BK_BATTLE);
  else if (row == 1) buddyInvite(BK_TRADE);
  else if (row == 2) openPlayMenu();
}

// ---------- "Play together": games only buddies can play ----------
// App tiles in a row, as on the Games menu: each a window onto its game, painted when the menu opens
static const StrId PLAY_GAMES[] = { S_VOLLEY, S_SHOWDOWN, S_GAME_SURF };
static const uint8_t PLAY_KINDS[] = { BK_VOLLEY, BK_SHOWDOWN, BK_SURF };
#define PLAY_GAME_COUNT (int)(sizeof(PLAY_GAMES) / sizeof(PLAY_GAMES[0]))
#define PLAY_TILE_Y 222
static const int16_t PLAY_X[PLAY_GAME_COUNT] = { 97, 233, 369 };  // a little wider than the Games grid: their names are long

// each game's window: Volley's court (the game's, deep green), Who's That? Showdown's burst, PikaSurf
// with the buddy alongside
void playGlimpsesPaint() {
  v2PaintPlayLabels();  // V2: the three cartridges' labels
  return;
}

void openPlayMenu() {
  playGlimpsesPaint();
  playMenuOpen = true;
}

int playGameAt(int16_t x, int16_t y) {
  return v2CartAt(x, y, V2_PLAY_XY, PLAY_GAME_COUNT);  // V2: a cartridge on the TV
}

void renderPlayMenu() {
  if (!bPeers[bCur].on) { playMenuOpen = false; return; }
  v2PlayTv();  // V2: the old TV with three cartridges
  gfx->flush();
  return;
}

void playMenuTap(int16_t x, int16_t y) {
  int i = playGameAt(x, y);
  if (i >= 0) {
    sfxPlay(SFX_TAP);
    playMenuOpen = false;
    buddyInvite(PLAY_KINDS[i]);
    return;
  }
  if (closeHit(x, y)) {  // back to the buddy menu
    sfxPlay(SFX_TAP);
    playMenuOpen = false;
    buddyMenuOpen = true;
  }
}

// ---------- Who's That? Showdown: the quiz against a buddy ----------
// Both boards draw the same rounds from the session (sdRoundOf). The host (the inviter) starts each
// round and referees it: each answer carries how long it took on its own screen, so the network
// delay doesn't decide who was first. Messages are resent until the next step shows they arrived.
#define SD_READY_MS 1800UL   // "get ready" before the first round
#define SD_ROUND_MS 10000UL  // nobody answers in time: nobody gets it
#define SD_GRACE_MS 700UL    // after a right answer, how long to wait for a faster one still on its way
#define SD_REVEAL_MS 2600UL

uint8_t sdMine() { return sdHost ? sdHostScore : sdGuestScore; }
uint8_t sdTheirs() { return sdHost ? sdGuestScore : sdHostScore; }

void sdSend(BuddyType type, uint8_t move, uint16_t ms) {
  BuddyMsg m = buddyMsg(type);
  m.kind = BK_SHOWDOWN;
  m.turn = sdRound;
  m.move = move;
  m.hp = type == BM_ANSWER ? ms : sdHostScore;  // the host's score travels with every round and result
  m.atk = sdGuestScore;
  buddyNetSend(m);
}

void sdStart(bool host) {
  sdOpen = true;
  sdHost = host;
  sdRewarded = false;
  sdRound = 0;
  sdHostScore = sdGuestScore = 0;
  sdPhase = SD_READY;
  sdT = millis();
  sdSendT = 0;
  buddyReadyStart(CARD_SHOWDOWN);
  Serial.printf("buddy: showdown vs #%d (%s)\n", bPeers[bCur].dex, host ? "host" : "guest");
}

void sdBeginRound(uint8_t r) {
  sdRound = r;
  sdRoundOf(bsId, r, &sdAnswer, sdOpts);
  quizPmd.load(sdAnswer, false);
  sdPhase = SD_ASK;
  sdMyPick = sdTheirPick = -1;
  sdTheirIn = false;
  sdFirstRightT = sdSendT = 0;
  sdAskT = millis();  // after loading the sprite: the clock starts when the silhouette shows
  sdT = sdAskT;
}

void sdFinishRound(uint8_t who) {
  sdWho = who;
  if (who == SD_HOST) sdHostScore++;
  else if (who == SD_GUEST) sdGuestScore++;
  sdPhase = SD_REVEAL;
  sdT = millis();
  sdSendT = 0;
  bool mine = (who == SD_HOST) == sdHost && who != SD_NOBODY;
  sfxPlay(mine ? SFX_HEART : who == SD_NOBODY ? SFX_TAP : SFX_DENY);
  int at = sdOpts[0] == sdAnswer ? 0 : sdOpts[1] == sdAnswer ? 1 : 2;
  Serial.printf("buddy: showdown round %u: %s (%u-%u) answer@%d mine=%d/%ums theirs=%d/%ums\n", sdRound + 1,
                mine ? "mine" : who == SD_NOBODY ? "nobody" : "theirs", sdMine(), sdTheirs(), at, sdMyPick, sdMyMs,
                sdTheirIn ? sdTheirPick : -9, sdTheirMs);
}

void sdReward() {
  if (sdRewarded) return;
  sdRewarded = true;
  pet.showdownResult(sdMine(), sdTheirs());
  sfxPlay(sdMine() > sdTheirs() ? SFX_MEDAL : SFX_LEVEL);
  Serial.printf("buddy: showdown over %u-%u\n", sdMine(), sdTheirs());
}

void sdClose() {
  sdOpen = false;
  quizPmd.unload();
  buddyEndSession();
}

void sdQuit() {  // swiped away: the buddy is told
  buddyNetSend(buddyMsg(BM_LEAVE));
  sdClose();
}

void sdHandle(const BuddyMsg &m) {
  if (!sdOpen) return;
  if (!sdHost && m.type == BM_ROUND) {
    if ((sdPhase == SD_READY && m.turn == 0) || m.turn > sdRound || (sdPhase == SD_READY && m.turn > 0)) {
      sdHostScore = m.hp;  // the host's count wins, even if a result went missing
      sdGuestScore = m.atk;
      sdBeginRound(m.turn);
    }
  } else if (!sdHost && m.type == BM_RESULT) {
    if (m.turn == sdRound && sdPhase == SD_ASK) {
      sdFinishRound(m.move);
      sdHostScore = m.hp;
      sdGuestScore = m.atk;
    }
  } else if (sdHost && m.type == BM_ANSWER) {
    if (m.turn == sdRound && sdPhase == SD_ASK && !sdTheirIn) {
      sdTheirIn = true;
      sdTheirPick = m.move < 3 ? m.move : -1;
      sdTheirMs = m.hp;
    }
  }
}

void sdTick(uint32_t now) {
  if (!sdOpen) return;
  uint32_t t = now - sdT;
  bool resend = now - sdSendT >= BUDDY_RESEND_MS;
  switch (sdPhase) {
    case SD_READY:
      if (!buddyGameReady()) {  // until both have pressed Ready, GO!
        sdT = now;
        break;
      }
      if (sdHost && t > SD_READY_MS) sdBeginRound(0);
      break;
    case SD_ASK:
      if (!sdHost) {  // the guest's answer goes out until the result comes back
        if (sdMyPick >= 0 && resend) {
          sdSendT = now;
          sdSend(BM_ANSWER, sdMyPick, sdMyMs);
        }
        break;
      }
      if (resend) {
        sdSendT = now;
        sdSend(BM_ROUND, 0, 0);
      }
      {
        bool myRight = sdMyPick >= 0 && sdOpts[sdMyPick] == sdAnswer;
        bool theirRight = sdTheirIn && sdTheirPick >= 0 && sdOpts[sdTheirPick] == sdAnswer;
        bool decide = (sdMyPick >= 0 && sdTheirIn) || now - sdAskT > SD_ROUND_MS;
        if (!decide && (myRight || theirRight)) {
          if (!sdFirstRightT) sdFirstRightT = now;
          decide = now - sdFirstRightT > SD_GRACE_MS;
        }
        if (decide) sdFinishRound(sdWinner(myRight, sdMyMs, theirRight, sdTheirMs));
      }
      break;
    case SD_REVEAL:
      if (sdHost && resend) {
        sdSendT = now;
        sdSend(BM_RESULT, sdWho, 0);
      }
      if (t > SD_REVEAL_MS) {
        if (sdRound + 1 >= SD_ROUNDS) {
          sdPhase = SD_DONE;
          sdT = now;
          sdReward();
        } else if (sdHost) {
          sdBeginRound(sdRound + 1);
        }
      }
      break;
    case SD_DONE:
      if (sdHost && t < 2500 && resend) {  // the last result, in case it went missing
        sdSendT = now;
        sdSend(BM_RESULT, sdWho, 0);
      }
      break;
  }
}

#define SD_OPT_Y 268
#define SD_OPT_H 44
#define SD_OPT_GAP 6

void sdTap(int16_t x, int16_t y) {
  if (sdPhase == SD_DONE) {
    if (millis() - sdT > 1200) sdClose();
    return;
  }
  if (sdPhase != SD_ASK || sdMyPick >= 0 || y < SD_OPT_Y) return;
  int i = (y - SD_OPT_Y) / (SD_OPT_H + SD_OPT_GAP);
  if (i > 2) return;
  uint32_t ms = millis() - sdAskT;
  sdMyPick = i;
  sdMyMs = ms > 65535 ? 65535 : ms;
  sdSendT = 0;  // the guest's answer goes out right away
  if (sdOpts[i] != sdAnswer) sfxPlay(SFX_DENY);  // a wrong tap: out for this round
}

void renderShowdown() {
  if (!sdOpen) return;
  introPaused();  // finishes the card's exit
  v2BurstScene(true);  // V2: the burst in pinks
  gfx->setTextColor(UI_WHITE);
  char b[48];
  // the score: you on the left, the buddy on the right
  setSize(2);
  if (sdPhase == SD_DONE) {  // V2: the news on a ribbon, the two face to face, the score in a panel
    if (sdMine() > sdTheirs()) strlcpy(b, T(S_SD_WIN), sizeof(b));
    else if (sdMine() < sdTheirs()) snprintf(b, sizeof(b), T(S_SD_LOSE_FMT), buddyName());
    else strlcpy(b, T(S_SD_DRAW), sizeof(b));
    v2BuddyResult(b, sdMine(), sdTheirs(), buddyPmd[bCur], false);
    gfx->flush();
    return;
  }
  v2ScorePanel(sdMine(), sdTheirs(), 30);  // V2: the score in a panel
  if (sdPhase == SD_DONE) {
    gfx->setTextColor(UI_INK);  // on the burst's light middle
    snprintf(b, sizeof(b), "%u : %u", sdMine(), sdTheirs());
    setSize(6);
    setCur(centerX(b, 6), 150);
    printT(b);
    setSize(2);
    if (sdMine() > sdTheirs()) strlcpy(b, T(S_SD_WIN), sizeof(b));
    else if (sdMine() < sdTheirs()) snprintf(b, sizeof(b), T(S_SD_LOSE_FMT), buddyName());
    else strlcpy(b, T(S_SD_DRAW), sizeof(b));
    setCur(centerX(b, 2), 250);
    printT(b);
    gfx->flush();
    return;
  }
  if (sdPhase == SD_READY) {
    gfx->setTextColor(UI_INK);
    const char *w = buddyGameReady() ? T(S_SD_READY) : T(S_BUDDY_WAITING);  // waiting for their Ready, GO!
    v2SmallPanel(w, 214);  // V2: in a small panel
    drawIntroCard();
    gfx->flush();
    return;
  }
  bool reveal = sdPhase == SD_REVEAL;
  if (reveal) {
    bool mine = sdWho != SD_NOBODY && (sdWho == SD_HOST) == sdHost;
    if (mine) strlcpy(b, T(S_SD_YOU_GOT), sizeof(b));
    else if (sdWho == SD_NOBODY) strlcpy(b, T(S_SD_NOBODY), sizeof(b));
    else snprintf(b, sizeof(b), T(S_SD_THEY_GOT_FMT), buddyName());
  } else {
    snprintf(b, sizeof(b), "%u/%u", sdRound + 1, SD_ROUNDS);
  }
  if (!reveal) {  // V2: the round with its countdown beside it (nobody answering in time: nobody gets it)
    uint32_t e = millis() - sdAskT;
    v2RoundClock(b, 76, e >= SD_ROUND_MS ? 0 : (int)((SD_ROUND_MS - e + 999) / 1000));
  } else {
    v2SmallPanel(b, 76);  // V2: who got it in a small panel
  }
  gPmdForceScale = pmdFitScale(quizPmd, PMD_IDLE, 300, 166);
  gPmdCeil = 104;  // (at 8 a tall one covered the round and the clock: it stands lower, its feet behind the answers)
  drawPmdActM(quizPmd, PMD_IDLE, CX, 262, reveal ? millis() : 0, true, !reveal, 8);
  gPmdCeil = -1;
  gPmdForceScale = 0;
  bool locked = sdMyPick >= 0 && !reveal;
  for (int i = 0; i < 3; i++) {
    int y = SD_OPT_Y + i * (SD_OPT_H + SD_OPT_GAP);
    int inset = QUIZ_OPT_INSET(i);  // (V1: the bottom one, narrower: the circle closes in)
    uint16_t bg = UI_WHITE;
    if (reveal && sdOpts[i] == sdAnswer) bg = UI_BAR_OK;
    else if (i == sdMyPick && sdOpts[i] != sdAnswer) bg = UI_BAR_BAD;
    else if (locked) bg = UI_TRACK;  // answered: out until the round ends
    v2QuizOption(83 + inset, y, 300 - 2 * inset, SD_OPT_H, dexName(sdOpts[i]), bg == UI_TRACK ? C565(0x8e, 0x8c, 0x96) : bg);  // V2
  }
  drawIntroCard();
  gfx->flush();
}

// ---------- Volley Ball: the ball goes from one screen to the other ----------
// The ball lives on one board at a time and is simulated there (volley.h). Over the net it is
// handed to the buddy (BM_VBALL); a miss is a point for them (BM_VMISS), and the one who missed
// serves next. Both are resent until acknowledged, and any newer message counts as one too.
#define VB_READY_MS 1800UL
#define VB_SERVE_MS 1300UL  // the ball sits on your Pokemon for a moment, then off it goes
#define VB_POINT_MS 1800UL

void vbSend(BuddyType type, bool ack, uint8_t seq) {
  BuddyMsg m = buddyMsg(type);
  m.kind = BK_VOLLEY;
  m.ack = ack;
  m.turn = seq;
  if (type == BM_VBALL) {
    m.hp = (uint16_t)vbOut.x;
    m.dex = (int16_t)vbOut.vx;
    m.spe = (uint16_t)fabsf(vbOut.vy);
    float c = vbOut.ax < -2000 ? -2000 : vbOut.ax > 2000 ? 2000 : vbOut.ax;
    m.atk = (uint16_t)(c + 2000);  // the curve, offset to fit unsigned
  } else {
    m.atk = vbMine;  // the score as the sender sees it
    m.def = vbTheirs;
  }
  buddyNetSend(m);
}

void vbStart(bool host) {
  vbOpen = true;
  vbHost = host;
  vbRewarded = false;
  vbMine = vbTheirs = 0;
  vbSpeed0 = VB_SPEED0;
  vbSeqOut = 0;
  vbSeqIn = 0xFF;
  vbOutPending = vbMissPending = false;
  vbPadX = CX;
  vbPadVX = 0;
  vbPhase = VB_READY;
  vbT = millis();
  tiltZero();
  buddyReadyStart(CARD_VOLLEY);
  Serial.printf("buddy: volley vs #%d (%s)\n", bPeers[bCur].dex, host ? "host" : "guest");
}

void vbClose() {
  vbOpen = false;
  buddyEndSession();
}

void vbQuit() {
  buddyNetSend(buddyMsg(BM_LEAVE));
  vbClose();
}

void vbTap() {
  if (vbPhase == VB_DONE && millis() - vbT > 1200) vbClose();
}

bool vbOver() { return vbMine >= VB_WIN || vbTheirs >= VB_WIN; }

void vbReward() {
  if (vbRewarded) return;
  vbRewarded = true;
  pet.showdownResult(vbMine, vbTheirs);  // the same reward as any game with a buddy
  sfxPlay(vbMine > vbTheirs ? SFX_MEDAL : SFX_LEVEL);
  Serial.printf("buddy: volley over %u-%u\n", vbMine, vbTheirs);
}

// a point: who got it, then the next serve (the one who missed) or the end
void vbPoint(bool mine) {
  vbMineLast = mine;
  vbPhase = VB_POINTED;
  vbT = millis();
  sfxPlay(mine ? SFX_HEART : SFX_DENY);
  Serial.printf("buddy: volley point %s (%u-%u)\n", mine ? "mine" : "theirs", vbMine, vbTheirs);
}

void vbHandle(const BuddyMsg &m) {
  if (!vbOpen) return;
  bReadyTheirs = true;  // the ball on its way: they're playing
  if (m.ack) {  // the buddy got it
    if (m.turn == vbSeqOut) vbOutPending = vbMissPending = false;
    return;
  }
  bool fresh = m.turn != vbSeqIn;
  vbSend((BuddyType)m.type, true, m.turn);  // acknowledged, even a repeat (our ack may have been lost)
  if (!fresh) return;
  vbSeqIn = m.turn;
  vbOutPending = vbMissPending = false;  // anything new from them means ours arrived
  if (m.type == BM_VBALL) {
    vbBall = vbArrive(m.hp, m.dex, m.spe, (float)m.atk - 2000);
    vbPhase = VB_PLAY;
    vbStepT = millis();
  } else {  // they missed: a point for us, and they serve
    vbMine = m.def;
    vbTheirs = m.atk;
    vbPoint(true);
  }
}

void vbTick(uint32_t now) {
  if (!vbOpen) return;
  // the paddle: your finger where it touches, or the tilt (arrow keys on a computer)
  float dt = (now - vbStepT) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  float padFrom = vbPadX;
  if (vbBot) {  // a player who moves at most this fast: it misses once the ball is quick
    static float to = CX;  // aims like a person: a fresh look every 0.3 s, a tilting hand's speed
    static uint32_t lookT = 0;
    if (now - lookT > 300) {
      lookT = now;
      to = vbPhase == VB_PLAY && vbBall.vy > 0 ? vbBall.x : CX;
    }
    float step = 250.0f * dt;
    vbPadX += to > vbPadX + step ? step : to < vbPadX - step ? -step : to - vbPadX;
  } else if (wasPressed) {
    float k = dt * 14 > 1 ? 1 : dt * 14;
    vbPadX += (tXl - vbPadX) * k;
  } else {  // a gentle tilt settles it under where the ball's coming down (tiltsnap.h, volley.h vbSnapX())
    float tilt = playerTilt();
    vbPadX += tilt * VB_PAD_V * dt;
    if (tiltBySensor && vbPhase == VB_PLAY) vbPadX = tiltSnap(vbPadX, vbSnapX(vbBall), tilt, dt, VB_PAD_V);
  }
  if (vbPadX < VB_LEFT) vbPadX = VB_LEFT;
  if (vbPadX > VB_RIGHT) vbPadX = VB_RIGHT;
  if (dt > 0) {
    float k = dt * 12 > 1 ? 1 : dt * 12;  // smoothed over ~80 ms, so a still frame doesn't flicker it
    vbPadVX += ((vbPadX - padFrom) / dt - vbPadVX) * k;
  }

  if ((vbOutPending || vbMissPending) && now - vbSendT >= 300) {
    vbSendT = now;
    vbSend(vbOutPending ? BM_VBALL : BM_VMISS, false, vbSeqOut);
  }
  uint32_t t = now - vbT;
  switch (vbPhase) {
    case VB_READY:
      if (!buddyGameReady()) {  // until both have pressed Ready, GO!
        vbT = now;
        break;
      }
      if (t > VB_READY_MS) {
        vbPhase = vbHost ? VB_SERVE : VB_AWAY;  // the inviter serves first
        vbT = now;
      }
      break;
    case VB_SERVE:
      if (t > VB_SERVE_MS) {
        vbBall = vbServe(vbPadX, vbSpeed0, playerTilt());
        vbPhase = VB_PLAY;
        sfxPlay(SFX_PLAY);
      }
      break;
    case VB_PLAY: {
      // small steps, so a fast ball can't jump past the paddle
      for (float left = dt; left > 0 && vbPhase == VB_PLAY; left -= 0.008f) {
        VbEvent ev = vbStep(vbBall, left < 0.008f ? left : 0.008f, vbPadX);
        if (ev == VB_HIT) {
          sfxPlay(SFX_PLAY);
        } else if (ev == VB_OVER_NET) {
          vbOut = vbBall;
          vbSeqOut++;
          vbOutPending = true;
          vbMissPending = false;
          vbSendT = 0;
          vbPhase = VB_AWAY;
        } else if (ev == VB_MISSED) {
          vbTheirs++;
          vbSpeed0 = vbNextServeSpeed(vbSpeed(vbBall));
          vbSeqOut++;
          vbMissPending = true;
          vbOutPending = false;
          vbSendT = 0;
          vbPoint(false);
        }
      }
      break;
    }
    case VB_POINTED:
      if (t > VB_POINT_MS) {
        if (vbOver()) {
          vbPhase = VB_DONE;
          vbT = now;
          vbReward();
        } else {
          vbPhase = vbMineLast ? VB_AWAY : VB_SERVE;  // the one who missed serves
          vbT = now;
        }
      }
      break;
    case VB_AWAY:
      break;
    case VB_DONE:
      break;
  }
  vbStepT = now;
}

void renderVolley() {
  if (!vbOpen) return;
  introPaused();  // finishes the card's exit
  drawCourtScene();  // the net at its top: past it, the buddy's side
  char b[48];
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  if (vbPhase != VB_DONE) v2ScorePanel(vbMine, vbTheirs, 30);  // V2: the score in a panel over the net
  // your Pokemon is the paddle
  gPmdForceScale = 2;
  if (vbPhase != VB_DONE) v2PetShadow((int)vbPadX, VB_GROUND_Y, 26);  // V2: its soft shadow on the court (none at its end)
  uint8_t act = vbPadVX > 40 ? PMD_WALKR : vbPadVX < -40 ? PMD_WALKL : PMD_IDLE;
  if (!pmd.has(act)) act = PMD_IDLE;
  if (vbPhase != VB_DONE)  // V2: at its end the two stand face to face instead (v2BuddyResult())
  drawPmdAct(act, (int)vbPadX, VB_GROUND_Y, millis(), true, false, 2);
  gPmdForceScale = 0;
  // the home screen's Poke Ball: 18 px drawn x4 (a little over the 64 px it hits with), and x2 on the paddle
  // it spins slowly as it flies, the way it's heading: added up, so a bounce turns it back smoothly
  static float spin = 0;
  static uint32_t spinT = 0;
  uint32_t nowMs = millis();
  if (vbPhase == VB_PLAY) spin += (nowMs - spinT) * VB_SPIN_DEG_MS * (vbBall.vx < 0 ? -1 : 1);
  spinT = nowMs;
  if (vbPhase == VB_PLAY)
    drawMapTurned(SPR_HOME_BALL, HOME_ICON_N, 4, spin, vbBall.x, vbBall.y, HOME_ICON_N / 2.0f, HOME_ICON_N / 2.0f);
  if (vbPhase == VB_SERVE) drawMap(SPR_HOME_BALL, HOME_ICON_N, (int)vbPadX - 18, VB_PADDLE_Y - 36, 2, false);
  const char *line = nullptr;
  if (vbPhase == VB_READY) line = buddyGameReady() ? T(S_SD_READY) : T(S_BUDDY_WAITING);
  else if (vbPhase == VB_SERVE) line = T(S_VB_SERVE);
  else if (vbPhase == VB_POINTED) {
    if (vbMineLast) line = T(S_VB_POINT);
    else {
      snprintf(b, sizeof(b), T(S_VB_THEY_SCORE_FMT), buddyName());
      line = b;
    }
  }
  if (line) v2SmallPanel(line, 186);  // V2: in a small panel
  if (vbPhase == VB_DONE) {  // V2: as Showdown's end, over the dimmed court
    if (vbMine > vbTheirs) strlcpy(b, T(S_SD_WIN), sizeof(b));
    else snprintf(b, sizeof(b), T(S_SD_LOSE_FMT), buddyName());
    v2BuddyResult(b, vbMine, vbTheirs, buddyPmd[bCur], true);
    drawIntroCard();
    gfx->flush();
    return;
  }
  if (vbPhase == VB_DONE) {
    gFillRR(CX - 150, 130, 300, 150, 18, UI_BG_DAY);
    gfx->setTextColor(UI_INK);
    snprintf(b, sizeof(b), "%u : %u", vbMine, vbTheirs);
    setSize(6);  // (the pixel grid: whole Knomi pixels; it was 5)
    setCur(centerX(b, 6), 146);
    printT(b);
    setSize(2);
    if (vbMine > vbTheirs) strlcpy(b, T(S_SD_WIN), sizeof(b));
    else snprintf(b, sizeof(b), T(S_SD_LOSE_FMT), buddyName());
    setCur(centerX(b, 2), 228);
    printT(b);
  }
  drawIntroCard();
  gfx->flush();
}

void renderTrade() {
  // V2: on the dimmed bedroom
  bool raisedOk = bPeers[bCur].feat & BUDDY_FEAT_RAISED;
  if (trPhase == TR_PICK) v2TradePick(trPage, (pet.formCount() + 15) / 16, bPeers[bCur].reg, raisedOk);
  else if (trPhase == TR_DONE) v2TradeDone(trTheirs, trTheirsShiny);
  else v2TradeReview(trMine, trMineShiny, pet.starsOf(trMine, trMineShiny), trMineRaised ? pet.formLevel(trMine, trMineShiny) : 0,
                     trTheirs, trTheirsShiny, trTheirsStars, trTheirsRaised ? trTheirsLevel : 0, trTheirsBlocked, trPhase == TR_REVIEW);
  gfx->flush();
  return;
}

void tradeTap(int16_t x, int16_t y) {
  if (trPhase == TR_PICK) {
    if (int a = pageArrowAt(x, y, trPage, (pet.formCount() + 15) / 16, V2_PAGE_ARROW_Y)) {  // V2: the side buttons turn the page
      sfxPlay(SFX_TAP);
      onSwipe(a < 0 ? 1 : -1);
      return;
    }
    v2TradeTap(x, y);  // V2's squares are smaller: a tap in one lands in V1's
  }
  if (trPhase == TR_PICK) {
    if (y < 66 || closeHitAt(x, y, GAL_CLOSE_Y)) {  // the close button (or the header) = exit, as in the Pokedex
      sfxPlay(SFX_TAP);
      tradeClose(true);
      return;
    }
    if (x < GAL_X || y < GAL_Y) return;
    int c = (x - GAL_X) / GAL_CELL, r = (y - GAL_Y) / GAL_CELL;
    if (c > 3 || r > 3) return;
    bool shiny;
    int16_t dex = pet.formAt(trPage * 16 + r * 4 + c, shiny);
    if (!dex) return;
    bool raised = !pet.canTrade(dex, shiny) && (bPeers[bCur].feat & BUDDY_FEAT_RAISED) && pet.canTradeRaised(dex, shiny);
    if (!pet.canTrade(dex, shiny) && !raised) {  // the one you are raising stays (and a raised one, with an older buddy)
      sfxPlay(SFX_DENY);
      return;
    }
    sfxPlay(SFX_TAP);
    trMine = dex;
    trMineShiny = shiny;
    trMineRaised = raised;
    trT = millis();
    bsResendT = 0;
    trPhase = trTheirs ? TR_REVIEW : TR_WAIT;
    buddySendTrade(BM_OFFER, trMine, false);
  } else if (trPhase == TR_REVIEW) {
    if (y >= PICK_BTN_Y - 40 && y < PICK_BTN_Y - 40 + PICK_BTN_H && abs(x - CX) <= 110) {
      if (trTheirsBlocked) {  // 2.3.3: one of that form raised here already: it can't come in
        sfxPlay(SFX_DENY);
        return;
      }
      sfxPlay(SFX_TAP);
      trPhase = TR_WAITC;
      trT = millis();
      bsResendT = 0;
    } else if (closeHit(x, y)) {
      sfxPlay(SFX_TAP);
      tradeClose(true);
    }
  } else if (trPhase != TR_DONE && closeHit(x, y)) {  // waiting for the buddy: the X backs out
    sfxPlay(SFX_TAP);
    tradeClose(true);
  } else if (trPhase == TR_DONE && closeHit(x, y)) {  // V2: what came stays up till its X
    sfxPlay(SFX_TAP);
    tradeClose(false);
  }
}

// ---------- Battle: the zones ----------
#define ZONE_ICON_R 50
// a zone: the count and its name, its Pokedex as a 3 x 3 grid (as the Pokedex), Search, the page and X
// V2: the grid in a panel under the board, Search under it, the page in words above the X at 422. Search is a tall
// bar (Fedor, 2026-11-19: "too small to press on the knomi", even with a wider tap area; at 72 px "comically large.
// Lets go inbetween"): the squares are 78 px (84 before) to make room, and the bar 56 px tall (38 before)
#define ZONE_CELL 78
#define ZONE_GRID_X (CX - 3 * ZONE_CELL / 2)
#define ZONE_GRID_Y 72
#define ZONE_PAGE DEXG_PAGE
#define ZONE_BTN_X (ZONE_GRID_X - 9)  // V2: Search as wide as the grid's white panel, rims and all (Fedor)
#define ZONE_BTN_W (3 * ZONE_CELL + 18)
#define ZONE_BTN_Y (ZONE_GRID_Y + 3 * ZONE_CELL + 12)  // under the panel's rim
#define ZONE_BTN_H 56
#define ZONE_PAGE_Y 386
#define ZONE_CLOSE_Y V2_CLOSE_Y
static_assert(ZONE_BTN_Y - 2 == V2_SLIDE_ZONE_Y && DEXG_PAGE_Y - 2 == V2_SLIDE_DEX_Y, "slide_v2.h keeps these still");
static_assert(ZONE_BTN_Y + ZONE_BTN_H <= 376, "Search clears the page line (its top at 380)");
// ...and it answers wider than it's drawn: the whole band from the grid's panel down to the X, page line and all
// (nothing there is tapped), and out past the panel's sides. The X answers from 390 (closeHitAt)
#define ZONE_HIT_X0 64
#define ZONE_HIT_X1 402
#define ZONE_HIT_Y0 (ZONE_GRID_Y + 3 * ZONE_CELL + 6)
#define ZONE_HIT_Y1 390
static_assert(ZONE_HIT_Y0 >= ZONE_GRID_Y + 3 * ZONE_CELL && ZONE_HIT_Y1 <= ZONE_CLOSE_Y - (CLOSE_R + 8),
              "Search's tap area stays off the squares and the X");
static bool zoneSearchAt(int16_t x, int16_t y) {
  return y >= ZONE_HIT_Y0 && y < ZONE_HIT_Y1 && x >= ZONE_HIT_X0 && x < ZONE_HIT_X1;
}

// two rows of three: the five zones, then Wild Encounter (a wild Pokemon from anywhere, like the
// Knomi's button; the apps and the web have none), met at home: its window is your Pokemon's own
// scene, as on the main screen, and the battle is set there
#define ZONE_PICKS (ZONE_COUNT + 1)
#define ZONE_RANDOM ZONE_COUNT  // the last pick
// between the title (ends at 50) and the X (starts at 398): tiles, names and counts; the outer columns
// in a little, so the tiles' corners stay on the round screen
static const int16_t ZONE_XY[ZONE_PICKS][2] = { { 108, 128 }, { 233, 128 }, { 358, 128 }, { 108, 286 }, { 233, 286 }, { 358, 286 } };
static const StrId ZONE_NAME[ZONE_COUNT] = { S_ZONE_FOREST, S_ZONE_BEACH, S_ZONE_CAVE, S_ZONE_MANSION, S_ZONE_FIELD };
static const uint16_t ZONE_COLOR[ZONE_COUNT] = { C565(0x3a, 0x8a, 0x4f), C565(0x2f, 0x7f, 0xb5), C565(0x6b, 0x5a, 0x8a), C565(0x7a, 0x3f, 0x8f), C565(0xc9, 0x8a, 0x1e) };

void openZones() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) { sfxPlay(SFX_DENY); return; }
  if (!zoneArt) {
    zoneArt = (uint16_t *)ps_malloc(ZONE_PICKS * ZONE_ART * ZONE_ART * sizeof(uint16_t));
    if (zoneArt) {
      for (uint8_t z = 0; z < ZONE_COUNT; z++) zoneArtDraw(zoneArt + z * ZONE_ART * ZONE_ART, z);
    }
  }
  if (zoneArt) zoneHomeDraw(zoneArt + ZONE_RANDOM * ZONE_ART * ZONE_ART);  // each time: day or night, its Pokemon
  zoneScreen = ZS_PICK;
  v2IslePage = 0;  // V2: the island's page first (Knomi Tower is the second)
}

// the entry opened from a zone's grid, like the Pokedex's (0 = the grid)
void zoneDetailClose() {
  if (!zoneDetail) return;
  zoneDetail = 0;
  galleryUnload();
}

void zoneBack() {
  if (zoneScreen == ZS_TOWER) { towerBack(); return; }  // V2: Knomi Tower goes back a step
  sfxPlay(SFX_TAP);
  if (zoneDetail) {
    zoneDetailClose();
  } else if (zoneScreen == ZS_ZONE) {
    zoneScreen = ZS_PICK;
  } else {
    zoneScreen = ZS_NONE;  // back home, where its icon is
  }
}

void zoneTurnPage(int dir) {
  if (zoneScreen == ZS_PICK) {  // V2: Travel's two pages, the island and Knomi Tower's islet
    if ((dir > 0) != (v2IslePage != 0)) sfxPlay(SFX_TAP);
    v2IslePage = dir > 0 ? 1 : 0;
    return;
  }
  if (zoneScreen == ZS_ZONE && zoneDetail) {  // V2: an entry's swipe steps through the zone, as its side buttons do
    v2DexEntryStep(dir);
    return;
  }
  if (zoneScreen != ZS_ZONE || zoneDetail) return;
  int pages = (zoneSize(zoneCur) + ZONE_PAGE - 1) / ZONE_PAGE;
  int np = (int)zonePage + dir;
  if (np >= 0 && np < pages) zonePage = np;
}

// the battle background is scaled up only once: copying it every frame is cheap
void zoneBgLoad(uint8_t z) {
  if (!zoneArt) return;
  zoneBg = (uint16_t *)ps_malloc(466 * BTL_BAND_Y * sizeof(uint16_t));
  if (!zoneBg) return;
  const uint16_t *art = zoneArt + z * ZONE_ART * ZONE_ART;
  for (int y = 0; y < BTL_BAND_Y; y++) {
    const uint16_t *row = art + (y * ZONE_ART / BTL_BAND_Y) * ZONE_ART;
    uint16_t *out = zoneBg + y * 466;
    for (int x = 0; x < 466; x++) out[x] = row[x * ZONE_ART / 466];
  }
}

void zoneSearch() {
  sfxPlay(SFX_TAP);
  zoneScreen = ZS_NONE;
  bZone = zoneCur;
  zoneBgLoad(zoneCur);
  startBattleWith(0);
  if (!battleOpen) zoneBattleEnded();  // without a sprite there is no battle: back to the zone
}

void zoneBattleEnded() {
  if (zoneBg) { free(zoneBg); zoneBg = nullptr; }
  zoneCur = bZone;
  bZone = -1;
  zoneScreen = ZS_ZONE;  // keep searching, now with the catch on the list
}

void zoneTap(int16_t x, int16_t y) {
  if (zoneScreen == ZS_TOWER) { towerTap(x, y); return; }  // V2: Knomi Tower
  if (zoneDetail) {
    if (v2DexEntryArrowTap(x, y)) return;  // V2: the next entry or the last
    if (dexArtPet(x, y)) return;  // its sprite: a pat
    zoneDetailClose();            // anywhere else: back to the zone
    return;
  }
  if (zoneScreen == ZS_ZONE ? closeHitAt(x, y, ZONE_CLOSE_Y) : closeHit(x, y)) {  // the picker closes; a zone goes back to the picker
    zoneBack();
    return;
  }
  if (zoneScreen == ZS_PICK) {
    if (v2TravelTap(x, y)) return;  // V2: the page arrows, and Knomi Tower on the second page
    int z = zonePickAt(x, y);
    if (z < 0) return;
    sfxPlay(SFX_TAP);
    if (z == ZONE_RANDOM) {
      zoneScreen = ZS_NONE;
      bFromIsland = true;  // V2: its end comes back to the island
      startBattle();
      if (!battleOpen) bFromIsland = false, zoneScreen = ZS_PICK;  // without a sprite there is no battle
      return;
    }
    zoneCur = z;
    zonePage = 0;
    zoneScreen = ZS_ZONE;
    return;
  }
  if (zoneSearchAt(x, y)) {
    zoneSearch();
    return;
  }
  int zpages = (zoneSize(zoneCur) + ZONE_PAGE - 1) / ZONE_PAGE;
  if (int d = pageArrowAt(x, y, zonePage, zpages, PAGE_ARROW_Y)) {  // a page on or back
    sfxPlay(SFX_TAP);
    zoneTurnPage(d);
    return;
  }
  int i = dexGridAt(x, y, ZONE_GRID_X, ZONE_GRID_Y, ZONE_CELL);
  if (i < 0) return;
  int16_t dex = zoneMember(zoneCur, zonePage * ZONE_PAGE + i);
  if (!dex) return;
  sfxPlay(SFX_TAP);
  zoneDetail = dex;
  dexDetailLoad(dex);
}

void zoneDrawIcon(uint8_t z) {
  uint16_t plain = z == ZONE_RANDOM ? C565(0xd8, 0x2a, 0x2a) : ZONE_COLOR[z];
  drawTile(zoneArt ? zoneArt + z * ZONE_ART * ZONE_ART : nullptr, ZONE_XY[z][0], ZONE_XY[z][1], ZONE_ICON_R, plain);
}

// Wild Encounter's window: home's scene (drawn on the canvas, not shown), a 400 x 400 view of it
// at a quarter size
void zoneHomeDraw(uint16_t *art) {
  drawScene(homeBiome(), millis(), sceneHour() < 6 || sceneHour() >= 20);
  grabArt(art, ZONE_ART, CX - 2 * ZONE_ART, 240 - 2 * ZONE_ART, 4);
}

// the pick under a tap (its window or its name): a zone, ZONE_RANDOM, or -1
int zonePickAt(int16_t x, int16_t y) {
  return v2IsleAt(x, y);  // V2: a wedge of the round island, or the Wild patch in the middle
}

void renderZones() {
  if (pet.sleeping || pet.ceremony || pet.isEgg()) { zoneDetailClose(); zoneScreen = ZS_NONE; return; }  // left alone it stays open
  if (zoneDetail) {
    renderDexDetail(zoneDetail);
    return;
  }
  char b[32];
  if (fsMock) {  // V2: a Reel Fishing mockup (fishing_v2.h)
    fishMockRender();
    gfx->flush();
    return;
  }
  if (zoneScreen == ZS_TOWER) {  // V2: Knomi Tower (tower_v2.h)
    towerRender();
    gfx->flush();
    return;
  }
  if (zoneScreen == ZS_PICK) {  // V2: the round island
    v2Travel();
    gfx->flush();
    return;
  }
  v2ZoneBack(zoneCur);  // a zone: its scene dimmed behind its grid
  gfx->setTextColor(UI_INK);
  setSize(4);  // (the pixel grid: whole Knomi pixels; it was 3)
  if (zoneScreen == ZS_PICK) {
    setCur(centerX(T(S_TRAVEL), 4), 22);  // the map icon's screen: where to travel to
    printT(T(S_TRAVEL));
    setSize(2);
    for (uint8_t z = 0; z < ZONE_PICKS; z++) {
      zoneDrawIcon(z);
      int cx = ZONE_XY[z][0], y = ZONE_XY[z][1] + ZONE_ICON_R + TILE_FRAME + 6;
      if (z == ZONE_RANDOM) {  // its name on up to two lines, where the zones have their count
        gfx->setTextColor(UI_INK);
        const char *p = T(S_RANDOM_BATTLE);
        char line[24];
        for (int i = 0; *p && i < 2; i++, y += 18) {
          int skip, n = gCjkFont ? (int)strlen(p) : wrapNext(p, 12, skip);  // CJK: one line (bytes are not letters)
          if (gCjkFont) skip = n;
          snprintf(line, sizeof(line), "%.*s", n, p);
          setCur(cx - textW(line, 2) / 2, y);
          printT(line);
          p += skip;
        }
        continue;
      }
      int got = pet.zoneCaught(z), all = zoneSize(z);
      gfx->setTextColor(UI_INK);
      setCur(cx - textW(T(ZONE_NAME[z]), 2) / 2, y);
      printT(T(ZONE_NAME[z]));
      snprintf(b, sizeof(b), "%d/%d", got, all);
      gfx->setTextColor(got == all ? UI_BAR_WARN : got ? ZONE_COLOR[z] : C565(0x6b, 0x6a, 0x60));
      setCur(cx - textW(b, 2) / 2, y + 18);
      printT(b);
    }
    drawCloseButton();
    gfx->flush();
    return;
  }

  int16_t dex[DEXG_PAGE];
  for (int i = 0; i < DEXG_PAGE; i++) dex[i] = zoneMember(zoneCur, zonePage * ZONE_PAGE + i);
  dexGridSync(dex);
  snprintf(b, sizeof(b), "%d/%d", pet.zoneCaught(zoneCur), zoneSize(zoneCur));
  char zb[32];
  v2GridHead(v2Caps(T(ZONE_NAME[zoneCur]), zb, sizeof(zb)), b, ZONE_GRID_X, ZONE_GRID_Y, ZONE_CELL, 3);  // V2: the board, a white panel
  for (int i = 0; i < DEXG_PAGE && dex[i]; i++) {
    int x = ZONE_GRID_X + (i % DEXG_COLS) * ZONE_CELL, y = ZONE_GRID_Y + (i / DEXG_COLS) * ZONE_CELL;
    drawDexCell(dex[i], i, x, y, ZONE_CELL);
    if (dex[i] == ZONE_LEGEND[zoneCur]) {  // star: the legendary waits here
      gfx->setTextColor(UI_BAR_WARN);
      setSize(2);
      setCur(x + ZONE_CELL - 16, y + 2);
      printT("*");
    }
  }
  v2LabelButton(ZONE_BTN_X + 3, ZONE_BTN_Y + 3, ZONE_BTN_X + ZONE_BTN_W - 3, ZONE_BTN_Y + ZONE_BTN_H - 3,
                v2Caps(T(S_ZONE_SEARCH), zb, sizeof(zb)), ZONE_COLOR[zoneCur]);  // V2: SEARCH as a V2 button; the page as dots
  int zpages = (zoneSize(zoneCur) + ZONE_PAGE - 1) / ZONE_PAGE;
  v2PageOf(zpages, zonePage, ZONE_PAGE_Y);
  drawPageArrows(zonePage, zpages, PAGE_ARROW_Y);
  drawCloseButtonAt(ZONE_CLOSE_Y);  // how to leave, as on the zone picker
  gfx->flush();
}

// the name, big and bold, with the level (if any) small over it, like a Pokedex entry's number; the
// status under it
void drawHeader(const char *name, uint16_t nameColor, const char *msg, const char *level) {
  v2Header(name, nameColor, msg, level);
  return;
}

// ceremony animation (10s): farewell = bow with hearts and it
// walks away; runaway = it gets scared and runs off. Replaces the idle.
void drawCeremony() {
  if (pmd.loaded) {  // V2: it walks away up the hill and over it, hearts or rain, the goodbye panel (starter_v2.h)
    v2Departure();
    return;
  }
  if (!pmd.loaded) { drawPet(); return; }  // fallback if there is no PMD sprite
  uint32_t now = millis();
  float t = pet.ceremonyT();               // 0..1 over the 10s
  bool panic = (pet.ceremony == CER_RUNAWAY);
  int x = CX, y = PET_GROUND;
  uint8_t act = PMD_IDLE;

  if (panic) {
    // sad ending: bluish dimness + rain
    for (int i = 0; i < 46; i++) {
      int rx = (i * 47 + now / 3) % 466;
      int ry = (i * 91 + now / 2) % 470;
      gLine(rx, ry, rx - 3, ry + 12, C565(0x6a, 0x84, 0xb0));
    }
    bool fade = false;
    if (t < 0.30f) {                       // head down, trembling
      act = pmd.has(PMD_HURT) ? PMD_HURT : PMD_IDLE;
      x = CX + (int)(4 * sinf(now * 0.04f));
    } else {                               // walks away slowly and fades
      act = pmd.has(PMD_WALKL) ? PMD_WALKL : PMD_IDLE;
      x = CX - (int)(((t - 0.30f) / 0.70f) * (CX + 120));
      fade = (t > 0.6f) && ((now / 160) % 2 == 0);  // blinks toward the silhouette
    }
    drawPmdAct(act, x, y, now, true, fade, 5);  // fade=silhouette: it blurs as it leaves
    // tear falling from the pet
    if (t < 0.55f) {
      int ty = y - 150 + (int)((now / 6) % 40);
      gRect(x + 6, ty, 3, 6, C565(0x9a, 0xc4, 0xe8));
    }
    return;
  }

  // epic farewell: pulsing golden halo + sparks and hearts that rise
  int gcy = PET_GROUND - 96;
  for (int k = 0; k < 4; k++) {
    int r = 60 + k * 34 + (int)(10 * sinf(now * 0.02f));
    gDrawCircle(CX, gcy, r, C565(0xff, 0xdf, 0x8a));
  }
  for (int i = 0; i < 16; i++) {
    int px = (i * 71 + 28) % 466;
    int py = 410 - (int)((now / 8 + i * 70) % 360);   // they rise and reappear at the bottom
    if (py < 30) continue;
    if (i % 4 == 0) drawMap(SPR_HEART, 32, px - 8, py - 8, 1, false);  // little heart
    else gRect(px, py, 4, 4, (i % 2) ? C565(0xff, 0xe7, 0x9f) : C565(0xff, 0x9a, 0xc0));
  }

  if (t < 0.45f) {                         // bow / farewell pose
    act = pmd.has(PMD_POSE) ? PMD_POSE : (pmd.has(PMD_NOD) ? PMD_NOD : PMD_IDLE);
  } else {                                 // walks away to the right
    act = pmd.has(PMD_WALKR) ? PMD_WALKR : PMD_IDLE;
    x = CX + (int)(((t - 0.45f) / 0.55f) * (CX + 140));
  }
  drawPmdAct(act, x, y, now, true, false, 5);
  if (pet.showHeart())                     // large heart following the pet
    drawMap(SPR_HEART, 32, x + 50, y - 190, 2, false);
}

// decision dialog (2 stacked buttons): evolve/keep or say goodbye/stay together
void drawChoiceDialog() {
  if (choiceKind == 3) {  // V2: "Start over?" says what it erases
    v2ResetDialog();
    return;
  }
  const char *q, *o1, *o2;
  uint16_t c1, c2, t1, t2;
  if (choiceKind == 1) {  // evolution
    q = T(S_EVO_Q); o1 = T(S_EVO_TAP); o2 = T(S_EVO_KEEP);
    c1 = UI_BAR_BAD; t1 = UI_WHITE; c2 = UI_TRACK; t2 = UI_INK;
  } else if (choiceKind == 3) {  // delete the game
    q = T(S_RESET_Q); o1 = T(S_RESET_GO); o2 = T(S_RESET_KEEP);
    c1 = UI_BAR_BAD; t1 = UI_WHITE; c2 = UI_BAR_OK; t2 = UI_WHITE;
  } else if (choiceKind == 5) {  // the buddy invites
    static char invite[44];
    snprintf(invite, sizeof(invite), T(bsKind == BK_BATTLE ? S_BUDDY_INV_BTL_FMT : bsKind == BK_TRADE ? S_BUDDY_INV_TRD_FMT : S_BUDDY_INV_PLAY_FMT), buddyName());
    q = invite; o1 = T(S_YES); o2 = T(S_NO);
    c1 = UI_BAR_OK; t1 = UI_WHITE; c2 = UI_TRACK; t2 = UI_INK;
  } else if (choiceKind == 4) {  // runaway
    q = T(S_RUNAWAY_Q); o1 = T(S_RUNAWAY_CARE); o2 = T(S_RUNAWAY_GO);
    c1 = UI_BAR_OK; t1 = UI_WHITE; c2 = UI_TRACK; t2 = UI_INK;
  } else {                // farewell
    q = T(S_FAR_Q); o1 = T(S_FAR_GO); o2 = T(S_FAR_STAY);
    c1 = UI_BAR_WARN; t1 = UI_INK; c2 = UI_BAR_OK; t2 = UI_WHITE;
  }
  v2ChoiceDialog(q, o1, c1, t1, o2, c2, t2);  // V2: a panel over the dimmed home, V2 buttons in V1's boxes
  return;
}

// big red CTA button for evolving (pulses to draw attention)
void drawEvolveButton() {
  v2CtaButton(EVO_BTN_X, EVO_BTN_Y, EVO_BTN_W, EVO_BTN_H, T(S_EVO_TAP), C565(0xe8, 0x50, 0x3a), UI_WHITE, 1000);  // V2
  char nn[32];
  v2LabelButton(EVO_NO_X, EVO_NO_Y, EVO_NO_X + EVO_NO_W, EVO_NO_Y + EVO_NO_H, v2Caps(T(S_NOT_NOW), nn, sizeof(nn)),
                C565(0x8e, 0x8c, 0x96));  // NOT NOW, in the grey of V1's grey buttons
}

// grim runaway CTA button from neglect: "<name> feels abandoned..."
// (sad ending: dark blue-gray, slow muted pulse)
void drawRunawayButton() {
  // V2: a dark slate V2 button under the pet, slow
  char rb[52];
  snprintf(rb, sizeof(rb), T(S_RUNAWAY_BTN), pet.nick[0] ? pet.nick : dexName(pet.speciesId));
  v2CtaButton(FAR_BTN_X, FAR_BTN_Y, FAR_BTN_W, FAR_BTN_H, rb, C565(0x3a, 0x44, 0x5a), C565(0xc8, 0xd2, 0xe0), 2000);
}

// epic evolution animation: radial halo + spinning rays + accelerating blink of the
// sprite + sparks shooting out + final flash
void drawEvolveFX(uint32_t now) {
  return;  // V2: drawn over everything at the end of the home's frame (v2EvolveFX)
}

void drawPet() {
  if (pmd.loaded) {
    drawPetPMD();
    return;
  }
  if (mon.loaded) {
    drawPetSD();
    return;
  }
  int fi = flashIdxForDex(pet.speciesId);
  if (fi < 0) {
    // no SD and no flash sprite: clear notice that sprites are missing
    gfx->setTextColor(inkColor());
    setSize(6);
    setCur(CX - 18, PET_CY - 80);
    printT("?");
    setSize(2);
    const char *l1 = T(S_NO_SPRITES);
    setCur(centerX(l1, 2), PET_CY - 4);
    printT(l1);
    const char *l2 = T(S_LOAD_SPRITES);
    setCur(centerX(l2, 2), PET_CY + 20);
    printT(l2);
    return;
  }
  const Species &sp = SPECIES[fi];
  int s = sp.scale;
  int x = CX - 16 * s;
  int y = PET_CY - 16 * s;

  // evolution animation: alternates the silhouette of the previous and the new form
  if (pet.evolving()) {
    bool flash = (millis() / 300) % 2;
    int16_t showDex = (flash && pet.prevSpeciesId >= 0) ? pet.prevSpeciesId : pet.speciesId;
    int sfi = flashIdxForDex(showDex);
    if (sfi >= 0) {
      const Species &show = SPECIES[sfi];
      drawMap(show.sprite, SPRITE_H, CX - 16 * show.scale, PET_CY - 16 * show.scale, show.scale, flash);
    }
    return;
  }

  PetMood m = pet.mood();
  if (m == MOOD_HAPPY && (millis() / 500) % 2) y -= 6;  // little hop

  drawMap(sp.sprite, SPRITE_H, x, y, s, false);

  // overlaid expressions using the species' anchors
  bool blink = (millis() % 3500 < 300);
  if (m == MOOD_SLEEPING || blink) {
    overlayEye(sp, x, y, s, sp.eyeColL);
    overlayEye(sp, x, y, s, sp.eyeColR);
  }
  if (m == MOOD_EATING) overlayMouth(sp, x, y, s, true);
  else if (m == MOOD_SAD) overlayMouth(sp, x, y, s, false);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + 20 * s, y - 2 * s, 2, false);
}

// ---------- bath scene ----------

void startBath() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || bathUntil) return;
  bathUntil = millis() + 3000;
  bathPending = true;
  for (auto &d : bathDrops) {
    d.x = -70 + random(140);
    d.y = PET_GROUND - random(150);
    d.v = 26 + random(16);
    d.ph = random(256);
  }
  int cx = (int)beh.x;
  bathDuckLeft = cx <= CX;  // left of the middle (or on it): the duck to its right, toward the middle
}

#define BATH_RAIN_TOP 120               // the drops start under the name and status lines...
#define BATH_RAIN_LAND (PET_GROUND - 4)  // ...and splash on the ground
#define BATH_SPLASH 24                  // px of "fall" the splash lasts

void drawBath() {
  uint32_t now = millis();
  if (!timeLeft(bathUntil)) {
    bathUntil = 0;
    if (bathPending) {
      bathPending = false;
      pet.clean();
      // joy pose once clean
      if (pmd.has(PMD_POSE)) {
        beh.mode = 2;
        beh.act = PMD_POSE;
        beh.t0 = now;
        beh.until = now + pmdActTotalMs(pmd.acts[PMD_POSE]) * 2;
      }
    }
    return;
  }
  uint32_t left = bathUntil - now;
  // the rubber duck, sitting on the ground the whole bath, rocking a little
  int duckX = bathDuckLeft ? (int)beh.x + BATH_DUCK_GAP : (int)beh.x - BATH_DUCK_GAP - 14 * BATH_DUCK_S;  // it follows the pet
  v2BathDuck(duckX, PET_GROUND - 12 * BATH_DUCK_S - ((now / 300) % 2) * 2, bathDuckLeft);  // V2: the V2 duck, facing its Pokemon
  if (left > 800) {
    // drops fall over the pet and splash where they land, each fall a little to one side;
    // soap bubbles swell up around it, sway and drift up
    const int span = BATH_RAIN_LAND - BATH_RAIN_TOP;
    uint32_t el = 3000 - left;
    float t = now / 220.0f;
    for (int i = 0; i < 14; i++) {
      auto &d = bathDrops[i];
      if (i % 2) {
        int r = 6 + d.v % 10;
        if (el < 500) r = r * (int)el / 500;  // they swell in
        if (r < 2) continue;
        int bx = (int)beh.x + d.x + (int)(sinf(t + d.ph) * 6), by = d.y - (int)(el / 90);
        v2Bubble(bx, by, r);  // V2: a pixel bubble
        continue;
      }
      uint32_t p = el * d.v / 100 + d.ph;  // px fallen since the bath began
      int cycle = p / (span + BATH_SPLASH), pos = p % (span + BATH_SPLASH);
      int x = (int)beh.x + d.x + (int)((cycle * 37 + i * 13) % 31) - 15;
      if (pos < span) {
        drawMap(SPR_RAINDROP, 9, x - 13, BATH_RAIN_TOP + pos - 13, 3, false);
      } else {  // the splash: two white droplets hopping out to the sides (white shows on grass and sand)
        int k = (pos - span) / 4;
        gRect(SNAP2(x - 10 - 2 * k), SNAP2(BATH_RAIN_LAND - 6 - k), 6, 6, UI_WHITE);
        gRect(SNAP2(x + 4 + 2 * k), SNAP2(BATH_RAIN_LAND - 6 - k), 6, 6, UI_WHITE);
      }
    }
  } else {
    // clean: sparkles
    for (int i = 0; i < 8; i++) {
      auto &b = bathDrops[i];
      int sx = (int)beh.x + b.x + (i % 3) * 6 - 6, sy = b.y - 18;
      uint16_t col = (i % 2) ? UI_BAR_WARN : UI_WHITE;
      gRect(sx - 6, sy - 1, 13, 3, col);
      gRect(sx - 1, sy - 6, 3, 13, col);
    }
  }
}

// ---------- PMD pet: behavior ----------

uint32_t pmdActTotalMs(const PmdAct &a) {
  uint32_t t = 0;
  for (uint8_t i = 0; i < a.frames; i++) t += a.ms[i];
  return t ? t : 100;
}

uint8_t pmdFrameAt(const PmdAct &a, uint32_t t, bool loop) {
  uint32_t total = pmdActTotalMs(a);
  if (!loop && t >= total) return a.frames - 1;
  t %= total;
  uint8_t i = 0;
  // guard: never more iterations than frames, in case a corrupt .bin has ms[]=0
  // despite the load-time sanitizing (defense in depth)
  for (uint8_t guard = 0; guard < a.frames && t >= a.ms[i]; guard++) {
    t -= a.ms[i];
    i = (i + 1) % a.frames;
  }
  return i;
}

// draws an action anchored by its base (center-x, ground) and returns its scale
// integer scale so the visible part of the sprite (without the canvas's transparent padding) fits
// in maxW x maxH: the canvas height includes a lot of empty space and falls well short
// the rows and columns an action's first frame fills (false: nothing)
bool pmdBox(const PmdMon &m, uint8_t actId, int &top, int &bottom, int &left, int &right) {
  const PmdAct &a = m.acts[actId];
  top = a.h, bottom = -1, left = a.w, right = -1;
  if (!a.data) return false;
  for (int r = 0; r < a.h; r++)
    for (int c = 0; c < a.w; c++)
      if (a.data[r * a.w + c] != 0xFF) {
        if (r < top) top = r;
        if (r > bottom) bottom = r;
        if (c < left) left = c;
        if (c > right) right = c;
      }
  return bottom >= 0;
}

// the same over every frame of the action: what it ever fills as it moves (false: nothing)
bool pmdBoxAll(const PmdMon &m, uint8_t actId, int &top, int &bottom, int &left, int &right) {
  const PmdAct &a = m.acts[actId];
  top = a.h, bottom = -1, left = a.w, right = -1;
  if (!a.data) return false;
  for (uint32_t f = 0; f < a.frames; f++) {
    const uint8_t *fr = a.data + f * a.w * a.h;
    for (int r = 0; r < a.h; r++)
      for (int c = 0; c < a.w; c++)
        if (fr[r * a.w + c] != 0xFF) {
          if (r < top) top = r;
          if (r > bottom) bottom = r;
          if (c < left) left = c;
          if (c > right) right = c;
        }
  }
  return bottom >= 0;
}

// the largest whole scale at which the action, in every frame, fits in maxW x maxH (at most maxS)
uint8_t pmdFitScaleAll(const PmdMon &m, uint8_t actId, int maxW, int maxH, uint8_t maxS) {
  int top, bottom, left, right;
  if (!pmdBoxAll(m, actId, top, bottom, left, right)) return 2;
  int sw = maxW / (right - left + 1), sh = maxH / (bottom - top + 1);
  int fit = sw < sh ? sw : sh;
  return fit < 2 ? 2 : (fit > maxS ? maxS : fit);
}

uint8_t pmdFitScale(const PmdMon &m, uint8_t actId, int maxW, int maxH) {
  int top, bottom, left, right;
  if (!pmdBox(m, actId, top, bottom, left, right)) return 2;
  int sw = maxW / (right - left + 1), sh = maxH / (bottom - top + 1);
  int fit = sw < sh ? sw : sh;
  return fit < 2 ? 2 : (fit > 8 ? 8 : fit);
}

// a shiny's sparkles: four little gold stars around it (the box it fills on screen), each
// twinkling on its own beat
#define SPARKLE_GOLD C565(0xff, 0xcd, 0x28)
void drawSparkle(int x, int y, int r) {
  if (r < 2) return;
  gRect(x - 1, y - r, 3, 2 * r + 1, SPARKLE_GOLD);
  gRect(x - r, y - 1, 2 * r + 1, 3, SPARKLE_GOLD);
  gRect(x - 1, y - 1, 3, 3, UI_WHITE);
}
void drawSparkles(int left, int top, int right, int bottom, uint32_t now) {
  int w = right - left, h = bottom - top;
  if (w <= 0 || h <= 0) return;
  int big = h < 60 ? 7 : 10;
  const int8_t spot[4][2] = { { -10, 10 }, { 104, -4 }, { 108, 70 }, { 0, 90 } };  // % of the box
  for (int i = 0; i < 4; i++) {
    uint32_t beat = (now + i * 370) % 1400;  // grows, holds, fades, rests
    int r = beat < 300 ? big * beat / 300 : beat < 600 ? big : beat < 900 ? big * (900 - beat) / 300 : 0;
    drawSparkle(left + w * spot[i][0] / 100, top + h * spot[i][1] / 100, r);
  }
}

// draws an action of a specific PmdMon (m); drawPmdAct uses the global pmd
// The pixel grid (grid_v2.h): every Pokemon's pixels on the world's 4 px grid, whatever size it would have been. Where a
// screen asks for one small (a game's piece, a crowd of buddies: 2 or less) it's 2; a showcase that was 6 or more is 8;
// anything else 4, a big one included (it stands lower where there's a ceiling: gPmdCeil)
uint8_t pmdGridScale(uint8_t want, uint8_t maxS, bool forced) {
  if (maxS <= 2 || (forced && want <= 2)) return 2;
  return want >= 6 ? 8 : 4;
}
void drawPmdActM(PmdMon &m, uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames) return;
  uint8_t want = pmdScale(m, maxS);  // V2: a big one by its height too (sdmon.cpp)
  while (want > 2 && (a.base > a.top ? a.base - a.top : a.h) * want > 250) want--;  // V2: by what it draws, not its box
  if (gPmdForceScale) want = gPmdForceScale;
  uint8_t s = pmdGridScale(want, maxS, gPmdForceScale != 0);  // the pixel grid: 4, or 2 asked for small, or 8 a showcase
  uint8_t fi = pmdFrameAt(a, t, loop);
  const uint8_t *fr = a.data + (uint32_t)fi * a.w * a.h;
  // anchor by the feet (a.base), not by the canvas height: that way actions
  // with different padding (Hurt, Eat...) all end up at the same ground height
  // V2: each frame on its own feet; on the world's 4 px grid (grid_v2.h)
  int x0 = SNAP4(cx - a.w * s / 2 + 2), y0 = SNAP4(groundY - pmdFrameRise(a, fi, s) + 2);
  if (gPmdCeil >= 0) {  // one too tall for where it stands (the home, a battle) goes lower, its head under the ceiling,
                        // its lower part behind what's drawn over it (Fedor: "I actually like they big. I think we can
                        // maybe place them differntly")
    // how high it reaches over its feet: its tallest frame's; the wild one's by its usual frame (the middle one of its
    // heights), so a frame that rears up now and then may pass the screen's edge, not stand it lower all the time
    // (Fedor: "Onyx can actually go up a bit on the battle screen. Hes slippin down off that rock")
    // Measured on how it stands (its IDLE), whatever it's doing, so it stands at one height: a hop's box reaches as high
    // as the jump goes, and measured on that it stood lower all through its hops (Fedor: "when polywrath jumps, he drops
    // down on the screen quite a bit"); a hop or a move may now pass the ceiling for a moment, as a frame rearing up does
    const PmdAct &st = m.has(PMD_IDLE) ? m.acts[PMD_IDLE] : a;
    int H = st.base > st.top ? st.base - st.top : st.h;
    if (gPmdCeilMid && st.frames > 1) {
      int hs[24], n = st.frames < 24 ? st.frames : 24;
      for (int f = 0; f < n; f++) {
        const uint8_t *ff = st.data + (uint32_t)f * st.w * st.h;
        int t = 0;
        for (bool any = false; t < st.h && !any;) {
          for (int c = 0; c < st.w && !any; c++) any = ff[t * st.w + c] != 0xFF;
          if (!any) t++;
        }
        hs[f] = (st.low[f] ? st.low[f] : st.base) - t;
      }
      for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && hs[j - 1] > hs[j]; j--) { int k = hs[j]; hs[j] = hs[j - 1]; hs[j - 1] = k; }
      H = hs[n / 2];
    }
    int topc = groundY - H * s;
    if (topc < gPmdCeil) y0 += SNAP4(gPmdCeil - topc + 3);  // (the same for every frame: each on its own feet)
  }
  int left = a.w, right = -1, top = -1;  // what it fills, for the sparkles
  for (int r = 0; r < a.h; r++) {
    const uint8_t *row = fr + r * a.w;
    forRuns(a.w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) {
              gRect(x0 + c0 * s, y0 + r * s, len * s, s, sil ? INK_K : m.pal[k]);
              if (c0 < left) left = c0;
              if (c0 + len > right) right = c0 + len;
              if (top < 0) top = r;
            });
  }
  if (v2HatOn && !sil && right > 0) {  // V2: the holidays' hat (holiday_v2.h)
#if defined(BOARD_KNOMI_V2) && !defined(BOARD_HOST)
    uint32_t t0 = micros();
    v2HatDraw(m, a, actId, fi, x0, y0, s);
    gProfHatUs += micros() - t0;
#else
    v2HatDraw(m, a, actId, fi, x0, y0, s);
#endif
  }
  if (m.shiny && !sil && right > 0) drawSparkles(x0 + left * s, y0 + top * s, x0 + right * s, groundY, millis());
}
void drawPmdAct(uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  drawPmdActM(pmd, actId, cx, groundY, t, loop, sil, maxS);
}

// With others on screen (n), yours is always a size step bigger than them, whatever the species:
// sprites are capped by height, so a tall buddy of the same species would otherwise come out the
// same size as yours. Yours at least step 3; theirs one step below, down to the smallest (2).
uint8_t partyMineScale(int n) {
  uint8_t s = pmdScale(pmd, 5);
  if (s < 3) s = 3;
  uint8_t cap = partyScale(n, true);
  return s > cap ? cap : s;
}
uint8_t partyOthersScale(int n) {
  uint8_t s = partyScale(n, false), mine = partyMineScale(n);
  return s >= mine ? (mine > 2 ? mine - 1 : 2) : s;
}

// Yours and the friend beside it never cover each other (Fedor, 2026-12-11: "The guest pokemon should never overlap
// yours", the README's Moltres with Pikachu over its wings). How far a Pokemon reaches to each side of where it stands,
// at 4 (both stand at 4 there: partyMineScale, drawBuddyPet), in any frame of what it does there: yours standing,
// walking toward you, eating, asleep, sad and its gestures; the friend standing, hopping and walking in and out. Kept
// per sprite while it stays loaded
struct HomeReach { const PmdMon *m; uint8_t dex; const uint8_t *blob; uint8_t kind, s; int16_t l, r; };
// kind: 0 yours, 1 the friend, 2 yours where the balloons are (only its rows level with them: V2_PB_Y +- V2_PB_R and a
// margin for its bob and the berries' hop), for how far right it reaches there
void homeReachOf(const PmdMon &m, int kind, int s, int &l, int &r) {
  static HomeReach kept[10] = {};
  static uint8_t next = 0;
  for (const HomeReach &k : kept)
    if (k.m == &m && k.dex == m.dex && k.blob == m.blob && k.kind == kind && k.s == s) {
      l = k.l, r = k.r;
      return;
    }
  static const uint8_t MINE[] = { PMD_IDLE, PMD_WALKD, PMD_EAT, PMD_SLEEP, PMD_HURT, PMD_POSE, PMD_NOD, PMD_BREATH };
  static const uint8_t GUEST[] = { PMD_IDLE, PMD_HOP, PMD_WALKD, PMD_WALKL, PMD_WALKR };
  const uint8_t *acts = kind == 1 ? GUEST : MINE;
  int n = kind == 1 ? (int)sizeof(GUEST) : (int)sizeof(MINE);
  const int y0 = V2_PB_Y - V2_PB_R - 3 - 24, y1 = V2_PB_Y + V2_PB_R + 3 + 8;  // (the balloons, and its bob and hop)
  l = r = 0;
  for (int i = 0; i < n; i++) {
    int top, bottom, left, right;
    if (!m.has(acts[i]) || !pmdBoxAll(m, acts[i], top, bottom, left, right)) continue;
    const PmdAct &a = m.acts[acts[i]];
    int half = a.w * s / 2;
    if (kind != 2) {
      int cl = half - left * s + 2, cr = (right + 1) * s - half + 2;  // (+2: SNAP4)
      if (cl > l) l = cl;
      if (cr > r) r = cr;
      continue;
    }
    // where its rows are on the screen, as drawPmdActM puts them at home (its feet on PET_GROUND, a tall one lower)
    int H = a.base > a.top ? a.base - a.top : a.h, topc = PET_GROUND - H * s;
    int shift = topc < 112 ? SNAP4(112 - topc + 3) : 0;
    for (int f = 0; f < a.frames; f++) {
      const uint8_t *fr = a.data + (uint32_t)f * a.w * a.h;
      int fy = PET_GROUND - pmdFrameRise(a, f, s) + shift;
      for (int row = 0; row < a.h; row++) {
        int y = fy + row * s;
        if (y + s + 4 < y0 || y - 4 > y1) continue;
        for (int c = a.w - 1; c >= 0; c--)
          if (fr[row * a.w + c] != 0xFF) {
            int cr = (c + 1) * s - half + 2;
            if (cr > r) r = cr;
            break;
          }
      }
    }
  }
  kept[next] = { &m, m.dex, m.blob, (uint8_t)kind, (uint8_t)s, (int16_t)l, (int16_t)r };
  next = (next + 1) % 10;
}
// where they stand, from how far each reaches: the friend, yours and the balloons in a row, none over another (Fedor:
// "Dont forget about our party button to the right of the pokemon"). Yours at PARTY_MINE_X, the balloons at V2_PB_X
// and the friend at PARTY_ONE_X; beside a wide one the balloons move right (HOME_PB_STEP at most) and then yours left,
// clear of them; the friend further left with a gap. If that would take it past the screen's edge, yours steps right
// a little (HOME_MINE_STEP at most, the balloons with it); if it still doesn't fit (two wide ones: Moltres with a
// Gyarados beside it would need 700 px), the friend stands at half size (2), or, with its middle under the rim's bar,
// stays in the yard this turn (0), the balloons counting it
#define HOME_GAP 8          // between two of them, at their widest
#define HOME_EDGE 18        // the friend's leftmost pixel, from the screen's left edge at least
#define HOME_RIGHT 448      // yours' rightmost pixel at most (the round screen at the ground)
#define HOME_MINE_STEP 40   // how far yours may step right to make room
#define HOME_PB_STEP 20     // how far the balloons may move right (their +2 short of the rim's bar)
void homeSpotsFor(int mL, int mR, int mRb, int gL4, int gR4, int gL2, int gR2, int &mineX, int &guestX, int &guestS,
                  int &pbX) {
  // yours, clear of the balloons: they move right first, then yours left
  int base = PARTY_MINE_X, pbLeft = V2_PB_R + 3 + HOME_GAP;  // (from the balloons' middle to yours' rightmost there)
  if (base + mRb > V2_PB_X - pbLeft) {
    int over = base + mRb - (V2_PB_X - pbLeft), mv = over < HOME_PB_STEP ? over : HOME_PB_STEP;
    base -= over - mv;
  }
  // how far yours may step right for the friend: not past the screen's edge, nor the balloons at their furthest
  int room = HOME_MINE_STEP;
  if (room > HOME_RIGHT - (base + mR)) room = HOME_RIGHT - (base + mR);
  if (room > V2_PB_X + HOME_PB_STEP - pbLeft - (base + mRb)) room = V2_PB_X + HOME_PB_STEP - pbLeft - (base + mRb);
  if (room < 0) room = 0;
  for (int s = 4;; s = 2) {
    int gL = s == 4 ? gL4 : gL2, gR = s == 4 ? gR4 : gR2;
    mineX = base;
    guestX = PARTY_ONE_X;
    int most = mineX - mL - HOME_GAP - gR;
    if (guestX > most) guestX = most;
    int more = HOME_EDGE - (guestX - gL);  // what's missing at the left
    if (more > 0) {
      int step = more < room ? more : room;
      mineX += step, guestX += step;
    }
    guestS = s;
    if (guestX - gL >= HOME_EDGE) break;
    if (s == 2) {
      if (guestX < 2 * HOME_EDGE) guestS = 0;
      break;
    }
  }
  pbX = mineX + mRb + pbLeft;  // the balloons: where they were, or right of yours
  if (pbX < V2_PB_X) pbX = V2_PB_X;
}  // (drawPmdActM puts them on the 4 px cells: the 2 px either way it may move one is in their reach)
void homePlace(int &mineX, int &guestX, int &guestS, int &pbX) {
  const PmdMon *g = homeWho >= 0 && homeWho < BUDDY_MAX ? &buddyPmd[homeWho] : homeWho == -1 ? &visitPmd : nullptr;
  if (!pmd.loaded) {
    mineX = PARTY_MINE_X, guestX = PARTY_ONE_X, guestS = 4, pbX = V2_PB_X;
    return;
  }
  int mL, mR, mRb, gL4 = 0, gR4 = 0, gL2 = 0, gR2 = 0, x;
  homeReachOf(pmd, 0, 4, mL, mR);
  homeReachOf(pmd, 2, 4, x, mRb);
  if (g && g->loaded) {
    homeReachOf(*g, 1, 4, gL4, gR4);
    homeReachOf(*g, 1, 2, gL2, gR2);
  }
  homeSpotsFor(mL, mR, mRb, gL4, gR4, gL2, gR2, mineX, guestX, guestS, pbX);
}
#ifdef BOARD_HOST
// the host test's check (testHomeSpots): every one of the 151 beside every other, through the same sprites the game
// loads. out: loaded, closest gap, the friend's leftmost, yours' rightmost, pairs where yours moved, and the pairs of each
void homeSpotsCheck(int *out) {
  static int ml[152], mr[152], mrb[152], gl[152], gr[152], gl2[152], gr2[152];
  static PmdMon m;
  int loaded = 0, minGap = 999, minEdge = 999, maxRight = 0, moved = 0, half = 0, cut = 0, hidden = 0, ga = 0, gb = 0, ea = 0,
      eb = 0, minPb = 999, maxPb = 0, x;
  for (int d = 1; d <= DEX_COUNT; d++) {
    if (!m.load(d, false)) continue;
    loaded++;
    homeReachOf(m, 0, 4, ml[d], mr[d]);
    homeReachOf(m, 2, 4, x, mrb[d]);
    homeReachOf(m, 1, 4, gl[d], gr[d]);
    homeReachOf(m, 1, 2, gl2[d], gr2[d]);
    m.unload();
    if (out[0] == -1) Serial.printf("REACH %d %d %d %d %d %d %d %d\n", d, ml[d], mr[d], mrb[d], gl[d], gr[d], gl2[d], gr2[d]);
  }
  for (int a = 1; a <= DEX_COUNT; a++)
    for (int b = 1; b <= DEX_COUNT; b++) {
      int mx, gx, gs, pb;
      homeSpotsFor(ml[a], mr[a], mrb[a], gl[b], gr[b], gl2[b], gr2[b], mx, gx, gs, pb);
      int gL = gs == 4 ? gl[b] : gl2[b], gR = gs == 4 ? gr[b] : gr2[b];
      int gap = (mx - ml[a]) - (gx + gR), edge = gx - gL, right = mx + mr[a], pbGap = (pb - V2_PB_R - 3) - (mx + mrb[a]);
      if (gs && gap < minGap) minGap = gap, ga = a, gb = b;
      if (gs && edge < minEdge) minEdge = edge, ea = a, eb = b;
      if (right > maxRight) maxRight = right;
      if (pbGap < minPb) minPb = pbGap;
      if (pb > maxPb) maxPb = pb;
      moved += mx != PARTY_MINE_X;
      half += gs == 2;
      cut += gs && edge < HOME_EDGE;
      hidden += !gs;
    }
  const int v[14] = { loaded, minGap, minEdge, maxRight, moved, half, cut, ga, gb, ea, eb, hidden, minPb, maxPb };
  memcpy(out, v, sizeof(v));
}
#endif
int homeMineX() {
  int m, g, gs, pb;
  homePlace(m, g, gs, pb);
  return m;
}
int homeGuestX() {
  int m, g, gs, pb;
  homePlace(m, g, gs, pb);
  return g;
}
int homeGuestScale() {  // 4, or 2 where two wide ones wouldn't fit side by side, 0 in the yard this turn
  int m, g, gs, pb;
  homePlace(m, g, gs, pb);
  return gs;
}
int homeBalloonsX() {  // the Party Boost balloons: V2_PB_X, or right of a wide one of yours
  int m, g, gs, pb;
  homePlace(m, g, gs, pb);
  return pb;
}

// picks the pet's next whim when it is happy
void behNext() {
  uint32_t now = millis();
  beh.t0 = now;
  int r = random(100);
  // V2: it doesn't wander off to the sides. It walks toward you, the world sliding by behind it (walk_v2.h),
  // for 10 to 20 s, then rests at least 8 to 16 s before the next walk
  if (beh.mode == 1) v2RestUntil = now + 8000 + random(8000);
  if (r < 40 && (int32_t)(now - v2RestUntil) >= 0 && pmd.has(PMD_WALKD)) {
    beh.mode = 1;
    beh.until = now + 10000 + random(10000);
    return;
  }
  if (r < 35) r = 35 + random(65);  // not the walk to the side below
  if (r < 35 && (pmd.has(PMD_WALKL) || pmd.has(PMD_WALKR))) {
    beh.mode = 1;  // walk
    beh.targetX = 150 + random(176);
    beh.until = now + 15000;
  } else if (r < 60) {
    // random gesture among the available ones
    // (Hop excluded: jumps too high; Sit excluded: looks backwards)
    static const uint8_t flair[] = { PMD_POSE, PMD_NOD, PMD_BREATH };
    uint8_t pick[3], n = 0;
    for (uint8_t f : flair)
      if (pmd.has(f)) pick[n++] = f;
    if (n) {
      beh.mode = 2;
      beh.act = pick[random(n)];
      beh.until = now + pmdActTotalMs(pmd.acts[beh.act]);
      return;
    }
    beh.mode = 0;
    beh.until = now + 2000 + random(3000);
  } else {
    beh.mode = 0;  // look straight ahead
    beh.until = now + 2000 + random(3000);
  }
}

void drawPetPMD() {
  if (v2Arrival()) return;  // V2: a new one walking in from behind the hill (starter_v2.h)
  uint32_t now = millis();

  if (pet.evolving()) {
    drawEvolveFX(now);
    return;
  }
  if (evoPmd.loaded) evoPmd.unload();  // evolution finished: free the previous form

  PetMood m = pet.mood();
  uint8_t act;
  bool loop = true;
  if (m == MOOD_SLEEPING && pmd.has(PMD_SLEEP)) {
    act = PMD_SLEEP;
    beh.mode = 0;
  } else if (m == MOOD_EATING && pmd.has(PMD_EAT)) {
    act = PMD_EAT;
    beh.t0 = 0;
  } else if (m == MOOD_SAD && pmd.has(PMD_HURT)) {
    act = PMD_HURT;
  } else {
    // happy: the planner decides (idle / walk / gesture); in a row of buddies it stays put
    if (now > beh.until) behNext();
    // V2: a walk is toward you (it stands while something stops it), buddies and visitors walking beside it
    if (beh.mode == 1) {
      act = v2Walking ? PMD_WALKD : PMD_IDLE;
    } else {
      act = (beh.mode == 2) ? beh.act : PMD_IDLE;
      loop = false;
    }
    if (!pmd.has(act)) act = PMD_IDLE;
  }

  int n = partyAtHome();  // (with more around, yours stands as with one beside it: partyAtHome)
  int px = n ? homeMineX() : (int)beh.x;  // (beside a friend: where neither covers the other)
  if (n) gPmdForceScale = partyMineScale(n);
  int shRx = n ? 30 : 42;  // V2: a soft shadow on the grass under it...
  if (pmd.acts[PMD_IDLE].footW) {  // ...reaching past its legs where they stand wide (Ivysaur, Venusaur: hidden under it)
    uint8_t ss = pmdGridScale(gPmdForceScale ? gPmdForceScale : pmdScale(pmd, partyScale(n, true)), partyScale(n, true), gPmdForceScale != 0);
    int fw = pmd.acts[PMD_IDLE].footW * ss / 2 + 6;
    if (fw > shRx) shRx = fw;
  }
  v2PetShadow(px, PET_GROUND - 4 + v2Bob, shRx);
  bool walkD = act == PMD_WALKD;  // walking toward you: in step with the world (walk_v2.h)
  gPmdCeil = 112;  // (under the mood line)
  drawPmdAct(act, px, PET_GROUND + v2Bob - v2FeedHop(), walkD ? v2WalkT() : now - beh.t0, loop || act == PMD_IDLE || walkD, false,
             partyScale(n, true));
  gPmdCeil = -1;
  gPmdForceScale = 0;

  if (pet.showHeart()) drawMap(SPR_HEART, 32, px + (n > 2 ? 20 : 50), PET_GROUND - (n > 2 ? 140 : 190), n > 2 ? 1 : 2, false);
  drawVisitor(now);
}

// animated sprite from the SD: integer zoom per pixel, frames at their own pace
void drawPetSD() {
  int s = mon.scale;
  int w = mon.w * s, h = mon.h * s;
  int x = CX - w / 2;
  int y = PET_CY - h / 2;

  bool sil = false;
  if (pet.evolving()) {
    sil = (millis() / 300) % 2;
  } else if (pet.mood() == MOOD_HAPPY && (millis() / 500) % 2) {
    y -= 6;  // little hop
  }

  uint16_t fm = mon.frameMs ? mon.frameMs : 100;
  uint16_t fi = pet.sleeping ? 0 : (millis() / fm) % mon.frames;
  const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
  for (int r = 0; r < mon.h; r++) {
    const uint8_t *row = fr + r * mon.w;
    forRuns(mon.w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) { gRect(x + c0 * s, y + r * s, len * s, s, sil ? INK_K : mon.pal[k]); });
  }

  // emotes instead of expressions (imported sprites have no anchors)
  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + w - 30, y - 50, 2, false);
}

// closed eye: erases the 3x4 eye and draws the eyelid
void overlayEye(const Species &sp, int x, int y, int s, int col) {
  gRect(x + col * s, y + sp.eyeRow * s, 3 * s, 4 * s, sp.bodyColor);
  gRect(x + col * s, y + (sp.eyeRow + 2) * s, 3 * s, s, INK_K);
}

// erases the base smile and paints an open mouth (eating) or a frown (sad)
void overlayMouth(const Species &sp, int x, int y, int s, bool open) {
  int mc = sp.mouthCol, mr = sp.mouthRow;
  gRect(x + (mc - 3) * s, y + mr * s, 7 * s, 2 * s, sp.bodyColor);
  if (open) {
    gRect(x + (mc - 2) * s, y + mr * s, 5 * s, 2 * s, INK_K);
  } else {
    gRect(x + (mc - 2) * s, y + mr * s, 5 * s, s, INK_K);
    gRect(x + (mc - 3) * s, y + (mr + 1) * s, s, s, INK_K);
    gRect(x + (mc + 3) * s, y + (mr + 1) * s, s, s, INK_K);
  }
}

void drawPoops() {
  v2DrawPoops(pet.poops, partyOthers() > 0);  // V2: its own, on the grass round your Pokemon (scene_v2.h)
}

const char *statusMsg() {
  // V2: more lines (Fedor). A state with more than one takes turns, 20 s each; when all is well, the happy ones take
  // turns with whatever fits the moment: full, just washed, late at night, the morning
  uint32_t turn = millis() / 20000;
  if (pet.evolving()) return T(S_EVOLVING);
  if (bathUntil) return "Splish splash!";  // universal onomatopoeia
  if (pet.sleeping) return "Zzz...";
  if (pet.eating()) return T(S_EATING);
  if (pet.showHeart()) return T(S_LIKES);
  if (pet.fullness < 25) return T(turn % 2 ? S_ST_RUMBLE : S_HUNGRY);
  if (pet.hygiene < 25) return T(turn % 2 ? S_ST_SMELLY : S_NEEDS_BATH);
  if (pet.energy < 25) return T(turn % 2 ? S_ST_NAP : S_EXHAUSTED);
  if (pet.joy < 25) return T(turn % 2 ? S_ST_PLAY : S_SAD);
  if (pet.poops) return T(S_ST_STINKS);
  if (pet.weight > 60) return T(turn % 3 == 0 ? S_CHUBBY : turn % 3 == 1 ? S_ST_ROUND : S_ST_JOG);
  if (pet.shiny && pet.ageMinutes < 15) return T(S_IS_SHINY);
  StrId pool[7] = { S_HAPPY, S_ST_GREAT, S_ST_HUM };
  int n = 3;
  uint32_t e = rtcEpoch();
  int h = e ? (int)((e / 3600) % 24) : -1;
  if (pet.fullness >= 95) pool[n++] = S_ST_FULL;
  if (pet.hygiene >= 95) pool[n++] = S_ST_CLEAN;
  if (h >= 22 || (h >= 0 && h < 5)) pool[n++] = S_ST_SLEEPY;
  if (h >= 6 && h < 9) pool[n++] = S_ST_MORNING;
  return T(pool[turn % n]);
}

// ---------- the close button ----------
// One round X, at the bottom in the middle, closes whatever it's on: the menus, the card, the
// Pokedex, the zones, the clock. (Swipes still work too; games in play keep swiping up to quit.)
void drawCloseButtonAt(int cy) {  // a gray disc with a white X
  (void)cy;
  v2CloseX();  // V2: the red pixel X, always at (233, 422)
  return;
}
void drawCloseButton() { drawCloseButtonAt(CLOSE_Y); }
// Much more generous than what's drawn, mostly sideways and below where nothing else is: at the
// bottom of the round screen fingers land wide of it
bool closeHitAt(int16_t x, int16_t y, int cy) {
  int dx = x - CX, dy = y - cy;
  return dx >= -60 && dx <= 60 && dy >= -(CLOSE_R + 8) && dy <= CLOSE_R + 40;
}
bool closeHit(int16_t x, int16_t y) { return closeHitAt(x, y, CLOSE_Y); }

// draws an n x n pixel map, scaled; silhouette=true paints it in ink
void drawMap(const char *const *map, int n, int x, int y, int s, bool silhouette) {
  if (s == 1 && map == SPR_HEART) map = SPR_HEART_HALF, n = 16, s = 2;  // (the pixel grid: no 1 px pixels on the screen)
  if (s == 3 || s == 5) {  // (the pixel grid: drawn at 3 or 5, it's 4 on the world's grid, round the same middle: the
                           // surfboard, a rock, the Master Ball...)
    x += n * s / 2 - n * 2, y += n * s / 2 - n * 2, s = 4;
    x = SNAP4(x + 2), y = SNAP4(y + 2);
  }
  x = SNAP2(x);  // sharp on the Knomi
  y = SNAP2(y);
  for (int r = 0; r < n; r++) {
    const char *row = map[r];
    forRuns(n, [&](int c) { return charKey(row[c], silhouette); },
            [&](int c0, int len, int k) { gRect(x + c0 * s, y + r * s, len * s, s, silhouette ? INK_K : spriteColor((char)k)); });
  }
}

// drawMap turned by deg (clockwise) around a pivot: (px, py) on the screen, (ax, ay) the same point in the
// map, in map pixels. It turns on the map's own pixel grid (each s x s block takes the map pixel under
// its centre), so the turned sprite is still clean pixel art, not a ragged edge.
void drawMapTurned(const char *const *map, int n, int s, float deg, float px, float py, float ax, float ay) {
  drawMapTurnedStep(map, n, s, 1, deg, px, py, ax, ay);
}
// ...each cell of s px moving step of the map's pixels: above 1 it's drawn smaller than s times its size (s / step
// times), still in cells of s px, so a shrinking ball keeps the screen's pixel grid
void drawMapTurnedStep(const char *const *map, int n, int s, float step, float deg, float px, float py, float ax, float ay) {
  float a = deg * 0.0174533f, ca = cosf(a), sa = sinf(a), reach = 0;
  for (int i = 0; i < 4; i++)  // the corner farthest from the pivot bounds what can be covered
    reach = fmaxf(reach, hypotf(((i & 1) ? n : 0) - ax, ((i & 2) ? n : 0) - ay));
  int cells = (int)(reach / step) + 1;
  for (int cy = -cells; cy < cells; cy++) {
    int runC = 0, runK = -1;
    for (int cx = -cells; cx <= cells; cx++) {
      int k = -1;
      if (cx < cells) {
        float dx = (cx + 0.5f) * step, dy = (cy + 0.5f) * step;
        float u = dx * ca + dy * sa + ax, v = dy * ca - dx * sa + ay;  // back into the map
        if (u >= 0 && v >= 0 && u < n && v < n) k = charKey(map[(int)v][(int)u], false);
      }
      if (k == runK) continue;
      if (runK >= 0) gRect((int)px + runC * s, (int)py + cy * s, (cx - runC) * s, s, spriteColor((char)runK));
      runC = cx;
      runK = k;
    }
  }
}

// ---------- press preview (press.h) ----------

// the game screens' tap, by whichever is open (same order as handleTouch checks them)
void gameTap(int16_t x, int16_t y) {
  if (v2GameEnd()) {  // V2: any game's end: PLAY AGAIN! or the X
    if (int k = v2GameEndTap(x, y)) v2GameEndDo(k);
    return;
  }
  if (sdOpen) sdTap(x, y);
  else if (vbOpen) vbTap();
  else if (battleOpen) battleTap(x, y);
  else if (quizOpen) quizTap(x, y);
  else if (gamesMenuOpen) gamesMenuTap(x, y);
  else if (zoneScreen) zoneTap(x, y);
  else if (runOpen) runTap();
  else if (surfOpen) surfTap();
  else if (dungeonOpen && !dnTouchWalked) dungeonTap(x, y);
  // (Reel Fishing acts on the touch going down: fishTouchDown())
}

static bool pressIn(int16_t x, int16_t y, int rx, int ry, int rw, int rh) {
  return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
}
static bool pressSet(PressTarget &t, int x, int y, int w, int h, const char *label, const char *const *icon = nullptr) {
  t = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, label, icon };
  return true;
}

// The control at (x, y) on the open screen, false if there is none there. It mirrors the
// screens' own tap code, so it is only for real controls: petting, aiming, walking and the
// "tap anywhere to close" screens keep working as they did, without a preview.
// a keyboard's key under (x, y), or its X
static bool kbPressAt(int16_t x, int16_t y, PressTarget &t, char *buf) {
  V2Key k;  // V2: round the key under the finger, where it's drawn (zoomed in, if it is)
  int c = v2KbAtZ(v2KbLayerNow(), x, y, &k);
  if (c < 0) return closeHit(x, y) && pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, v2KbZoomX < 0 ? "X" : "\x19");  // (zoomed: the down arrow)
  return pressSet(t, k.x0, k.y0, k.x1 - k.x0 + 1, k.y1 - k.y0 + 1, v2KeyLabel(c, v2KbLayerNow(), buf));
}
bool pressTargetAt(int16_t x, int16_t y, PressTarget &t) {
  static char buf[52];
  if (v2CloudScreenUp()) return v2CloudScreenPress(x, y, t);  // the save code's screens, over everything (cloud_v2.h)
  if (kbOpen && v2CodeKbUp()) return kbPressAt(x, y, t, buf);    // ...and its keyboard
  // V2: the ring open, nothing under it is a control: a touch acts on nothing as it lands, nothing lifts under the
  // mouse; the ring takes the lift (Fedor: "clicking sound clicks on the map icon behind it. When this menu is open,
  // the other buttons should not function")
  if (v2RadialOpen) return false;
  if (kbOpen && gTagKbOverGame) return kbPressAt(x, y, t, buf);  // V2: the gamer tag's keyboard over a game's card
  if (introUp()) {  // a game's card: its button
    if (!introAwayT && introTagHit(x, y))  // V2: the gamer tag on it
      return pressSet(t, CX - 140, CY + CARD_TAG_Y0, 280, CARD_TAG_Y1 - CARD_TAG_Y0, pet.gamerTag);
    if (!introAwayT && introBtnHit(x, y))
      return pressSet(t, CX - CARD_BTN_W / 2, CY + CARD_BTN_DY, CARD_BTN_W, CARD_BTN_H, T(S_READY_GO));
    return false;
  }
  // --- game screens (handleTouch's first branch) ---
  if (int by = v2GameEnd()) {  // V2: a game's end: PLAY AGAIN! and the X
    int k = v2GameEndTap(x, y);
    if (k == 1) return pressSet(t, V2_AGAIN_X0, by, V2_AGAIN_X1 - V2_AGAIN_X0, V2_AGAIN_H, T(S_PLAY_AGAIN));
    if (k == 3) {  // the Repel row: its page
      int x0, y0, x1;
      v2RepelRowAt(by, x0, y0, x1);
      return pressSet(t, x0, y0, x1 - x0, 32, T(S_REPEL));
    }
    return k == 2 && pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
  }
  if (battleOpen) {
    if (bPhase == BP_RESULT && closeHit(x, y)) return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    if (bPhase == BP_AIM) return v2PickPress(x, y, t);  // V2: THROW, or a ball (master_v2.h)
    if (bPhase != BP_CHOOSE) return false;
    if (y >= 392 && x >= 160 && x <= 306) return !bRunFailed && pressSet(t, 160, 394, 146, 38, T(S_BTL_RUN));
    if (y < 344 || y > 386) return false;
    for (uint8_t i = 0; i < bMeMoves.count; i++) {
      int x0, x1;
      battleMoveRect(i, x0, x1);
      if (x >= x0 && x <= x1) return pressSet(t, x0, 346, x1 - x0, 40, MOVE_TBL[bMeMoves.ids[i]].name);
    }
    return false;
  }
  if (sdOpen) {
    if (sdPhase != SD_ASK || sdMyPick >= 0 || y < SD_OPT_Y) return false;
    int i = (y - SD_OPT_Y) / (SD_OPT_H + SD_OPT_GAP);
    if (i > 2) return false;
    int inset = QUIZ_OPT_INSET(i);
    return pressSet(t, 83 + inset, SD_OPT_Y + i * (SD_OPT_H + SD_OPT_GAP), 300 - 2 * inset, SD_OPT_H, dexName(sdOpts[i]));
  }
  if (quizOpen) {
    if (quizPhase != QP_ASK || y < QUIZ_OPT_Y) return false;
    int i = (y - QUIZ_OPT_Y) / (QUIZ_OPT_H + QUIZ_OPT_GAP);
    if (i > 2) return false;
    int inset = QUIZ_OPT_INSET(i);
    return pressSet(t, 83 + inset, QUIZ_OPT_Y + i * (QUIZ_OPT_H + QUIZ_OPT_GAP), 300 - 2 * inset, QUIZ_OPT_H, dexName(quizOpts[i]));
  }
  if (gamesMenuOpen) {
    if (v2TagChipHit(x, y)) {  // V2: the gamer tag's label
      int x0, w;
      v2TagChipBox(x0, w);
      return pressSet(t, x0 - 2, V2_TAG_CHIP_Y - 2, w + 4, 26, pet.gamerTag[0] ? pet.gamerTag : "____");
    }
    if (v2GamesPage < 0) {  // V2: a leaderboard page: its play line, the side buttons and the X
      int px, pw;
      lbPlayBox(px, pw);
      if (lbOnPlay(x, y)) return pressSet(t, px - 2, LB_PLAY_Y - 2, pw + 6, LB_PLAY_H + 6, gameLabel(V2_CART_GAME[-1 - v2GamesPage]));
      return v2GamesPressNav(x, y, t);
    }
    int g = gameAt(x, y);
    if (g < 0) return v2GamesPressNav(x, y, t);  // V2: its page arrows and X
    if (g < 0) return false;
    int k = v2CartOfGame(g);  // V2: round the cartridge
    return pressSet(t, V2_CART_XY[k][0] - 5, V2_CART_XY[k][1] - 5, 115, 140, gameLabel(g));
  }
  if (zoneScreen == ZS_TOWER) return towerPressAt(x, y, t);  // V2: Knomi Tower: its buttons, the Pokemon to pick, the X (tower_v2.h)
  if (zoneScreen == ZS_PICK) {
    if (int r = v2TravelPressAt(x, y, t)) return r > 0;  // V2: Travel's page arrow, and Knomi Tower's page (tower_v2.h)
    int z = zonePickAt(x, y);
    if (z < 0) return v2PressNav(x, y, t, 0, 0, 0, true);  // V2: Travel's X
    if (z < 0) return false;
    int16_t bx, by, bw;
    v2IsleTagBox(z, bx, by, bw);  // V2: round the wedge's tag
    return pressSet(t, bx, by, bw, 44, z == ZONE_RANDOM ? T(S_RANDOM_BATTLE) : T(ZONE_NAME[z]));
  }
  if (zoneScreen) {
    if (zoneDetail) return v2PressDexEntry(x, y, t);  // V2: an entry's side buttons and its X
    if (zoneDetail) return false;  // an entry: tap anywhere to go back
    if (zoneSearchAt(x, y))
      return pressSet(t, ZONE_BTN_X, ZONE_BTN_Y, ZONE_BTN_W, ZONE_BTN_H, T(S_ZONE_SEARCH));
    if (int d = pageArrowAt(x, y, zonePage, (zoneSize(zoneCur) + ZONE_PAGE - 1) / ZONE_PAGE, PAGE_ARROW_Y))
      return pressSet(t, CX + d * pageArrowDx(PAGE_ARROW_Y) - CLOSE_R, PAGE_ARROW_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, d < 0 ? "<" : ">");
    if (v2PressNav(x, y, t, 0, 0, 0, true, ZONE_CLOSE_Y)) return true;  // V2: its X
    return false;  // Pokedex grids (here and below) swipe between pages: a slow swipe must not pick a square
  }
  if (gameOpen || runOpen || surfOpen || dungeonOpen || vbOpen || fishOpen || pinOpen || bmOpen || psOpen || rdOpen) return false;  // aiming, jumping, surfing, walking, volleying, fishing, flipping, matching, snapping: no buttons

  // --- everything else (same order as onTap) ---
  if (pet.awaitingStarter()) {
    if (v2CloudStartPress(x, y, t)) return true;  // LOAD A GAME under them (cloud_v2.h)
    if (int b = v2StarterBtnAt(x, y))  // V2: the question's YES and BACK
      return pressSet(t, V2_SQ_BTN_X[b - 1][0], V2_SQ_BTN_Y, V2_SQ_BTN_X[b - 1][1] - V2_SQ_BTN_X[b - 1][0], V2_SQ_BTN_H, T(b == 1 ? S_YES : S_BACK_BTN));
    return false;
  }
  if (pet.awaitingEggPick()) {
    if (int b = v2PickBtnAt(x, y)) {  // V2: the question's YES and BACK, CHOOSE, the X
      if (b <= 2) return pressSet(t, V2_SQ_BTN_X[b - 1][0], V2_SQ_BTN_Y, V2_SQ_BTN_X[b - 1][1] - V2_SQ_BTN_X[b - 1][0], V2_SQ_BTN_H, T(b == 1 ? S_YES : S_BACK_BTN));
      if (b == 3) return pressSet(t, CX - 97, V2_PICK_BTN_Y, 194, V2_PICK_BTN_H, T(S_CHOOSE_BTN));
      return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    }
    if (!eggPickDetail) {
      if (int d = pageArrowAt(x, y, eggPickPage, v2PickPages(), v2PickArrowY()))  // (level with its grid)
        return pressSet(t, CX + d * pageArrowDx(v2PickArrowY()) - CLOSE_R, v2PickArrowY() - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, d < 0 ? "<" : ">");
    }
    return false;
  }
  if (partyOpen) {
    if (partyVisitor) return closeHit(x, y) && pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    if (closeHit(x, y)) return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    int b[4], r = yardAt(x, y, b) - 1;  // a friend in the yard: its box and its name
    if (r >= 0) {
      int8_t who[BUDDY_MAX + 1];
      partyFriends(who);
      pressSet(t, b[0], b[1], b[2], b[3], who[r] >= 0 ? buddyNameOf(who[r]) : dexName(visitDex));
      t.soft = true;  // (they walk about: a swipe there is a swipe)
      return true;
    }
    return false;
  }
  if (buddyMenuOpen) {
    if (closeHit(x, y)) return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    if (v2PressNav(x, y, t, buddyPage, 2, V2_PAGE_ARROW_Y, false)) return true;  // V2: its side buttons
    if (buddyPage == 0) return false;
    if (abs(x - CX) > 130 || y < BUDDY_ROW_Y || y >= BUDDY_ROW_Y + BUDDY_ROWS * BUDDY_ROW_STEP) return false;
    int row = (y - BUDDY_ROW_Y) / BUDDY_ROW_STEP;
    return pressSet(t, CX - 130, BUDDY_ROW_Y + row * BUDDY_ROW_STEP, 260, BUDDY_ROW_H, T(BUDDY_ROW_LABEL[row]));
  }
  if (playMenuOpen) {
    int i = playGameAt(x, y);
    if (i >= 0) return pressSet(t, V2_PLAY_XY[i][0] - 5, V2_PLAY_XY[i][1] - 5, 115, 140, T(PLAY_GAMES[i]));  // V2: round the cartridge
    if (i >= 0)
      return pressSet(t, PLAY_X[i] - GAME_ICON_R, PLAY_TILE_Y - GAME_ICON_R, 2 * GAME_ICON_R, 2 * GAME_ICON_R, T(PLAY_GAMES[i]));
    if (closeHit(x, y)) return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    return false;
  }
  if (tradeOpen) {
    if (trPhase == TR_PICK && v2PressNav(x, y, t, trPage, (pet.formCount() + 15) / 16, V2_PAGE_ARROW_Y, false)) return true;
    if (trPhase == TR_PICK)
      return closeHitAt(x, y, GAL_CLOSE_Y) && pressSet(t, CX - CLOSE_R, GAL_CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    if (trPhase == TR_DONE) return false;
    if (trPhase != TR_REVIEW) return closeHit(x, y) && pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    if (y >= PICK_BTN_Y - 40 && y < PICK_BTN_Y - 40 + PICK_BTN_H && abs(x - CX) <= 110)
      return pressSet(t, CX - 110, PICK_BTN_Y - 40, 220, PICK_BTN_H, T(S_BUDDY_TRADE));
    if (closeHit(x, y)) return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    return false;
  }
  if (galleryOpen) {
    if (galleryDetail) return v2PressDexEntry(x, y, t);  // V2: an entry's side buttons and its X
    if (galleryDetail) return false;
    if (int d = pageArrowAt(x, y, galleryPage, lvDexPages(), PAGE_ARROW_Y))
      return pressSet(t, CX + d * pageArrowDx(PAGE_ARROW_Y) - CLOSE_R, PAGE_ARROW_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, d < 0 ? "<" : ">");
    if (v2PressNav(x, y, t, 0, 0, 0, true, GAL_CLOSE_Y)) return true;  // V2: its X
    return false;
  }
  if (kbOpen) return kbPressAt(x, y, t, buf);
  if (clockOpen) {
#if HAS_MUSIC
    if (soundOpen) return v2SoundPress(x, y, t);  // V2: the Sound page (sound_v2.h)
#endif
    if (tzPickOpen && clockPage == 0 && closeHit(x, y)) return v2PressNav(x, y, t, 0, 0, 0, true);  // the picker's X
    if (clockPage == V2_ABOUT_PAGE && v2AboutQr) return v2AboutPress(x, y, t);  // V2: a link's QR code: its X
    if (!tzPickOpen && wifiSetupState() == WS_OFF && v2PressNav(x, y, t, clockPage, V2_CLOCK_PAGES, V2_PAGE_ARROW_Y, true)) return true;
    if (clockPage == V2_ABOUT_PAGE) return v2AboutPress(x, y, t);  // V2: the links (about_v2.h)
    if (clockPage == 0 && !tzPickOpen && clockLocked()) return v2SettingsPress(x, y, t);  // V2: the rows
    if (clockPage == V2_CLOUD_PAGE) return v2CloudPagePress(x, y, t);  // the Save Code page (cloud_v2.h)
#ifdef BOARD_KNOMI_V2
    if (clockPage == V2_WIFI_PAGE) {
      WifiSetupState ws = wifiSetupState();
      if (ws == WS_OFF && pressIn(x, y, 96, SET_WIFI_BTN_Y, 274, SET_BTN_H)) return pressSet(t, 96, SET_WIFI_BTN_Y, 274, SET_BTN_H, T(S_WIFI_CHANGE));
      if (ws == WS_OFF && pressIn(x, y, 96, UPD_BTN_Y, 274, SET_BTN_H)) {
        if (otaState() == OTA_AVAILABLE) snprintf(buf, sizeof(buf), T(S_UPD_TO_FMT), otaNewVersion());
        else strlcpy(buf, T(S_UPD_CHECK), sizeof(buf));
        return pressSet(t, 96, UPD_BTN_Y, 274, SET_BTN_H, buf);
      }
      if (ws == WS_OFF && pressIn(x, y, 96, AUTO_ROW_Y, 274, AUTO_ROW_H)) return pressSet(t, 96, AUTO_ROW_Y, 274, AUTO_ROW_H, T(S_AUTO_UPDATE));
      if (ws != WS_LIST) return false;  // the password keyboard has its own preview
      int n = wifiSetupNetCount();
      if (int d = pageArrowAt(x, y, wifiListPage, (n + WIFI_ROWS - 1) / WIFI_ROWS, V2_PAGE_ARROW_Y))  // V2: the side buttons
        return pressSet(t, CX + d * pageArrowDx(V2_PAGE_ARROW_Y) - CLOSE_R, V2_PAGE_ARROW_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, d < 0 ? "<" : ">");
      if (y >= WIFI_ROW_Y && y < WIFI_ROW_Y + WIFI_ROWS * WIFI_ROW_H) {  // the V2 rows: narrower
        int r = (y - WIFI_ROW_Y) / WIFI_ROW_H, idx = wifiListPage * WIFI_ROWS + r;
        return idx < n && pressSet(t, 98, WIFI_ROW_Y + r * WIFI_ROW_H, 270, WIFI_ROW_H - 6, wifiSetupNet(idx));
      }
      if (y >= 334 && y <= 376) return x >= 170 && x <= 296 && pressSet(t, 179, 337, 109, 35, "SCAN");
      return closeHit(x, y) && pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
    }
    if (tzPickOpen && clockPage == 0) {  // the picker: its arrows and OK
      if (int d = pageArrowAt(x, y, tzPickIdx, TIME_ZONE_COUNT, TZ_ARROW_Y))
        return pressSet(t, CX + d * pageArrowDx(TZ_ARROW_Y) - CLOSE_R, TZ_ARROW_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, d < 0 ? "<" : ">");
      if (pressIn(x, y, 133, 340, 200, 48)) return pressSet(t, 133, 340, 200, 48, "OK");
      return false;
    }
#endif
    if (!clockLocked() && y >= 190 && y <= 248) {
      static const int16_t BX[4] = { 104, 170, 252, 318 };
      for (int i = 0; i < 4; i++) {
        if (x < BX[i] || x >= BX[i] + 58) continue;
        snprintf(buf, sizeof(buf), "%s %s", T(i < 2 ? S_HOUR : S_MIN), i % 2 ? "+" : "-");
        return pressSet(t, BX[i], 190, 58, 58, buf);
      }
      return false;
    }
    if (y >= LANG_PILL_Y && y <= LANG_PILL_Y + LANG_PILL_H) {
      if (x >= LANG_PILL_X && x < LANG_PILL_X + LANG_PILL_W) {
        snprintf(buf, sizeof(buf), "%s >", LANG_CODES[gLang]);
        return pressSet(t, LANG_PILL_X, LANG_PILL_Y, LANG_PILL_W, LANG_PILL_H, buf);
      }
      return false;
    }
    if (!clockLocked() && pressIn(x, y, 133, 340, 200, 48)) return pressSet(t, 133, 340, 200, 48, "OK");
    return false;
  }
  if (pet.ceremony) return false;
  if (cardOpen) {  // V2: the card's side buttons and X; the trophy room's
    if (!cardAch) return v2PressNav(x, y, t, cardPage, cardPageCount(), V2_PAGE_ARROW_Y, true);
    return v2PressTrophies(x, y, t);
  }
  if (cardOpen) {
    if (cardAch && achDetail >= 0) {  // a medal's card: its X
      if (closeHit(x, y)) return pressSet(t, CX - CLOSE_R, CLOSE_Y - CLOSE_R, 2 * CLOSE_R, 2 * CLOSE_R, "X");
      return false;
    }
#ifndef BOARD_KNOMI_V2
    if (!cardAch && cardPage == 1 && pressIn(x, y, 96, 300, 274, 40)) return pressSet(t, 96, 300, 274, 40, T(S_BTL_START));
#endif
    return false;
  }
  if (choiceKind) {
    const StrId *o;
    static const StrId EVO[2] = { S_EVO_TAP, S_EVO_KEEP }, RESET[2] = { S_RESET_GO, S_RESET_KEEP },
                       YESNO[2] = { S_YES, S_NO }, RUN[2] = { S_RUNAWAY_CARE, S_RUNAWAY_GO }, FAR[2] = { S_FAR_GO, S_FAR_STAY };
    static const StrId RESET2[2] = { S_RESET_KEEP, S_RESET_GO };  // V2: asking once more, KEEP comes first
    o = choiceKind == 1 ? EVO : choiceKind == 3 ? (v2ResetSure ? RESET2 : RESET) : choiceKind == 5 ? YESNO : choiceKind == 4 ? RUN : FAR;
    if (pressIn(x, y, 93, 206, 280, 52)) return pressSet(t, 93, 206, 280, 52, T(o[0]));
    if (pressIn(x, y, 93, 268, 280, 52)) return pressSet(t, 93, 268, 280, 52, T(o[1]));
    return false;
  }
  if (confirmUntil) {
    if (pressIn(x, y, V2_REL_X0, V2_REL_Y0, V2_REL_X1 - V2_REL_X0, V2_REL_Y1 - V2_REL_Y0))  // V2: RELEASE and KEEP
      return pressSet(t, V2_REL_X0, V2_REL_Y0, V2_REL_X1 - V2_REL_X0, V2_REL_Y1 - V2_REL_Y0, T(S_RELEASE_BTN));
    if (pressIn(x, y, V2_KEEP_X0, V2_REL_Y0, V2_KEEP_X1 - V2_KEEP_X0, V2_REL_Y1 - V2_REL_Y0))
      return pressSet(t, V2_KEEP_X0, V2_REL_Y0, V2_KEEP_X1 - V2_KEEP_X0, V2_REL_Y1 - V2_REL_Y0, T(S_KEEP_BTN));
    if (pet.canEvolveNow() && pressIn(x, y, V2_HEVO_X0, V2_HEVO_Y0, V2_HEVO_X1 - V2_HEVO_X0, V2_HEVO_Y1 - V2_HEVO_Y0))
      return pressSet(t, V2_HEVO_X0, V2_HEVO_Y0, V2_HEVO_X1 - V2_HEVO_X0, V2_HEVO_Y1 - V2_HEVO_Y0, T(S_EVO_TAP));
    return false;
  }
  if (feedMenuUntil) {
    static const char *const *const ICON[4] = { SPR_HOME_FOOD, SPR_BERRY_ORAN, SPR_BERRY_PINAP, SPR_CANDY };
    int count = pet.canHaveCandy() ? 4 : 3;
    (void)count;
    int item = v2FeedAt(x, y);  // V2: the seats along their arc over the icons
    if (item < 0) return false;
    int cx, cy, h = V2_FEED_SEAT_R + 2;
    v2FeedSeat(item, cx, cy);
    if (item >= v2FeedFoods()) return pressSet(t, cx - h, cy - h, 2 * h, 2 * h, T(S_REPEL));
    return pressSet(t, cx - h, cy - h, 2 * h, 2 * h, nullptr, ICON[item]);
  }
  if (pet.isEgg()) return false;
  if (homeModal()) {  // a medal, evolving or the goodbye is up: only its own button lights
    const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
    if (!pet.showMedal() && !pet.showMilestone() && pet.wantEvolveButton() && pressIn(x, y, EVO_BTN_X, EVO_BTN_Y, EVO_BTN_W, EVO_BTN_H))
      return pressSet(t, EVO_BTN_X, EVO_BTN_Y, EVO_BTN_W, EVO_BTN_H, T(S_EVO_TAP));
    if (!pet.showMedal() && !pet.showMilestone() && pet.wantEvolveButton() && pressIn(x, y, EVO_NO_X, EVO_NO_Y, EVO_NO_W, EVO_NO_H))
      return pressSet(t, EVO_NO_X, EVO_NO_Y, EVO_NO_W, EVO_NO_H, T(S_NOT_NOW));  // V2: NOT NOW
    (void)nm;
    return false;
  }
  if (partyPillAt(x, y)) {
    // V2: the round button's square, outlined round (pressOverlay); the copy by the finger has its words
    pressSet(t, homeBalloonsX() - V2_PB_R, V2_PB_Y - V2_PB_R, 2 * V2_PB_R, 2 * V2_PB_R, T(S_PARTY_BOOST));
    t.soft = true;  // it lies where swipes down start
    return true;
  }
  int bt = buddyAt(x, y);
  if (bt >= 0) {
    const char *nm = buddyNameOf(bt);
    int gx = homeGuestX(), gy = v2GroundAt(gx);  // V2: standing on the hill's curve
    pressSet(t, gx - partyHalf(1), gy - partyTall(1), 2 * partyHalf(1), partyTall(1), nm);
    t.soft = true;  // buddies sit where swipes start: they give way to them
    return true;
  }
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  {  // V2: the name (its keyboard)
    int b[4];
    if (homeNameAt(x, y, b)) return pressSet(t, b[0], b[1], b[2], b[3], nm);
  }
  if (pet.wantEvolveButton() && pressIn(x, y, EVO_BTN_X, EVO_BTN_Y, EVO_BTN_W, EVO_BTN_H))
    return pressSet(t, EVO_BTN_X, EVO_BTN_Y, EVO_BTN_W, EVO_BTN_H, T(S_EVO_TAP));
  if (pressIn(x, y, FAR_BTN_X, FAR_BTN_Y, FAR_BTN_W, FAR_BTN_H) && pet.canRunawayNow()) {
    snprintf(buf, sizeof(buf), T(S_RUNAWAY_BTN), nm);
    return pressSet(t, FAR_BTN_X, FAR_BTN_Y, FAR_BTN_W, FAR_BTN_H, buf);
  }
  int i = buttonAt(x, y);
  if (i >= 0) return pressSet(t, buttons[i].cx - BTN_HALF, buttons[i].cy - BTN_HALF, 2 * BTN_HALF, 2 * BTN_HALF, nullptr, buttons[i].icon);
  return false;
}

// Drawn last on every frame (from the canvas flush): the outline on the control and its
// large copy beside the finger, in the Wi-Fi keyboard's colours.
void pressOverlay() {
  if (v2StartupOverlay()) return;  // V2: the start-up (startup_v2.h): round its opening circle; nothing over it
  v2SlideFrame();  // V2: a page turning slides; each paged menu's frame kept for it (slide_v2.h)
#if defined(BOARD_HOST)
  v2HoverOverlay();  // V2 on a computer and the web: the control under the mouse lifted (hover_v2.h)
#endif
  if (!pressOn) return;
  const PressTarget &t = pressT;
  const uint16_t ring = TYPE_ACCENT[TY_WATER];
// V2: a round control's outline is a circle (its corners half its side)
#define PRESS_RING_R(t) (t.label == T(S_PARTY_BOOST) && t.w == t.h ? t.w / 2 + 3 : 12)
  for (int i = 0; i < 4; i++) gDrawRR(t.x - 3 - i, t.y - 3 - i, t.w + 6 + 2 * i, t.h + 6 + 2 * i, PRESS_RING_R(t) + i, ring);
  if (t.icon) {
    const int s = 6, side = HOME_ICON_N * s + 24;  // V2: 6x, so its cells land whole on the Knomi (5x didn't)
    PressBox b = pressPopupBox(tXl, tYl, side + 16, side + 16);
    gFillRR(b.x, b.y, b.w, b.h, 16, ring);
    gFillRR(b.x + 8, b.y + 8, side, side, 12, UI_WHITE);
    if (t.icon == SPR_V2_HOME_GB) {  // the Game Boy, in its own colours
      v2GbIcon(SNAP2(b.x + 20), SNAP2(b.y + 20), s);
      return;
    }
    drawMap(t.icon, HOME_ICON_N, b.x + 20, b.y + 20, s, false);
    return;
  }
  if (!t.label || !t.label[0]) return;
  uint8_t size = 4;  // V2: 4 or 2, even sizes, crisp on the Knomi
  setSize(size);
  if (textW(t.label, size) > 340) setSize(size = 2);
  int16_t tw = textW(t.label, size), th = (gCjkFont ? 16 : 8) * gTextSize;
  PressBox b = pressPopupBox(tXl, tYl, tw + 40, th + 36);
  gFillRR(b.x, b.y, b.w, b.h, 16, ring);
  gfx->setTextColor(UI_WHITE);
  setCur(b.x + (b.w - tw) / 2, b.y + 18);
  printT(t.label);
}
