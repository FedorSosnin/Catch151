// The save codes' words (made by tools/gen_savecode_words.py from tools/savecode_words.txt: edit those, not
// this). A code is three of them (LAKE MOON FISH), typed on the code keyboard (menus_v2.h), which checks each
// word as it's finished; the server (relay/src/words.js, the same list) makes the codes.
#pragma once
#include <string.h>

#define SAVE_WORDS_N 691
static const char SAVE_WORDS[SAVE_WORDS_N][5] = {
  "ABLE", "AHOY", "AIRY", "ALSO", "AQUA", "ARCH", "AREA", "ATOM", "ATOP", "AUNT", "AWAY", "BABY",
  "BACK", "BAKE", "BALL", "BAND", "BARK", "BARN", "BASE", "BASK", "BATH", "BEAD", "BEAK", "BEAM",
  "BEAN", "BEAR", "BEEF", "BEES", "BELL", "BELT", "BEND", "BEST", "BIKE", "BIRD", "BLIP", "BLOB",
  "BLUE", "BLUR", "BOAT", "BOIL", "BOLD", "BOLT", "BOOK", "BOOT", "BORN", "BOSS", "BOTH", "BOWL",
  "BRIM", "BULB", "BUMP", "BUNK", "BUSY", "BUZZ", "CAKE", "CALF", "CALL", "CALM", "CAME", "CAMP",
  "CAPE", "CARD", "CARE", "CART", "CASE", "CAVE", "CHAT", "CHEF", "CHEW", "CHIN", "CHIP", "CITY",
  "CLAM", "CLAP", "CLAW", "CLAY", "CLIP", "CLOG", "CLUB", "CLUE", "COAL", "COAT", "CODE", "COIL",
  "COIN", "COLD", "COLT", "COMB", "COME", "CONE", "COOK", "COOL", "COOP", "COPY", "CORD", "CORE",
  "CORK", "CORN", "COVE", "CRAB", "CREW", "CROP", "CROW", "CUBE", "CURL", "CUTE", "DAMP", "DARK",
  "DASH", "DAWN", "DAYS", "DECK", "DEEP", "DEER", "DESK", "DIAL", "DINE", "DIRT", "DISH", "DIVE",
  "DOCK", "DOGS", "DOLL", "DOME", "DONE", "DOOR", "DOVE", "DOWN", "DOZE", "DRAW", "DREW", "DRIP",
  "DROP", "DRUM", "DUCK", "DUET", "DUNE", "DUNK", "DUSK", "DUST", "EACH", "EAST", "EASY", "EATS",
  "ECHO", "EDGE", "EDIT", "ELSE", "EPIC", "EVEN", "EVER", "FACE", "FACT", "FADE", "FAIR", "FALL",
  "FAME", "FARM", "FAST", "FAWN", "FEED", "FEEL", "FELL", "FELT", "FERN", "FILE", "FILL", "FILM",
  "FIND", "FINE", "FIRE", "FIRM", "FISH", "FIVE", "FIZZ", "FLAG", "FLAP", "FLAT", "FLEW", "FLIP",
  "FLOW", "FOAL", "FOAM", "FOIL", "FOLD", "FOLK", "FOND", "FOOD", "FOOT", "FORK", "FORM", "FORT",
  "FOUR", "FREE", "FROG", "FROM", "FULL", "GALE", "GAME", "GASP", "GATE", "GAVE", "GAZE", "GEAR",
  "GIFT", "GIRL", "GIVE", "GLAD", "GLEE", "GLOW", "GLUE", "GOAL", "GOAT", "GOES", "GOLD", "GOLF",
  "GONG", "GOOD", "GOWN", "GRAB", "GREW", "GRID", "GRIN", "GRIP", "GROW", "GULL", "GULP", "GUST",
  "HAIL", "HAIR", "HALF", "HALL", "HAND", "HARD", "HARP", "HAVE", "HAWK", "HAZE", "HAZY", "HEAD",
  "HEAP", "HEAT", "HEEL", "HELP", "HERB", "HERD", "HERE", "HERO", "HERS", "HIDE", "HIGH", "HIKE",
  "HILL", "HINT", "HISS", "HIVE", "HOLD", "HOLE", "HOME", "HOOD", "HOOF", "HOOK", "HOOP", "HOOT",
  "HOPE", "HORN", "HOSE", "HOST", "HOWL", "HUGE", "HUSH", "ICED", "IDEA", "INCH", "INKY", "INTO",
  "IRIS", "IRON", "ITEM", "JADE", "JAZZ", "JOIN", "JOKE", "JUMP", "JUST", "KALE", "KEEN", "KEEP",
  "KELP", "KEPT", "KIDS", "KIND", "KING", "KITE", "KIWI", "LACE", "LACY", "LADY", "LAKE", "LAMB",
  "LAMP", "LAND", "LANE", "LARK", "LAST", "LATE", "LAVA", "LAWN", "LEAF", "LEAN", "LEAP", "LEEK",
  "LEFT", "LEND", "LENS", "LESS", "LIFE", "LIFT", "LIKE", "LILY", "LIME", "LINE", "LINK", "LION",
  "LIST", "LIVE", "LOAD", "LOAF", "LOCK", "LOFT", "LONG", "LOOK", "LOOP", "LOTS", "LOUD", "LUCK",
  "MADE", "MAIL", "MAIN", "MAKE", "MANY", "MARE", "MARK", "MASH", "MASK", "MAST", "MAZE", "MEAL",
  "MEET", "MELT", "MEND", "MENU", "MESH", "MESS", "MICE", "MILD", "MILE", "MILK", "MILL", "MIME",
  "MIND", "MINE", "MINT", "MISS", "MIST", "MITT", "MOAT", "MOLE", "MOOD", "MOON", "MORE", "MOSS",
  "MOST", "MOTH", "MOVE", "MUCH", "MULE", "MUST", "MYTH", "NAIL", "NAME", "NEAR", "NEAT", "NECK",
  "NEED", "NEON", "NEST", "NEWS", "NEWT", "NEXT", "NICE", "NINE", "NOON", "NOSE", "NOTE", "NOUN",
  "OBOE", "ONCE", "ONLY", "ONTO", "OPAL", "OPEN", "ORCA", "OVAL", "OVEN", "OVER", "OXEN", "PACE",
  "PACK", "PAGE", "PALE", "PALM", "PARK", "PART", "PASS", "PAST", "PATH", "PAVE", "PEAK", "PEAR",
  "PEEL", "PEEP", "PICK", "PILE", "PINE", "PINK", "PLAN", "PLAY", "PLOT", "PLUG", "PLUM", "PLUS",
  "POEM", "POET", "POND", "PONY", "POOL", "PORK", "PORT", "POSE", "POST", "POUR", "PUCK", "PULL",
  "PUMP", "PURE", "PURR", "PUSH", "PUTT", "QUIZ", "RACE", "RAFT", "RAIL", "RAIN", "RAKE", "RAMP",
  "RANG", "RARE", "READ", "REAL", "REEF", "REST", "RICE", "RIDE", "RIND", "RING", "RINK", "RIPE",
  "RISE", "ROAD", "ROAM", "ROAR", "ROBE", "ROCK", "ROLL", "ROOF", "ROOK", "ROOM", "ROOT", "ROPE",
  "ROSE", "ROSY", "RUBY", "RULE", "RUSH", "RUST", "SAFE", "SAID", "SAIL", "SALT", "SAME", "SAND",
  "SANG", "SANK", "SASH", "SAVE", "SCAN", "SEAL", "SEAT", "SEED", "SEEK", "SEEM", "SEEN", "SELF",
  "SEND", "SENT", "SHED", "SHIN", "SHIP", "SHOE", "SHOP", "SHOW", "SHUT", "SIDE", "SIFT", "SIGN",
  "SILK", "SILL", "SILO", "SING", "SINK", "SIZE", "SKIM", "SKIN", "SKIP", "SLAB", "SLED", "SLID",
  "SLIP", "SLOW", "SLUG", "SNAP", "SNIP", "SNOW", "SNUG", "SOAK", "SOAP", "SOAR", "SOCK", "SODA",
  "SOFA", "SOFT", "SOIL", "SOLO", "SOME", "SONG", "SOON", "SORT", "SOUP", "SOUR", "SPED", "SPIN",
  "SPOT", "SPUD", "SPUN", "STAR", "STAY", "STEM", "STEP", "STEW", "STIR", "STOP", "SUCH", "SUDS",
  "SUIT", "SUNG", "SURE", "SURF", "SWAM", "SWAN", "SWAP", "SWAY", "SWIM", "TAIL", "TAKE", "TALK",
  "TALL", "TAME", "TAPE", "TASK", "TAXI", "TEAL", "TEAM", "TELL", "TENT", "TEST", "TEXT", "THAN",
  "THAT", "THAW", "THEM", "THEN", "THEY", "THIN", "THIS", "TICK", "TIDE", "TIDY", "TILE", "TILT",
  "TIME", "TINT", "TINY", "TOAD", "TOFU", "TOLD", "TONE", "TOOK", "TOOL", "TOUR", "TOWN", "TRAM",
  "TRAY", "TREE", "TREK", "TRIM", "TRIO", "TRIP", "TROT", "TRUE", "TUBA", "TUBE", "TUCK", "TUNA",
  "TUNE", "TURF", "TURN", "TUSK", "TUTU", "TWIG", "TWIN", "TYPE", "UNIT", "UPON", "USED", "VASE",
  "VAST", "VERB", "VERY", "VEST", "VIEW", "VINE", "WADE", "WAIT", "WAKE", "WALK", "WALL", "WAND",
  "WANT", "WARM", "WASH", "WASP", "WAVE", "WAVY", "WEAR", "WEEK", "WELL", "WENT", "WERE", "WEST",
  "WHAT", "WHEN", "WICK", "WIDE", "WILD", "WILL", "WIND", "WING", "WINK", "WIRE", "WISE", "WISH",
  "WITH", "WOLF", "WOOD", "WOOF", "WOOL", "WORD", "WORE", "WORK", "WORM", "WORN", "YARD", "YARN",
  "YAWN", "YEAR", "YELL", "YOUR", "ZERO", "ZONE", "ZOOM",
};

// is these 4 capitals one of the words? (the list is sorted: halving)
static inline bool saveWordKnown(const char *w4) {
  int lo = 0, hi = SAVE_WORDS_N - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2, c = strncmp(w4, SAVE_WORDS[m], 4);
    if (!c) return true;
    if (c < 0) hi = m - 1;
    else lo = m + 1;
  }
  return false;
}
