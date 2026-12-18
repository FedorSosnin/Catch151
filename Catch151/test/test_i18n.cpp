// Consistency of the translations (i18n.cpp).
#include "framework.h"
#include "shim/Arduino.h"
#include "shim/Preferences.h"
#include "../src/i18n.h"
#include "../src/pet.h"  // MED_COUNT
#include <ctype.h>
#include <string.h>
#include <vector>

static const char *LANG_NAME[LANG_COUNT] = { "ES", "EN", "FR", "DE", "IT", "PT", "JA", "KO" };

// extracts the signature of the printf specifiers from a string: "%lud" -> "lu"
static std::vector<std::string> specs(const char *s) {
  std::vector<std::string> out;
  const char *p = s;
  while (*p) {
    if (*p != '%') { p++; continue; }
    p++;
    if (*p == '%') { p++; continue; }   // %% is a literal
    std::string sig;
    while (*p && strchr("-+ #0", *p)) p++;             // flags
    while (*p && isdigit((unsigned char)*p)) p++;      // width
    if (*p == '.') { p++; while (*p && isdigit((unsigned char)*p)) p++; }
    while (*p && strchr("lhzjt", *p)) { sig += *p; p++; }  // modifier
    if (!*p) { out.push_back(sig + "<incomplete>"); break; }
    sig += *p++;
    out.push_back(sig);
  }
  return out;
}

static std::string joinSpecs(const std::vector<std::string> &v) {
  std::string s;
  for (size_t i = 0; i < v.size(); i++) { if (i) s += ","; s += "%" + v[i]; }
  return s.empty() ? "(no format)" : s;
}

// expected signature of each format string, taken from the sketch's calls
struct ExpectedFmt { StrId id; const char *sig; };
static const ExpectedFmt EXPECTED[] = {
  { S_BUDDY_HERE_FMT, "%s" },
  { S_BUDDY_INV_BTL_FMT, "%s" },
  { S_BUDDY_INV_TRD_FMT, "%s" },
  { S_BUDDY_LEFT_FMT, "%s" },
  { S_BUDDY_BUSY_FMT, "%s" },
  { S_TRADE_GOT_FMT, "%s" },
  { S_FLOOR_WON_FMT, "%d" },
  { S_NEXT_FMT, "%d,%s" },
  { S_GATE_FMT, "%d" },
  { S_ULTRA_GOT_FMT, "%d" },
  { S_BEAT_YOU_FMT, "%s,%d" },
  { S_BADGE_FMT, "%s" },
  { S_BADGES_FMT, "%d,%d" },
  { S_TWR_BEST_FMT, "%d" },
  { S_DRAIN_FMT, "%s,%s" },
  { S_TIP_WEAK_FMT, "%s,%s,%s" },
  { S_TIP_NOSTRONG_FMT, "%s,%s" },
  { S_CHEER_FMT, "%d" },
  { S_CHEER_NEXT_FMT, "%d" },
  { S_ZONE_CAUGHT_FMT, "%d,%d" },
  { S_POKEDEX_FMT,     "%u" },
  { S_NAME_FMT,        "%s,%s,%u" },
  { S_RELEASE_FMT,     "%s" },
  { S_WINS_FMT,        "%u" },
  { S_STR_GAIN_FMT,    "%u" },
  { S_RECORD_FMT,      "%u" },
  { S_SCORE_FMT,       "%u" },
  { S_STREAK_DAYS_FMT, "%u" },
  { S_STREAK_FMT,      "%u,%u" },
  { S_INFO_FMT,        "%s,%lu" },
  { S_MEDALS_FMT,      "%d,%d" },
  { S_TRAINER_FMT,     "%d,%d" },
  { S_UPD_TO_FMT,      "%s" },
  { S_UPD_BUSY_FMT,    "%u" },
  { S_BUDDIES_FMT,     "%u" },
  { S_BUDDY_INV_PLAY_FMT, "%s" },
  { S_SD_THEY_GOT_FMT, "%s" },
  { S_SD_LOSE_FMT,     "%s" },
  { S_GOT_AWAY_FMT,    "%s" },
  { S_VB_THEY_SCORE_FMT, "%s" },
  { S_ZONE_MEDALS_FMT, "%d,%d" },
  { S_LV100_FMT,       "%d,%d" },
  { S_PAGE_OF_FMT,     "%d,%d" },
  { S_SHINY_WILD_FMT,  "%s" },
  { S_VISIT_MIN_FMT,   "%u" },
  { S_VISIT_CANDY_FMT, "%s" },
  { S_DUEL_WAIT_FMT,   "%s" },
  { S_DUEL_CRASHED_FMT, "%s" },
  { S_REC_FMT,         "%u" },
  { S_LVL_FMT,         "%u" },
  { S_NEXT_LVL_FMT,    "%u,%u" },
  { S_EVO_IN_FMT,      "%u" },
  { S_MISTAKES_FMT,    "%u" },
  { S_FAREWELL_BTN,    "%s" },
  { S_RUNAWAY_BTN,     "%s" },
  { S_BTL_WILD,        "%s" },
  { S_BTL_LOST,        "%s" },
  { S_BTL_LEARNED,     "%s" },
  { S_ITS_FMT,         "%s" },
  { S_CAUGHT_FMT,      "%s" },
  { S_FLED_FMT,        "%s" },
  { S_VISIT_BYE_FMT,   "%s" },
  { S_PLAY_WITH_FMT,   "%s" },  // V2: Play together's "with PIKACHU" (menus_v2.h)
  { S_CHOOSE_Q_FMT,    "%s" },  // V2: the starter screen's "Choose PIKACHU?" (starter_v2.h)
  { S_THANKS_DAYS_FMT, "%u" },  // V2: a goodbye's panel (starter_v2.h)
  { S_REPEL_ON_FMT,    "%u" },  // V2: a Repel used (repel_v2.h)
  { S_THROW_FMT,       "%s" },  // V2: the catch's button, "Throw Poke Ball" (master_v2.h)
  { S_BROKE_FREE_FMT,  "%s" },  // V2: out of a Poke Ball, more to throw
  { S_MASTER_EARN_FMT, "%u" },  // V2: the card's Items page (repel_v2.h)
  { S_REPEL_EARN_FMT,  "%u" },
  { S_REPEL_DOES_FMT,  "%u" },  // V2: the Repel's own page of the card
  { S_TRG_BUDDIES_FMT, "%d,%d" },  // V2: the trophy room's shelves' boards (menus_v2.h v2TrophyShelf())
  { S_TRG_CUPS_FMT,    "%d,%d" },  // V2: ...the cups' shelf, with the high score's cartridge
  { S_TRG_CARE_FMT,    "%d,%d" },
  { S_EVO_TRYING_FMT,  "%s" },  // V2: the hold's EVOLVE box, "Your CATERPIE is trying to evolve!" (menus_v2.h)
  { S_FISH_LB_FMT, "%u,%u" },   // Reel Fishing: a weight, pounds and tenths
  { S_FISH_REC_FMT, "%u,%u" },
  { S_PIN_BALL_FMT, "%u" },   // Pinball: the ball coming in, the multiplier, the thing to hit, a win's points
  { S_PIN_BERRIES_FMT, "%u" },
  { S_PIN_DIG_FMT, "%s" },
  { S_PIN_WIN_FMT, "%u" },
  { S_BM_MOVES_FMT, "%u" },    // BerryMatch: the moves left
  { S_LB_FLOOR_FMT, "%u" },    // the leaderboard: Dungeon Crawler's deepest floor (leaderboard.h lbScoreText())
  { S_LB_SHINY_FMT, "%s" },    // ...and Reel Fishing's first fish, a shiny one (leaderboard_v2.h)
  { S_FISH_SMALL_FMT, "%s" },   // the weigh-in: how big it is for its kind, its name
  { S_FISH_FINE_FMT, "%s" },
  { S_FISH_LARGE_FMT, "%s" },
  { S_SPD_TRAIN_FMT, "%u" },    // a game's end: what it added to SPD (menus_v2.h v2GameResult())
  { S_PS_NEXT_FMT, "%u" },      // Pic Snap between two photos: the seconds to the next (picsnap_v2.h)
  { S_RD_WAVE_FMT, "%u" },      // Rush Defend: the wave's number (rushdefend_v2.h, Catch151.ino rdEvents())
  { S_RD_PAST_FMT, "%s" },
  { S_RD_CLEAR_FMT, "%u" },     // ...a wave all gone, by its number (rdEvents())      // ...the one that got past, by name (Catch151.ino rdEvents(): dexName())
  // the Lv 100 Club (champions_v2.h): a name (its nick, or its species') and a level
  { S_LV_SEND_Q_FMT, "%s" }, { S_LV_WAITS_FMT, "%u" }, { S_LV_SWAP_Q_FMT, "%s" }, { S_LV_BACK_AT_FMT, "%u" },
  { S_LV_RAISE_Q_FMT, "%s" }, { S_LV_GOES_FMT, "%s,%u" }, { S_LV_IS_BACK_FMT, "%s" }, { S_LV_MEET_FMT, "%s" },
  { S_LV_IN_DEX_FMT, "%s,%u" }, { S_LV_DAYS_FMT, "%s" }, { S_LV_KEEP_FMT, "%s" }, { S_LV_EVOLVE_Q_FMT, "%s" },
  { S_LV_REPLACED_FMT, "%u,%s" },
  { S_FOE_RAN_FMT, "%s" },      // a wild battle nobody can win: the wild one's name as it runs off (renderBattle(): dexName())
  { S_YARD_ENERGIZED_FMT, "%s" },  // the yard's board: yours (its nickname or name) recharging there (renderYard())
  // save codes (cloud_v2.h)
  { S_SC_SAVED_MIN_FMT, "%u" }, { S_SC_SAVED_H_FMT, "%u" }, { S_SC_SAVED_D_FMT, "%u" }, { S_SC_REPLACE_FMT, "%s,%s" },
  { S_SC_REPLACE_LOST_FMT, "%s" }, { S_SC_NOT_WORD_FMT, "%s" }, { S_SC_HERE_FMT, "%s" }, { S_SC_MOVED_FMT, "%s,%s" },
  { S_SC_MOVED_ELSEWHERE_FMT, "%s" },
  { S_DN_GOT_FMT, "%s" },  // Dungeon Crawler: a find picked up (dungeon_v2.h)
};
static const int NUM_EXPECTED = (int)(sizeof(EXPECTED) / sizeof(EXPECTED[0]));

static const char *expectedSig(int id) {
  for (int i = 0; i < NUM_EXPECTED; i++)
    if ((int)EXPECTED[i].id == id) return EXPECTED[i].sig;
  return "(no format)";
}

TEST(i18n, no_language_has_gaps) {
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    gLang = (Lang)lang;
    for (int id = 0; id < STR_COUNT; id++) {
      const char *s = T((StrId)id);
      char where[64];
      snprintf(where, sizeof(where), "[%s][id %d]", LANG_NAME[lang], id);
      CHECK_MSG(s != NULL, where);
      if (s) CHECK_MSG(s[0] != 0, std::string("empty string ") + where);
    }
  }
  gLang = LANG_DEFAULT;
}

// The firmware font (glcdfont.h from Arduino_GFX) is a CP437 table of 256
// glyphs, so it DOES support accents, but each one must take ONE byte: the
// UI centers with strlen(t)*6, and a two-byte UTF-8 character would throw the
// label off center. This test does not forbid high bytes, it forbids UTF-8.
TEST(i18n, accents_are_a_single_byte_not_utf8) {
  // lead bytes of multibyte UTF-8 sequences: 0xC2-0xDF, 0xE0-0xEF, 0xF0-0xF4
  auto utf8Lead = [](unsigned char c) {
    return (c >= 0xC2 && c <= 0xDF) || (c >= 0xE0 && c <= 0xEF) || (c >= 0xF0 && c <= 0xF4);
  };
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    if (LANG_IS_CJK(lang)) continue;  // CJK is UTF-8 on purpose, with a U8g2 font
    gLang = (Lang)lang;
    for (int id = 0; id < STR_COUNT; id++) {
      const char *s = T((StrId)id);
      if (!s) continue;
      for (const char *c = s; *c; c++) {
        unsigned char u = (unsigned char)*c;
        if (u < 128) continue;                 // ASCII: always fine
        if (!utf8Lead(u)) continue;        // lone high byte: it is CP437, fine
        // a UTF-8 lead byte is only suspicious if a continuation byte
        // (0x80-0xBF) follows it: then it is two glyphs where there should be one
        unsigned char sig = (unsigned char)*(c + 1);
        char msg[200];
        snprintf(msg, sizeof(msg),
                 "looks like UTF-8 (0x%02X 0x%02X) in [%s][id %d]: accents go in octal, "
                 "one byte per character, or the centering is thrown off", u, sig, LANG_NAME[lang], id);
        CHECK_MSG(!(sig >= 0x80 && sig <= 0xBF), msg);
      }
    }
  }
  gLang = LANG_DEFAULT;
}

// an extra or missing %u in a translation reads garbage off the stack
TEST(i18n, formats_match_in_all_languages) {
  for (int id = 0; id < STR_COUNT; id++) {
    gLang = LANG_EN;
    std::vector<std::string> ref = specs(T((StrId)id));
    for (int lang = 0; lang < LANG_COUNT; lang++) {
      gLang = (Lang)lang;
      std::vector<std::string> got = specs(T((StrId)id));
      char msg[256];
      snprintf(msg, sizeof(msg), "[%s][id %d] \"%s\": %s instead of %s (EN)", LANG_NAME[lang], id,
               T((StrId)id), joinSpecs(got).c_str(), joinSpecs(ref).c_str());
      CHECK_MSG(got == ref, msg);
    }
  }
  gLang = LANG_DEFAULT;
}

// ...and they must also match what the sketch passes in each call
TEST(i18n, formats_match_the_sketchs_calls) {
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    gLang = (Lang)lang;
    for (int id = 0; id < STR_COUNT; id++) {
      std::string got = joinSpecs(specs(T((StrId)id)));
      const char *want = expectedSig(id);
      char msg[256];
      snprintf(msg, sizeof(msg), "[%s][id %d] \"%s\": %s, expected %s", LANG_NAME[lang], id,
               T((StrId)id), got.c_str(), want);
      CHECK_MSG(got == want, msg);
    }
  }
  gLang = LANG_DEFAULT;
}

TEST(i18n, medals_exist_in_all_languages) {
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    gLang = (Lang)lang;
    // the length caps are in BYTES, which only equal characters with the
    // CP437 font. In CJK each kana takes 3 bytes and the real limit is the width
    // on screen, which cannot be measured here: that is checked on the board.
    const bool cjk = LANG_IS_CJK(lang);
    for (int m = 0; m < MED_COUNT; m++) {
      const char *n = medalName(m), *l = medalLabel(m), *d = medalDesc(m);
      char where[64];
      snprintf(where, sizeof(where), "[%s][medal %d]", LANG_NAME[lang], m);
      CHECK_MSG(n && n[0], std::string("empty medalName ") + where);
      CHECK_MSG(l && l[0], std::string("empty medalLabel ") + where);
      CHECK_MSG(d && d[0], std::string("empty medalDesc ") + where);
      // the short label goes in a cell of the medal grid
      if (!cjk && l) CHECK_MSG(strlen(l) <= 6, std::string("label too long ") + where + ": " + l);
      if (!cjk && n) CHECK_MSG(strlen(n) <= 12, std::string("name too long ") + where + ": " + n);
      if (!cjk && d) CHECK_MSG(strlen(d) <= 16, std::string("description too long ") + where + ": " + d);
    }
  }
  gLang = LANG_DEFAULT;
}

TEST(i18n, medals_have_no_accents) {
  for (int lang = 0; lang < LANG_COUNT; lang++) {
    if (LANG_IS_CJK(lang)) continue;  // CJK is UTF-8 with a U8g2 font
    gLang = (Lang)lang;
    for (int m = 0; m < MED_COUNT; m++) {
      const char *tab[3] = { medalName(m), medalLabel(m), medalDesc(m) };
      for (int t = 0; t < 3; t++)
        for (const char *c = tab[t]; c && *c; c++)
          CHECK_MSG((unsigned char)*c < 128, std::string("non-ASCII: ") + tab[t]);
    }
  }
  gLang = LANG_DEFAULT;
}

TEST(i18n, language_is_saved_and_restored) {
  mockNvsReset();
  setLang(LANG_DE);
  CHECK_EQ((int)gLang, (int)LANG_DE);
  gLang = LANG_ES;
  loadLang();
  CHECK_EQ((int)gLang, (int)LANG_DE);
  gLang = LANG_DEFAULT;
}

TEST(i18n, without_a_saved_setting_starts_in_the_default_language) {
  mockNvsReset();
  gLang = LANG_IT;
  loadLang();
  CHECK_EQ((int)gLang, (int)LANG_DEFAULT);
  gLang = LANG_DEFAULT;
}

TEST(i18n, invalid_language_in_nvs_breaks_nothing) {
  mockNvsReset();
  Preferences p;
  p.begin(SAVE_NS, false);
  p.putUChar("lang", 200);  // corrupt value
  p.end();
  gLang = LANG_ES;
  loadLang();
  CHECK_EQ((int)gLang, (int)LANG_DEFAULT);
  gLang = LANG_DEFAULT;
}

TEST(i18n, setLang_rejects_out_of_range_values) {
  mockNvsReset();
  setLang(LANG_FR);
  setLang((Lang)LANG_COUNT);
  CHECK_EQ((int)gLang, (int)LANG_FR);
  setLang((Lang)250);
  CHECK_EQ((int)gLang, (int)LANG_FR);
  gLang = LANG_DEFAULT;
}
